//
//  Created by niihuel on 2026/12/31.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Applications/PackageService.h"
#include "Images/ImageFile.h"
#include "Language/Language.h"
#include "Updates/UpdateService.h"
#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdlib>
#include <gio/gdesktopappinfo.h>
#include <gio/gio.h>
#include <limits>
#include <set>
#include <utility>

namespace dewmorph {
namespace {

using Source = Package::Source;

constexpr const char *catalogFolder = "/usr/share/swcatalog";
constexpr const char *logFile = "/run/dewmorph-package.log";
// In milliseconds, between two looks at how it goes.
constexpr unsigned stepTime = 500;
// What fits in a page to be read. More words find fewer.
constexpr size_t mostFound = 30;

struct Output {
    bool isDone = false;
    std::string text;
    std::string problem;
};

using Words = std::vector<std::string>;

GSubprocess *launch(const Words &words, GSubprocessFlags flags) {
    std::vector<const char *> all;
    for (const std::string &word : words) {
        all.push_back(word.c_str());
    }
    all.push_back(nullptr);
    g_autoptr(GSubprocessLauncher) launcher = g_subprocess_launcher_new(flags);
    // What they write is read here.
    g_subprocess_launcher_setenv(launcher, "LC_ALL", "C.UTF-8", true);
    return g_subprocess_launcher_spawnv(launcher, all.data(), nullptr);
}

constexpr auto pipes =
    static_cast<GSubprocessFlags>(G_SUBPROCESS_FLAGS_STDOUT_PIPE | G_SUBPROCESS_FLAGS_STDERR_PIPE);

Output outputOf(GSubprocess *program, const char *text, const char *problem) {
    return {
        g_subprocess_get_if_exited(program) && g_subprocess_get_exit_status(program) == 0,
        text ? text : "",
        problem ? problem : ""
    };
}

// Waits for it.
Output run(const Words &words) {
    g_autoptr(GSubprocess) program = launch(words, pipes);
    g_autofree char *text = nullptr;
    g_autofree char *problem = nullptr;
    if (!program || !g_subprocess_communicate_utf8(program, nullptr, nullptr, &text, &problem, nullptr)) {
        return {};
    }
    return outputOf(program, text, problem);
}

template <class Visit> void forEachLine(std::string_view text, const Visit &visit) {
    while (!text.empty()) {
        const size_t end = std::min(text.find('\n'), text.size());
        visit(text.substr(0, end));
        text.remove_prefix(std::min(end + 1, text.size()));
    }
}

// The first thing that went wrong, as pacman tells it.
std::string problemIn(std::string_view text) {
    constexpr std::string_view mark = "error: ";
    std::string found;
    forEachLine(text, [&](std::string_view line) {
        if (found.empty() && line.starts_with(mark)) {
            found = line.substr(mark.size());
        }
    });
    if (found.starts_with("failed retrieving file")) {
        // The list that it is in is as old as the last update.
        return tr("It cannot be downloaded. Install the updates first, and look at the connection.");
    }
    return found;
}

// Those of the catalog are in JPEG XL, which the kit does not read. What does comes with FFmpeg.
std::shared_ptr<const morphglass::Image> unpackedPicture(const std::string &file) {
    g_autoptr(GSubprocess) program = launch(
        {"djxl", file, "-", "--output_format", "png"},
        static_cast<GSubprocessFlags>(G_SUBPROCESS_FLAGS_STDOUT_PIPE | G_SUBPROCESS_FLAGS_STDERR_SILENCE)
    );
    g_autoptr(GBytes) bytes = nullptr;
    if (!program || !g_subprocess_communicate(program, nullptr, nullptr, &bytes, nullptr, nullptr)) {
        return nullptr;
    }
    gsize size = 0;
    const auto *data = static_cast<const uint8_t *>(g_bytes_get_data(bytes, &size));
    return size > 0 ? morphglass::Image::fromData({data, size}) : nullptr;
}

std::shared_ptr<const morphglass::Image> pictureOf(const std::string &file) {
    const auto picture = file.empty()             ? nullptr
                         : file.ends_with(".jxl") ? unpackedPicture(file)
                                                  : loadImage(file);
    if (!picture) {
        return nullptr;
    }
    const auto size = picture->pixelSize();
    return morphglass::Image::fromSource(
        picture->source(), std::max(size.width, size.height) / Application::iconSide
    );
}

// Of the list that Flatpak keeps of Flathub, for all or for the user.
std::string flathubIcon(const std::string &id) {
    std::error_code ignored;
    g_autofree char *own = g_build_filename(g_get_user_data_dir(), "flatpak", nullptr);
    for (const std::string folder : {std::string("/var/lib/flatpak"), std::string(own)}) {
        const std::string icon = folder + "/appstream/flathub/x86_64/active/icons/64x64/" + id + ".png";
        if (std::filesystem::exists(icon, ignored)) {
            return icon;
        }
    }
    return {};
}

} // namespace

// MARK: What the programs write

std::map<std::string, std::string> readOwners(std::string_view text) {
    constexpr std::string_view middle = " is owned by ";
    std::map<std::string, std::string> owners;
    forEachLine(text, [&](std::string_view line) {
        if (const size_t at = line.rfind(middle); at != std::string_view::npos) {
            const auto package = line.substr(at + middle.size());
            owners[std::string(line.substr(0, at))] = package.substr(0, package.find(' '));
        }
    });
    return owners;
}

std::map<std::string, Package> readPackages(std::string_view text) {
    std::map<std::string, Package> packages;
    Package *last = nullptr;
    forEachLine(text, [&](std::string_view line) {
        const size_t colon = line.find(" : ");
        if (colon == std::string_view::npos || line.starts_with(' ')) {
            return;
        }
        const auto title = line.substr(0, line.find_last_not_of(' ', colon) + 1);
        const std::string value(line.substr(colon + 3));
        if (title == "Name") {
            last = &packages[value];
            last->name = value;
            last->isInstalled = true;
        } else if (last && title == "Version") {
            last->version = value;
        } else if (last && title == "Description") {
            last->summary = value;
        } else if (last && title == "Installed Size") {
            last->size = bytesOf(value);
        }
    });
    return packages;
}

PackageChange readChange(const std::string &name, std::string_view text, std::string_view problem) {
    PackageChange change;
    forEachLine(text, [&](std::string_view line) {
        const size_t space = line.find(' ');
        if (space == std::string_view::npos) {
            return;
        }
        change.size += std::strtoull(std::string(line.substr(space + 1)).c_str(), nullptr, 10);
        if (line.substr(0, space) != name) {
            change.others.emplace_back(line.substr(0, space));
        }
    });
    constexpr std::string_view needed = " required by ";
    forEachLine(problem, [&](std::string_view line) {
        if (const size_t at = line.rfind(needed); at != std::string_view::npos) {
            const std::string by(line.substr(at + needed.size()));
            if (std::ranges::find(change.neededBy, by) == change.neededBy.end()) {
                change.neededBy.push_back(by);
            }
        }
    });
    change.problem = problemIn(problem);
    return change;
}

uint64_t bytesOf(std::string_view size) {
    const std::string text(size);
    char *rest = nullptr;
    const double number = g_ascii_strtod(text.c_str(), &rest);
    // There may be a space that does not break before the unit.
    const std::string_view unit = std::string_view(rest).substr(
        std::min(std::string_view(rest).find_first_of("BbKkMGT"), std::string_view(rest).size())
    );
    if (unit.empty() || number <= 0) {
        return 0;
    }
    constexpr std::string_view order = "BKMGT";
    const auto power = order.find(static_cast<char>(std::toupper(static_cast<unsigned char>(unit[0]))));
    const double step = unit.size() > 1 && unit[1] == 'i' ? 1024 : 1000;
    return static_cast<uint64_t>(std::llround(number * std::pow(step, static_cast<double>(power))));
}

std::string escapedForUnit(std::string_view text) {
    std::string escaped;
    for (const char letter : text) {
        if (g_ascii_isalnum(letter) || letter == '_' || letter == ':') {
            escaped += letter;
        } else {
            char code[5];
            g_snprintf(code, sizeof(code), "\\x%02x", static_cast<unsigned char>(letter));
            escaped += code;
        }
    }
    return escaped;
}

std::string packageUnit(bool isInstalling, const std::vector<std::string> &names) {
    std::string words = isInstalling ? "install" : "remove";
    for (const std::string &name : names) {
        words += ":" + name;
    }
    return "dewmorph-package@" + escapedForUnit(words) + ".service";
}

// MARK: The catalog

struct CatalogReader::Parser {
    static constexpr size_t none = std::numeric_limits<size_t>::max();

    // How well a text is understood, the best one the least.
    size_t rankOf(const char *language) const {
        if (!language) {
            return languages.size();
        }
        const auto found = std::ranges::find(languages, language);
        return found == languages.end() ? none : static_cast<size_t>(found - languages.begin());
    }

    // The better one of those that there are.
    void take(std::string &to, size_t &rank) {
        if (now < rank) {
            rank = now;
            to = text;
        }
    }

    static const char *valueOf(const char **names, const char **values, const char *wanted) {
        for (; *names; ++names, ++values) {
            if (g_str_equal(*names, wanted)) {
                return *values;
            }
        }
        return nullptr;
    }

    void begin(const std::string &element, const char **names, const char **values) {
        ++depth;
        text.clear();
        if (depth == 1) {
            const char *of = valueOf(names, values, "origin");
            origin = of ? of : "";
        } else if (depth == 2) {
            const char *kind = valueOf(names, values, "type");
            isApplication = element == "component" && kind && g_str_equal(kind, "desktop-application");
            package = {};
            nameRank = none;
            summaryRank = none;
            iconSide = 0;
        } else if (depth == 3) {
            now = rankOf(valueOf(names, values, "xml:lang"));
            const char *kind = valueOf(names, values, "type");
            const char *width = valueOf(names, values, "width");
            const char *scale = valueOf(names, values, "scale");
            isCached = element == "icon" && kind && g_str_equal(kind, "cached") && !scale;
            side = isCached && width ? std::atoi(width) : 0;
        }
    }

    void finish(const std::string &element) {
        Application &application = package.application;
        if (depth == 3 && element == "name") {
            // It is found by all of them.
            application.words += text + " ";
            take(application.name, nameRank);
        } else if (depth == 3 && element == "summary") {
            take(package.summary, summaryRank);
        } else if (depth == 3 && element == "id") {
            application.id = text;
        } else if (depth == 3 && element == "pkgname") {
            package.name = text;
        } else if (depth == 3 && isCached && (side == 64 || (side > iconSide && iconSide != 64))) {
            iconSide = side;
            const std::string pixels = std::to_string(side);
            package.icon =
                std::string(catalogFolder) + "/icons/" + origin + "/" + pixels + "x" + pixels + "/" + text;
        } else if (depth == 4 && element == "keyword") {
            application.words += text + " ";
        } else if (depth == 2 && isApplication && !package.name.empty() && !application.name.empty()) {
            application.words += package.name;
            all->push_back(std::move(package));
        }
        --depth;
    }

    static void started(
        GMarkupParseContext *,
        const char *element,
        const char **names,
        const char **values,
        gpointer self,
        GError **
    ) {
        static_cast<Parser *>(self)->begin(element, names, values);
    }

    static void ended(GMarkupParseContext *, const char *element, gpointer self, GError **) {
        static_cast<Parser *>(self)->finish(element);
    }

    static void wrote(GMarkupParseContext *, const char *text, gsize size, gpointer self, GError **) {
        auto &parser = *static_cast<Parser *>(self);
        if (parser.isApplication && parser.depth <= 4) {
            parser.text.append(text, size);
        }
    }

    std::vector<std::string> languages;
    std::vector<Package> *all;
    GMarkupParseContext *context = nullptr;
    int depth = 0;
    std::string origin;
    std::string text;
    bool isApplication = false;
    Package package;
    size_t now = none;
    size_t nameRank = none;
    size_t summaryRank = none;
    bool isCached = false;
    int side = 0;
    int iconSide = 0;
};

CatalogReader::CatalogReader(std::vector<std::string> languages, std::vector<Package> &all)
    : parser_(std::make_unique<Parser>()) {
    static constexpr GMarkupParser parser{Parser::started, Parser::ended, Parser::wrote, nullptr, nullptr};
    parser_->languages = std::move(languages);
    parser_->all = &all;
    parser_->context =
        g_markup_parse_context_new(&parser, static_cast<GMarkupParseFlags>(0), parser_.get(), nullptr);
}

CatalogReader::~CatalogReader() {
    g_markup_parse_context_free(parser_->context);
}

bool CatalogReader::read(std::string_view part) {
    return g_markup_parse_context_parse(
        parser_->context, part.data(), static_cast<gssize>(part.size()), nullptr
    );
}

// MARK: The service

PackageService::PackageService(Handler changed) : handler_(std::make_shared<Handler>(std::move(changed))) {
    loop_.start(
        [this] {
            read();
            return true;
        },
        [] {}
    );
}

PackageService::~PackageService() {
    loop_.stop();
}

void PackageService::read() {
    struct Entry {
        Application application;
        std::string file;
    };

    std::vector<Entry> entries;
    std::vector<Package> all;
    Words ask{"pacman", "-Qo", "--"};
    std::map<std::string, Package> flatpaks;
    for (Application &application : installedApplications()) {
        g_autoptr(GDesktopAppInfo) entry = g_desktop_app_info_new(application.id.c_str());
        const char *file = entry ? g_desktop_app_info_get_filename(entry) : nullptr;
        if (!file) {
            continue;
        }
        g_autofree char *flatpak = g_desktop_app_info_get_string(entry, "X-Flatpak");
        if (!flatpak) {
            ask.push_back(file);
            entries.push_back({std::move(application), file});
            continue;
        }
        const bool isOfUser = std::string_view(file).starts_with(g_get_home_dir());
        const char *summary = g_app_info_get_description(G_APP_INFO(entry));
        all.push_back(
            {.source = isOfUser ? Source::UserFlatpak : Source::Flatpak,
             .name = flatpak,
             .application = std::move(application),
             .summary = summary ? summary : "",
             .isInstalled = true}
        );
    }
    if (!all.empty()) {
        const Output list = dewmorph::run({"flatpak", "list", "--app", "--columns=application,version,size"});
        forEachLine(list.text, [&](std::string_view line) {
            g_auto(GStrv) parts = g_strsplit(std::string(line).c_str(), "\t", 3);
            for (Package &each : all) {
                if (g_strv_length(parts) == 3 && each.name == parts[0]) {
                    each.version = parts[1];
                    each.size = bytesOf(parts[2]);
                }
            }
        });
    }
    // Those that nobody owns are told as errors, and the others are there all the same.
    const auto owners =
        entries.empty() ? std::map<std::string, std::string>() : readOwners(dewmorph::run(ask).text);
    std::map<std::string, std::vector<Application>> applications;
    for (Entry &entry : entries) {
        if (const auto owner = owners.find(entry.file); owner != owners.end()) {
            applications[owner->second].push_back(std::move(entry.application));
        }
    }
    Words names{"pacman", "-Qi", "--"};
    for (const auto &[name, each] : applications) {
        names.push_back(name);
    }
    const auto packages =
        applications.empty() ? std::map<std::string, Package>() : readPackages(dewmorph::run(names).text);
    for (auto &[name, each] : applications) {
        const auto package = packages.find(name);
        if (package == packages.end()) {
            continue;
        }
        // "LibreOffice" and not "LibreOffice Calc".
        std::ranges::stable_sort(each, {}, [](const Application &one) { return one.name.size(); });
        Package made = package->second;
        made.application = std::move(each.front());
        for (size_t index = 1; index < each.size(); ++index) {
            made.others.push_back(each[index].name);
        }
        // By what the others are for too.
        for (size_t index = 1; index < each.size(); ++index) {
            made.application.words += " " + each[index].name;
        }
        all.push_back(std::move(made));
    }
    std::ranges::sort(all, {}, [](const Package &each) {
        g_autofree char *name = g_utf8_casefold(each.application.name.c_str(), -1);
        return std::pair(std::string(name), each.name);
    });
    state_.installed = std::move(all);
    state_.isRead = true;
    publish();
}

void PackageService::readCatalog() {
    if (std::exchange(hasReadCatalog_, true)) {
        return;
    }
    const std::string folder = std::string(catalogFolder) + "/xml";
    std::vector<std::string> languages;
    for (const char *const *each = g_get_language_names(); *each; ++each) {
        languages.emplace_back(*each);
    }
    g_autoptr(GDir) files = g_dir_open(folder.c_str(), 0, nullptr);
    for (const char *name = files ? g_dir_read_name(files) : nullptr; name; name = g_dir_read_name(files)) {
        if (!g_str_has_suffix(name, ".xml.gz")) {
            continue;
        }
        g_autoptr(GFile) file = g_file_new_build_filename(folder.c_str(), name, nullptr);
        g_autoptr(GFileInputStream) packed = g_file_read(file, nullptr, nullptr);
        if (!packed) {
            continue;
        }
        g_autoptr(GZlibDecompressor) unpacker = g_zlib_decompressor_new(G_ZLIB_COMPRESSOR_FORMAT_GZIP);
        g_autoptr(GInputStream) stream =
            g_converter_input_stream_new(G_INPUT_STREAM(packed), G_CONVERTER(unpacker));
        CatalogReader reader(languages, catalog_);
        std::vector<char> part(1 << 16);
        gssize size = 0;
        while ((size = g_input_stream_read(stream, part.data(), part.size(), nullptr, nullptr)) > 0 &&
               reader.read({part.data(), static_cast<size_t>(size)})) {
        }
    }
    std::ranges::transform(catalog_, std::back_inserter(names_), &Package::application);
    state_.hasCatalog = !catalog_.empty();
}

void PackageService::find(const std::string &text) {
    loop_.perform([this, text] {
        state_.wanted = text;
        state_.found.clear();
        if (!text.empty()) {
            readCatalog();
            std::set<std::string> taken;
            for (const Package &each : state_.installed) {
                taken.insert(each.name);
            }
            for (const size_t index : findApplications(names_, text, std::nullopt)) {
                // One may have several applications, and be in two lists.
                if (state_.found.size() < mostFound && taken.insert(catalog_[index].name).second) {
                    state_.found.push_back(catalog_[index]);
                }
            }
        }
        publish();
        if (!state_.found.empty()) {
            loop_.perform([this, text] { loadIcon(text, 0); });
        }
    });
}

// One each time, for what is typed meanwhile not to wait for all of them.
void PackageService::loadIcon(const std::string &text, size_t index) {
    if (text != state_.wanted || index >= state_.found.size()) {
        return;
    }
    Package &package = state_.found[index];
    if (!package.application.icon) {
        const auto same = std::ranges::find(catalog_, package.name, &Package::name);
        if (!same->application.icon) {
            same->application.icon = pictureOf(package.icon);
        }
        package.application.icon = same->application.icon;
    }
    // The first ones are those that are seen.
    if (index < 8 || index + 1 == state_.found.size()) {
        publish();
    }
    loop_.perform([this, text, index] { loadIcon(text, index + 1); });
}

void PackageService::ask(const Package &package) {
    loop_.perform([this, package] {
        state_.asked = package.name;
        state_.change.reset();
        publish();
        PackageChange change;
        if (package.source == Source::System) {
            Words words{"pacman", package.isInstalled ? "-Rs" : "-S"};
            for (const char *word : {"--print", "--print-format", "%n %s", "--"}) {
                words.emplace_back(word);
            }
            words.push_back(package.name);
            const Output output = dewmorph::run(words);
            // Who needs it goes with the rest, and only the error is apart.
            change = output.isDone ? readChange(package.name, output.text, "")
                                   : readChange(package.name, "", output.text + "\n" + output.problem);
        } else {
            change.size = package.size;
        }
        change.isInstalling = !package.isInstalled;
        state_.change = std::move(change);
        publish();
    });
}

void PackageService::ask(const std::vector<std::string> &names) {
    loop_.perform([this, names, number = ++asked_] {
        if (number != asked_) {
            return;
        }
        PackageChange change{.isInstalling = true};
        if (!names.empty()) {
            Words words{"pacman", "-S", "--needed", "--print", "--print-format", "%n %s", "--"};
            words.insert(words.end(), names.begin(), names.end());
            const Output output = dewmorph::run(words);
            change = readChange("", output.isDone ? output.text : "", output.problem);
            change.isInstalling = true;
        }
        state_.change = std::move(change);
        publish();
    });
}

void PackageService::suggest(const std::vector<Suggestion> &all) {
    loop_.perform([this, all] {
        readCatalog();
        Words words{"pacman", "-Si", "--"};
        std::ranges::transform(all, std::back_inserter(words), &Suggestion::package);
        const auto known = readPackages(dewmorph::run(words).text);
        state_.suggested.clear();
        for (const Suggestion &each : all) {
            const auto installed = std::ranges::find(state_.installed, each.package, &Package::name);
            const bool isInstalled = installed != state_.installed.end();
            if (!isInstalled && !known.contains(each.package)) {
                continue;
            }
            Package one{.name = each.package, .application = {.name = each.name}, .summary = each.kind};
            one.isInstalled = isInstalled;
            if (isInstalled) {
                one.application.icon = installed->application.icon;
            }
            const auto listed = std::ranges::find(catalog_, each.package, &Package::name);
            if (!one.application.icon && listed != catalog_.end()) {
                one.application.icon = pictureOf(listed->icon);
            }
            if (!one.application.icon && !each.flathub.empty()) {
                one.application.icon = pictureOf(flathubIcon(each.flathub));
            }
            state_.suggested.push_back(std::move(one));
        }
        publish();
    });
}

void PackageService::install(const std::vector<std::string> &names) {
    loop_.perform([this, names] {
        if (!state_.changing.empty() || names.empty()) {
            return;
        }
        for (const std::string &name : names) {
            state_.changing += (state_.changing.empty() ? "" : " ") + name;
        }
        state_.problem.clear();
        run({"systemctl", "start", packageUnit(true, names)}, true, [this](const std::string &problem) {
            state_.changing.clear();
            state_.problem = problem;
            read();
        });
    });
}

void PackageService::change(const Package &package) {
    loop_.perform([this, package] {
        if (!state_.changing.empty()) {
            return;
        }
        state_.changing = package.name;
        state_.problem.clear();
        const bool isOfSystem = package.source == Source::System;
        const Words words =
            isOfSystem ? Words{"systemctl", "start", packageUnit(!package.isInstalled, {package.name})}
                       : Words{
                             "flatpak",
                             "uninstall",
                             "--noninteractive",
                             package.source == Source::UserFlatpak ? "--user" : "--system",
                             package.name
                         };
        run(words, isOfSystem, [this, package](const std::string &problem) { end(package, problem); });
    });
}

void PackageService::run(
    const std::vector<std::string> &words, bool isOfSystem, std::function<void(const std::string &)> end
) {
    state_.step.clear();
    state_.progress = 0;
    state_.wasRefused = false;
    publish();

    struct Work {
        PackageService *service;
        std::function<void(const std::string &)> end;
        bool isOfSystem;
    };

    // What it says on the way is not waited for, or closing the settings would end it in the middle.
    g_autoptr(GSubprocess) program = launch(
        words,
        static_cast<GSubprocessFlags>(G_SUBPROCESS_FLAGS_STDOUT_SILENCE | G_SUBPROCESS_FLAGS_STDERR_PIPE)
    );
    if (!program) {
        end(isOfSystem ? tr("It needs systemd.") : tr("It needs Flatpak."));
        return;
    }
    if (isOfSystem) {
        std::error_code ignored;
        logBefore_ = std::filesystem::last_write_time(logFile, ignored);
        loop_.perform([this] { follow(); }, stepTime);
    }
    g_subprocess_communicate_utf8_async(
        program,
        nullptr,
        nullptr,
        [](GObject *source, GAsyncResult *result, gpointer data) {
            const std::unique_ptr<Work> work(static_cast<Work *>(data));
            GSubprocess *program = G_SUBPROCESS(source);
            g_autofree char *text = nullptr;
            g_autofree char *problem = nullptr;
            g_subprocess_communicate_utf8_finish(program, result, &text, &problem, nullptr);
            const Output output = outputOf(program, text, problem);
            std::string told;
            const auto has = [&](const char *words) {
                return output.problem.find(words) != std::string::npos;
            };
            bool &wasRefused = work->service->state_.wasRefused;
            wasRefused = !output.isDone && (has("Access denied") || has("authentication required") ||
                                            has("Authentication required"));
            // Who does not give the password knows it.
            if (!output.isDone && !wasRefused) {
                g_autofree char *log = nullptr;
                if (work->isOfSystem && has("Job for")) {
                    g_file_get_contents(logFile, &log, nullptr, nullptr);
                }
                told = problemIn(log ? log : output.problem);
                if (told.empty()) {
                    told = has("not found") ? tr("It needs the package of Dewmorph to be installed.")
                                            : tr("Its installer ended without saying why.");
                }
            }
            work->end(told);
        },
        new Work{this, std::move(end), isOfSystem}
    );
}

void PackageService::follow() {
    if (state_.changing.empty()) {
        return;
    }
    std::error_code error;
    // Until the password is given there is only that of the last time.
    if (const auto time = std::filesystem::last_write_time(logFile, error); !error && time != logBefore_) {
        g_autofree char *log = nullptr;
        g_file_get_contents(logFile, &log, nullptr, nullptr);
        const UpdatesState now = readUpdateLog(log ? log : "");
        if (now.step != state_.step) {
            state_.step = now.step;
            state_.progress = now.progress;
            publish();
        }
    }
    loop_.perform([this] { follow(); }, stepTime);
}

void PackageService::end(const Package &package, const std::string &problem) {
    state_.changing.clear();
    state_.problem = problem;
    state_.refused = problem.empty() ? "" : package.name;
    state_.change.reset();
    state_.asked.clear();
    read();
    find(state_.wanted);
    // For its page, which now says something else, unless it is gone.
    const auto now = std::ranges::find(state_.installed, package.name, &Package::name);
    if (now != state_.installed.end()) {
        ask(*now);
    } else if (!package.isInstalled) {
        ask(package);
    }
}

void PackageService::publish() {
    performOnMainThread([handler = std::weak_ptr(handler_), state = state_] {
        if (const auto changed = handler.lock()) {
            (*changed)(state);
        }
    });
}

} // namespace dewmorph
