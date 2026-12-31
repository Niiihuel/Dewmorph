//
//  Created by niihuel on 2026/12/30.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Files/FileRequest.h"
#include "Files/FilesWindow.h"
#include "Language/Language.h"
#include <algorithm>
#include <csignal>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fnmatch.h>
#include <iostream>
#include <iterator>
#include <map>
#include <memory>

namespace dewmorph {
namespace {
namespace fs = std::filesystem;

constexpr const char *serviceName = "org.freedesktop.impl.portal.desktop.dewmorph";
constexpr const char *servicePath = "/org/freedesktop/portal/desktop";

// What goes to the window: the method, the title and the options.
constexpr const char *questionType = "(ssa{sv})";

constexpr guint32 isDone = 0;
constexpr guint32 isLeft = 1;
constexpr guint32 hasFailed = 2;

constexpr const char *interfaces = R"(<node>
<interface name="org.freedesktop.impl.portal.FileChooser">
<method name="OpenFile"><arg type="o" direction="in"/><arg type="s" direction="in"/><arg type="s" direction="in"/>
<arg type="s" direction="in"/><arg type="a{sv}" direction="in"/>
<arg type="u" direction="out"/><arg type="a{sv}" direction="out"/></method>
<method name="SaveFile"><arg type="o" direction="in"/><arg type="s" direction="in"/><arg type="s" direction="in"/>
<arg type="s" direction="in"/><arg type="a{sv}" direction="in"/>
<arg type="u" direction="out"/><arg type="a{sv}" direction="out"/></method>
<method name="SaveFiles"><arg type="o" direction="in"/><arg type="s" direction="in"/><arg type="s" direction="in"/>
<arg type="s" direction="in"/><arg type="a{sv}" direction="in"/>
<arg type="u" direction="out"/><arg type="a{sv}" direction="out"/></method>
</interface>
<interface name="org.freedesktop.impl.portal.Request"><method name="Close"/></interface>
</node>)";

std::string textOf(GVariant *options, const char *name) {
    const char *text = "";
    g_variant_lookup(options, name, "&s", &text);
    return text;
}

// A path, which may not be text.
std::string pathIn(GVariant *options, const char *name) {
    const char *path = "";
    g_variant_lookup(options, name, "^&ay", &path);
    return path;
}

std::string uriOf(const fs::path &path) {
    g_autofree char *uri = path.is_absolute() ? g_filename_to_uri(path.c_str(), nullptr, nullptr) : nullptr;
    return uri ? uri : "";
}

// Without the mark of the key that presses it: "_Open", where "__" is one that is seen.
std::string withoutMark(const std::string &label) {
    std::string text;
    for (size_t index = 0; index < label.size(); ++index) {
        if (label[index] == '_' && ++index == label.size()) {
            break;
        }
        text += label[index];
    }
    return text;
}

FileFilter readFilter(GVariant *filter) {
    FileFilter read;
    const char *name = "";
    g_autoptr(GVariantIter) rules = nullptr;
    g_variant_get(filter, "(&sa(us))", &name, &rules);
    read.name = name;
    guint32 kind = 0;
    const char *text = "";
    while (g_variant_iter_next(rules, "(u&s)", &kind, &text)) {
        (kind == 0 ? read.patterns : read.types).emplace_back(text);
    }
    return read;
}

// The one that the program had, or null.
GVariant *filterAt(GVariant *options, size_t index) {
    g_autoptr(GVariant) all = g_variant_lookup_value(options, "filters", G_VARIANT_TYPE("a(sa(us))"));
    return all && index < g_variant_n_children(all)
               ? g_variant_get_child_value(all, index)
               : g_variant_lookup_value(options, "current_filter", G_VARIANT_TYPE("(sa(us))"));
}

// "name 2.txt", where there is one already.
fs::path freePath(const fs::path &folder, const fs::path &name) {
    fs::path path = folder / name;
    std::error_code error;
    for (int number = 2; fs::exists(path, error); ++number) {
        path = folder / (name.stem().string() + " " + std::to_string(number) + name.extension().string());
    }
    return path;
}

struct Service {
    GMainLoop *loop;
    GDBusNodeInfo *node;
};

// One that is being answered.
struct Asked {
    GDBusMethodInvocation *invocation;
    GSubprocess *program;
    guint request = 0;
};

void answer(GDBusMethodInvocation *invocation, guint32 response, GVariant *results) {
    if (!results) {
        results = g_variant_new("a{sv}", nullptr);
    }
    g_dbus_method_invocation_return_value(invocation, g_variant_new("(u@a{sv})", response, results));
}

// The program that asked does not want it any longer.
void closeRequest(
    GDBusConnection *,
    const char *,
    const char *,
    const char *,
    const char *,
    GVariant *,
    GDBusMethodInvocation *invocation,
    gpointer program
) {
    g_subprocess_send_signal(G_SUBPROCESS(program), SIGTERM);
    g_dbus_method_invocation_return_value(invocation, nullptr);
}

void chosen(GObject *source, GAsyncResult *result, gpointer data) {
    const std::unique_ptr<Asked> asked(static_cast<Asked *>(data));
    g_autofree char *text = nullptr;
    const bool isRead =
        g_subprocess_communicate_utf8_finish(G_SUBPROCESS(source), result, &text, nullptr, nullptr);
    if (asked->request) {
        g_dbus_connection_unregister_object(
            g_dbus_method_invocation_get_connection(asked->invocation), asked->request
        );
    }
    const bool hasEnded = isRead && g_subprocess_get_if_exited(asked->program) &&
                          g_subprocess_get_exit_status(asked->program) == EXIT_SUCCESS;
    GVariant *results = hasEnded && text && *text
                            ? g_variant_parse(G_VARIANT_TYPE_VARDICT, text, nullptr, nullptr, nullptr)
                            : nullptr;
    answer(asked->invocation, results ? isDone : hasEnded ? isLeft : hasFailed, results);
    if (results) {
        g_variant_unref(results);
    }
    g_object_unref(asked->program);
}

void ask(
    GDBusConnection *bus,
    const char *,
    const char *,
    const char *,
    const char *method,
    GVariant *arguments,
    GDBusMethodInvocation *invocation,
    gpointer data
) {
    const auto &service = *static_cast<Service *>(data);
    const char *handle = "";
    const char *title = "";
    g_autoptr(GVariant) options = nullptr;
    // shortcut: it floats, but does not stay over the window that asked; follow the one that comes here,
    // through xdg-foreign, if somebody loses it behind another.
    g_variant_get(arguments, "(&o&s&s&s@a{sv})", &handle, nullptr, nullptr, &title, &options);
    g_autoptr(GVariant) question = g_variant_ref_sink(g_variant_new("(ss@a{sv})", method, title, options));
    g_autofree char *text = g_variant_print(question, true);
    GSubprocess *program = g_subprocess_new(
        static_cast<GSubprocessFlags>(G_SUBPROCESS_FLAGS_STDIN_PIPE | G_SUBPROCESS_FLAGS_STDOUT_PIPE),
        nullptr,
        "/proc/self/exe",
        "--choose",
        nullptr
    );
    if (!program) {
        answer(invocation, hasFailed, nullptr);
        return;
    }
    static constexpr GDBusInterfaceVTable requests{.method_call = closeRequest};
    auto *asked = new Asked{.invocation = invocation, .program = program};
    asked->request = g_dbus_connection_register_object(
        bus,
        handle,
        g_dbus_node_info_lookup_interface(service.node, "org.freedesktop.impl.portal.Request"),
        &requests,
        g_object_ref(program),
        g_object_unref,
        nullptr
    );
    g_subprocess_communicate_utf8_async(program, text, nullptr, chosen, asked);
}

} // namespace

bool FileFilter::has(const FileEntry &entry) const {
    // By the name of its file, since what is shown may be another.
    g_autofree char *path =
        g_uri_unescape_string(entry.uri.substr(entry.uri.rfind('/') + 1).c_str(), nullptr);
    const std::string name = path ? path : entry.name;
    return std::ranges::any_of(
               patterns,
               [&](const std::string &each) { return fnmatch(each.c_str(), name.c_str(), FNM_CASEFOLD) == 0; }
           ) ||
           std::ranges::any_of(types, [&](const std::string &each) {
               g_autofree char *type = g_content_type_from_mime_type(each.c_str());
               return !entry.type.empty() &&
                      g_content_type_is_a(entry.type.c_str(), type ? type : each.c_str());
           });
}

FileRequest readRequest(const std::string &method, const std::string &title, GVariant *options) {
    FileRequest request{.title = title};
    const auto isTrue = [&](const char *name) {
        gboolean value = false;
        return g_variant_lookup(options, name, "b", &value) && value;
    };
    request.isMultiple = method == "OpenFile" && isTrue("multiple");
    if (method == "SaveFile") {
        request.kind = FileRequest::Kind::Save;
        request.button = tr("Save");
        request.name = textOf(options, "current_name");
    } else if (method == "SaveFiles") {
        request.kind = FileRequest::Kind::Folder;
        request.button = tr("Save");
    } else if (isTrue("directory")) {
        request.kind = FileRequest::Kind::Folder;
    }
    if (const std::string label = withoutMark(textOf(options, "accept_label")); !label.empty()) {
        request.button = label;
    }
    request.folder = uriOf(pathIn(options, "current_folder"));
    if (const fs::path file = pathIn(options, "current_file"); !file.empty()) {
        request.folder = uriOf(file.parent_path());
        request.name = file.filename();
    }
    g_autoptr(GVariant) filters = g_variant_lookup_value(options, "filters", G_VARIANT_TYPE("a(sa(us))"));
    for (gsize index = 0; filters && index < g_variant_n_children(filters); ++index) {
        g_autoptr(GVariant) each = g_variant_get_child_value(filters, index);
        request.filters.push_back(readFilter(each));
    }
    if (g_autoptr(GVariant) now =
            g_variant_lookup_value(options, "current_filter", G_VARIANT_TYPE("(sa(us))"))) {
        const FileFilter filter = readFilter(now);
        const auto found = std::ranges::find(request.filters, filter.name, &FileFilter::name);
        if (found != request.filters.end()) {
            request.filter = static_cast<size_t>(found - request.filters.begin());
        } else if (request.filters.empty()) {
            request.filters.push_back(filter);
        }
    }
    return request;
}

GVariant *writtenAnswer(const std::string &method, GVariant *options, const FileAnswer &answer) {
    std::vector<std::string> uris;
    for (const std::string &uri : answer.uris) {
        // One of the network has a path too, where GVfs has it for those that only know of paths.
        g_autoptr(GFile) file = g_file_new_for_uri(uri.c_str());
        g_autofree char *path = g_file_get_path(file);
        if (const std::string own = path ? uriOf(path) : ""; !own.empty()) {
            uris.push_back(own);
        }
    }
    if (g_autoptr(GVariant) files = g_variant_lookup_value(options, "files", G_VARIANT_TYPE("aay"));
        method == "SaveFiles" && files && !uris.empty()) {
        g_autofree char *folder = g_filename_from_uri(uris.front().c_str(), nullptr, nullptr);
        uris.clear();
        for (gsize index = 0; index < g_variant_n_children(files); ++index) {
            const char *name = "";
            g_variant_get_child(files, index, "^&ay", &name);
            // Only its name: it does not choose another folder.
            uris.push_back(uriOf(freePath(folder, fs::path(name).filename())));
        }
    }
    GVariantBuilder list;
    g_variant_builder_init(&list, G_VARIANT_TYPE_STRING_ARRAY);
    for (const std::string &uri : uris) {
        g_variant_builder_add(&list, "s", uri.c_str());
    }
    GVariantDict results;
    g_variant_dict_init(&results, nullptr);
    g_variant_dict_insert_value(&results, "uris", g_variant_builder_end(&list));
    if (method == "OpenFile") {
        g_variant_dict_insert(&results, "writable", "b", true);
    }
    if (g_autoptr(GVariant) filter = filterAt(options, answer.filter)) {
        g_variant_dict_insert_value(&results, "current_filter", filter);
    }
    // shortcut: what else a program wants to be asked there stays as it proposes it; show them when one needs
    // it.
    if (g_autoptr(GVariant) choices =
            g_variant_lookup_value(options, "choices", G_VARIANT_TYPE("a(ssa(ss)s)"))) {
        GVariantBuilder made;
        g_variant_builder_init(&made, G_VARIANT_TYPE("a(ss)"));
        for (gsize index = 0; index < g_variant_n_children(choices); ++index) {
            const char *id = "";
            const char *value = "";
            g_autoptr(GVariant) values = nullptr;
            g_variant_get_child(choices, index, "(&s&s@a(ss)&s)", &id, nullptr, &values, &value);
            const char *first = "false";
            if (g_variant_n_children(values) > 0) {
                g_variant_get_child(values, 0, "(&s&s)", &first, nullptr);
            }
            g_variant_builder_add(&made, "(ss)", id, *value ? value : first);
        }
        g_variant_dict_insert_value(&results, "choices", g_variant_builder_end(&made));
    }
    return g_variant_dict_end(&results);
}

int serveFileChooser() {
    Service service{g_main_loop_new(nullptr, false), g_dbus_node_info_new_for_xml(interfaces, nullptr)};
    g_bus_own_name(
        G_BUS_TYPE_SESSION,
        serviceName,
        G_BUS_NAME_OWNER_FLAGS_NONE,
        [](GDBusConnection *bus, const char *, gpointer data) {
            static constexpr GDBusInterfaceVTable questions{.method_call = ask};
            auto &service = *static_cast<Service *>(data);
            g_dbus_connection_register_object(
                bus,
                servicePath,
                g_dbus_node_info_lookup_interface(service.node, "org.freedesktop.impl.portal.FileChooser"),
                &questions,
                data,
                nullptr,
                nullptr
            );
        },
        nullptr,
        // There is another one, or no bus.
        [](GDBusConnection *, const char *, gpointer data) {
            g_main_loop_quit(static_cast<Service *>(data)->loop);
        },
        &service,
        nullptr
    );
    g_main_loop_run(service.loop);
    return EXIT_FAILURE;
}

int answerFileChooser() {
    const std::string text{std::istreambuf_iterator<char>(std::cin), {}};
    g_autoptr(GVariant) question =
        g_variant_parse(G_VARIANT_TYPE(questionType), text.c_str(), nullptr, nullptr, nullptr);
    if (!question) {
        return EXIT_FAILURE;
    }
    const char *method = "";
    const char *title = "";
    g_autoptr(GVariant) options = nullptr;
    g_variant_get(question, "(&s&s@a{sv})", &method, &title, &options);
    const FileRequest request = readRequest(method, title, options);
    FileAnswer answer;
    if (const int status =
            showFiles(request.folder.empty() ? nullptr : request.folder.c_str(), &request, &answer);
        status != EXIT_SUCCESS || answer.uris.empty()) {
        return status;
    }
    g_autoptr(GVariant) results = g_variant_ref_sink(writtenAnswer(method, options, answer));
    g_autofree char *written = g_variant_print(results, true);
    std::puts(written);
    return EXIT_SUCCESS;
}

} // namespace dewmorph
