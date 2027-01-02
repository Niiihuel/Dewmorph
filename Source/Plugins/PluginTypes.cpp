//
//  Created by niihuel on 2027/01/01.
//  Copyright (c) 2027 niihuel. All rights reserved.
//

#include "Language/Language.h"
#include "Plugins/PluginJson.h"
#include "Plugins/PluginTypes.h"
#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <fstream>
#include <gio/gio.h>
#include <set>
#include <sstream>
#include <unistd.h>

namespace dewmorph {
namespace {
namespace fs = std::filesystem;

constexpr size_t maxUpdateBytes = 256 * 1024;
constexpr size_t maxIdLength = 64;
constexpr unsigned minIntervalMs = 250;
constexpr unsigned maxIntervalMs = 3600000;
constexpr size_t maxSettings = 1024;
constexpr size_t maxWidgets = 16;
// Of what it says to the user.
constexpr gsize maxAnswer = 300;
constexpr std::pair<const char *, morphglass::WidgetFamily> families[]{
    {"small", morphglass::WidgetFamily::Small},
    {"medium", morphglass::WidgetFamily::Medium},
    {"large", morphglass::WidgetFamily::Large},
    {"extraLarge", morphglass::WidgetFamily::ExtraLarge}
};

bool isValidId(std::string_view id) {
    if (id.empty() || id.size() > maxIdLength) {
        return false;
    }
    return std::ranges::all_of(id, [](unsigned char ch) {
        return (ch >= 'a' && ch <= 'z') || (ch >= '0' && ch <= '9') || ch == '.' || ch == '_' || ch == '-';
    });
}

std::optional<int> integer(const Json &value) {
    int result = 0;
    return value && wp_spa_json_parse_int(value.get(), &result) ? std::optional(result) : std::nullopt;
}

std::optional<uint32_t> parseHexRgb(std::string_view raw) {
    if (raw.size() != 7 || raw.front() != '#') {
        return std::nullopt;
    }
    uint32_t value = 0;
    for (size_t i = 1; i < 7; ++i) {
        const char c = raw[i];
        value <<= 4;
        if (c >= '0' && c <= '9') {
            value |= static_cast<uint32_t>(c - '0');
        } else if (c >= 'a' && c <= 'f') {
            value |= static_cast<uint32_t>(c - 'a' + 10);
        } else if (c >= 'A' && c <= 'F') {
            value |= static_cast<uint32_t>(c - 'A' + 10);
        } else {
            return std::nullopt;
        }
    }
    return value;
}

std::optional<PluginTone> parseToneName(std::string_view name) {
    if (name == "default") return PluginTone::Default;
    if (name == "muted") return PluginTone::Muted;
    if (name == "accent") return PluginTone::Accent;
    if (name == "green") return PluginTone::Green;
    if (name == "yellow") return PluginTone::Yellow;
    if (name == "orange") return PluginTone::Orange;
    if (name == "red") return PluginTone::Red;
    if (name == "blue") return PluginTone::Blue;
    if (name == "cyan") return PluginTone::Cyan;
    if (name == "purple") return PluginTone::Purple;
    if (name == "pink") return PluginTone::Pink;
    return std::nullopt;
}

} // namespace

std::optional<double> floating(const Json &value) {
    float f = 0;
    if (value && wp_spa_json_parse_float(value.get(), &f)) {
        return static_cast<double>(f);
    }
    int i = 0;
    if (value && wp_spa_json_parse_int(value.get(), &i)) {
        return static_cast<double>(i);
    }
    return std::nullopt;
}

std::optional<bool> boolean(const Json &value) {
    gboolean result = FALSE;
    return value && wp_spa_json_parse_boolean(value.get(), &result) ? std::optional(result != FALSE)
                                                                     : std::nullopt;
}

PluginColor parseColor(const Json &value, PluginTone fallback) {
    PluginColor color{.tone = fallback};
    if (!value) {
        return color;
    }
    const std::string raw = text(value);
    if (raw.empty()) {
        return color;
    }
    if (const auto rgb = parseHexRgb(raw)) {
        color.rgb = *rgb;
        return color;
    }
    if (const auto tone = parseToneName(raw)) {
        color.tone = *tone;
    }
    return color;
}

bool isInsideDirectory(const fs::path &candidate, const fs::path &directory) {
    std::error_code ec;
    const fs::path base = fs::canonical(directory, ec);
    if (ec) {
        return false;
    }
    const fs::path resolved = fs::canonical(candidate, ec);
    if (ec) {
        return false;
    }
    auto baseIt = base.begin();
    auto resIt = resolved.begin();
    for (; baseIt != base.end(); ++baseIt, ++resIt) {
        if (resIt == resolved.end() || *baseIt != *resIt) {
            return false;
        }
    }
    return true;
}

namespace {

std::string readFile(const fs::path &path) {
    std::ifstream input(path, std::ios::binary);
    if (!input) {
        return {};
    }
    std::ostringstream buffer;
    buffer << input.rdbuf();
    return buffer.str();
}

std::optional<fs::path> resolveExecutable(const fs::path &directory, const std::string &exec) {
    if (exec.empty()) {
        return std::nullopt;
    }
    const fs::path execPath(exec);
    if (execPath.is_absolute()) {
        return std::nullopt;
    }
    const bool hasSlash = exec.find('/') != std::string::npos;
    const fs::path candidate = (directory / execPath).lexically_normal();
    std::error_code ec;
    if (hasSlash || fs::exists(candidate, ec)) {
        if (!isInsideDirectory(candidate, directory)) {
            return std::nullopt;
        }
        if (access(candidate.c_str(), X_OK) == 0) {
            return fs::canonical(candidate, ec);
        }
        return std::nullopt;
    }
    g_autofree char *found = g_find_program_in_path(exec.c_str());
    if (found && access(found, X_OK) == 0) {
        return fs::path(found);
    }
    return std::nullopt;
}

std::optional<PluginSegment> parseSegment(const Json &obj) {
    const std::string kindStr = text(member(obj, "kind"));
    PluginSegment seg;
    if (const auto minW = floating(member(obj, "minWidth"))) {
        seg.minWidth = std::max(0.0, *minW);
    }
    if (const auto sz = floating(member(obj, "size"))) {
        seg.size = std::max(0.0, *sz);
    }
    if (kindStr == "stacked") {
        seg.kind = SegmentKind::Stacked;
        seg.label = text(member(obj, "label"));
        seg.value = text(member(obj, "value"));
        seg.labelColor = parseColor(member(obj, "labelTone"), PluginTone::Muted);
        seg.valueColor = parseColor(member(obj, "tone"), PluginTone::Default);
    } else if (kindStr == "pair") {
        seg.kind = SegmentKind::Pair;
        seg.label = text(member(obj, "top"));
        seg.value = text(member(obj, "bottom"));
        const PluginColor shared = parseColor(member(obj, "tone"), PluginTone::Default);
        seg.labelColor = member(obj, "topTone") ? parseColor(member(obj, "topTone"), shared.tone) : shared;
        seg.valueColor =
            member(obj, "bottomTone") ? parseColor(member(obj, "bottomTone"), shared.tone) : shared;
    } else if (kindStr == "text") {
        seg.kind = SegmentKind::Text;
        seg.value = text(member(obj, "value"));
        seg.valueColor = parseColor(member(obj, "tone"), PluginTone::Default);
    } else if (kindStr == "symbol") {
        seg.kind = SegmentKind::Symbol;
        seg.value = text(member(obj, "name"));
        if (seg.value.empty()) {
            seg.value = text(member(obj, "value"));
        }
        seg.valueColor = parseColor(member(obj, "tone"), PluginTone::Default);
    } else if (kindStr == "meter") {
        seg.kind = SegmentKind::Meter;
        if (const auto p = floating(member(obj, "progress"))) {
            seg.progress = std::clamp(*p, 0.0, 1.0);
        } else if (const auto v = floating(member(obj, "value"))) {
            seg.progress = std::clamp(*v, 0.0, 1.0);
        }
        seg.valueColor = parseColor(member(obj, "tone"), PluginTone::Accent);
    } else if (kindStr == "image") {
        seg.kind = SegmentKind::Image;
        seg.value = text(member(obj, "svg"));
        seg.valueColor = parseColor(member(obj, "tone"), PluginTone::Default);
    } else {
        return std::nullopt;
    }
    return seg;
}

std::optional<PluginMenuRow> parseMenuRow(const Json &obj, size_t fallbackIndex) {
    const std::string kindStr = text(member(obj, "kind"));
    PluginMenuRow row;
    if (kindStr.empty() || kindStr == "choice") {
        row.kind = PluginMenuRow::Kind::Choice;
    } else if (kindStr == "title") {
        row.kind = PluginMenuRow::Kind::Title;
    } else if (kindStr == "property") {
        row.kind = PluginMenuRow::Kind::Property;
    } else if (kindStr == "switch") {
        row.kind = PluginMenuRow::Kind::Switch;
    } else if (kindStr == "button") {
        row.kind = PluginMenuRow::Kind::Button;
    } else if (kindStr == "note") {
        row.kind = PluginMenuRow::Kind::Note;
    } else if (kindStr == "header") {
        row.kind = PluginMenuRow::Kind::Header;
    } else if (kindStr == "segmented") {
        row.kind = PluginMenuRow::Kind::Segmented;
    } else if (kindStr == "popup") {
        row.kind = PluginMenuRow::Kind::PopUp;
    } else if (kindStr == "footer") {
        row.kind = PluginMenuRow::Kind::Footer;
    } else if (kindStr == "view") {
        row.kind = PluginMenuRow::Kind::View;
        if (const Json content = member(obj, "content")) {
            row.content = {wp_spa_json_get_data(content.get()), wp_spa_json_get_size(content.get())};
        }
    } else {
        return std::nullopt;
    }
    row.id = text(member(obj, "id"));
    if (row.id.empty()) {
        row.id = "row-" + std::to_string(fallbackIndex);
    }
    row.title = text(member(obj, "title"));
    row.detail = text(member(obj, "detail"));
    row.value = text(member(obj, "value"));
    row.icon = text(member(obj, "icon"));
    row.symbol = text(member(obj, "symbol"));
    row.shellAction = text(member(obj, "shellAction"));
    if (const Json tintJson = member(obj, "tint")) {
        row.tint = parseColor(tintJson, PluginTone::Accent);
    }
    const Json optionsJson = member(obj, "options");
    if (optionsJson && wp_spa_json_is_array(optionsJson.get())) {
        g_autoptr(WpIterator) it = wp_spa_json_new_iterator(optionsJson.get());
        g_auto(GValue) val = G_VALUE_INIT;
        for (; wp_iterator_next(it, &val); g_value_unset(&val)) {
            auto *each = static_cast<WpSpaJson *>(g_value_get_boxed(&val));
            if (each && wp_spa_json_is_string(each)) {
                row.options.push_back(text(Json(wp_spa_json_ref(each))));
            }
        }
    }
    if (const auto selected = integer(member(obj, "selected")); selected && *selected >= 0) {
        row.selectedIndex = static_cast<size_t>(*selected);
    }
    row.buttonTitle = text(member(obj, "buttonTitle"));
    row.buttonIcon = text(member(obj, "buttonIcon"));
    row.buttonId = text(member(obj, "buttonId"));
    if (const auto prom = boolean(member(obj, "buttonProminent"))) {
        row.buttonProminent = *prom;
    }
    if (const auto btnEnabled = boolean(member(obj, "buttonEnabled"))) {
        row.buttonEnabled = *btnEnabled;
    }
    row.secondaryId = text(member(obj, "secondaryId"));
    row.secondaryTitle = text(member(obj, "secondaryTitle"));
    if (const auto secCloses = boolean(member(obj, "secondaryClosesMenu"))) {
        row.secondaryClosesMenu = *secCloses;
    }
    const bool defaultCloses =
        row.kind == PluginMenuRow::Kind::Choice || row.kind == PluginMenuRow::Kind::Button;
    row.closesMenu = boolean(member(obj, "closesMenu")).value_or(defaultCloses);
    if (const auto on = boolean(member(obj, "on"))) {
        row.isOn = *on;
        row.hasSwitch = row.kind == PluginMenuRow::Kind::Title;
    }
    if (const auto enabled = boolean(member(obj, "enabled"))) {
        row.isEnabled = *enabled;
    }
    return row;
}

// It is kept in a line of its own.
bool isOneLine(const std::string &value) {
    return !value.empty() && std::ranges::none_of(value, [](unsigned char ch) { return ch < 0x20; });
}

std::optional<PluginSetting> parseSetting(const Json &obj, const fs::path &directory) {
    using Kind = PluginSetting::Kind;
    PluginSetting setting;
    const std::string kind = text(member(obj, "kind"));
    setting.id = text(member(obj, "id"));
    setting.title = text(member(obj, "title"));
    setting.detail = text(member(obj, "detail"));
    if (!isValidId(setting.id) || setting.title.empty()) {
        return std::nullopt;
    }
    const Json usual = member(obj, "default");
    if (kind == "switch") {
        setting.value = boolean(usual).value_or(false) ? "on" : "off";
        return setting;
    }
    if (kind == "title" || kind == "page" || kind == "button" || kind == "secret") {
        setting.kind = kind == "title"    ? Kind::Title
                       : kind == "page"   ? Kind::Page
                       : kind == "button" ? Kind::Button
                                          : Kind::Secret;
        if (const fs::path image = directory / text(member(obj, "image")); isInsideDirectory(image, directory)) {
            setting.image = image;
        }
        return setting;
    }
    if (kind != "popup") {
        return std::nullopt;
    }
    setting.kind = Kind::PopUp;
    forEachObject(member(obj, "options"), [&](const Json &each) {
        PluginSetting::Option option{text(member(each, "value")), text(member(each, "title"))};
        if (isOneLine(option.value)) {
            option.title = option.title.empty() ? option.value : option.title;
            setting.options.push_back(std::move(option));
        }
    });
    if (setting.options.empty()) {
        return std::nullopt;
    }
    setting.value = text(usual);
    if (!setting.takes(setting.value)) {
        setting.value = setting.options.front().value;
    }
    return setting;
}

// Those of a page after it.
void parseSettings(const Json &all, const std::string &page, PluginManifest &manifest) {
    forEachObject(all, [&](const Json &each) {
        auto setting = parseSetting(each, manifest.directory);
        const bool isPage = setting && setting->kind == PluginSetting::Kind::Page;
        if (!setting || (isPage && !page.empty()) || manifest.settings.size() >= maxSettings ||
            std::ranges::find(manifest.settings, setting->id, &PluginSetting::id) != manifest.settings.end()) {
            return;
        }
        setting->page = page;
        const std::string id = setting->id;
        manifest.settings.push_back(std::move(*setting));
        if (isPage) {
            parseSettings(member(each, "settings"), id, manifest);
        }
    });
}

std::optional<PluginWidget> parseWidget(const Json &obj) {
    PluginWidget widget{
        .id = text(member(obj, "id")),
        .name = text(member(obj, "name")),
        .description = text(member(obj, "description")),
        .hasGlass = text(member(obj, "background")) == "glass",
        .shellAction = text(member(obj, "shellAction"))
    };
    forEachMember(member(obj, "families"), [&](const Json &each) {
        for (const auto &[name, family] : families) {
            if (text(each) == name && std::ranges::find(widget.families, family) == widget.families.end()) {
                widget.families.push_back(family);
            }
        }
    });
    std::ranges::sort(widget.families);
    if (widget.families.empty()) {
        widget.families = {morphglass::WidgetFamily::Small};
    }
    return isValidId(widget.id) && !widget.name.empty() ? std::optional(std::move(widget)) : std::nullopt;
}

fs::path exeDirectory() {
    std::error_code ec;
    const fs::path self = fs::read_symlink("/proc/self/exe", ec);
    return ec ? fs::path{} : self.parent_path();
}

} // namespace

bool PluginSetting::takes(const std::string &value) const {
    return kind == Kind::Switch ? value == "on" || value == "off"
                                : std::ranges::find(options, value, &Option::value) != options.end();
}

PluginAnswer tellPlugin(const PluginManifest &plugin, const std::string &setting, const std::string &text) {
    g_autoptr(GSubprocessLauncher) launcher = g_subprocess_launcher_new(
        static_cast<GSubprocessFlags>(G_SUBPROCESS_FLAGS_STDIN_PIPE | G_SUBPROCESS_FLAGS_STDOUT_PIPE)
    );
    g_subprocess_launcher_set_cwd(launcher, plugin.directory.c_str());
    g_subprocess_launcher_setenv(launcher, "DEWMORPH_PLUGIN_ID", plugin.id.c_str(), TRUE);
    const char *words[] = {plugin.executable.c_str(), "--setting", setting.c_str(), nullptr};
    g_autoptr(GSubprocess) process = g_subprocess_launcher_spawnv(launcher, words, nullptr);
    g_autoptr(GBytes) input = g_bytes_new(text.data(), text.size());
    g_autoptr(GBytes) output = nullptr;
    if (!process || !g_subprocess_communicate(process, input, nullptr, &output, nullptr, nullptr)) {
        return {};
    }
    gsize size = 0;
    const auto *said = static_cast<const char *>(g_bytes_get_data(output, &size));
    std::string answer(said ? said : "", std::min(size, maxAnswer));
    answer.erase(std::min(answer.find('\n'), answer.size()));
    const gchar *end = nullptr;
    g_utf8_validate(answer.data(), static_cast<gssize>(answer.size()), &end);
    answer.erase(static_cast<size_t>(end - answer.data()));
    return {g_subprocess_get_successful(process) != FALSE, std::move(answer)};
}

PluginValues PluginManifest::valid(const PluginValues &values) const {
    PluginValues result;
    for (const PluginSetting &each : settings) {
        if (const auto value = values.find(each.id); value != values.end() && each.takes(value->second)) {
            result.insert(*value);
        }
    }
    return result;
}

fs::path userPluginFolder() {
    const auto all = pluginSearchDirectories();
    return all.empty() ? fs::path() : all.front();
}

std::vector<fs::path> pluginSearchDirectories() {
    if (const char *env = std::getenv("DEWMORPH_PLUGINS_DIR"); env && *env) {
        std::vector<fs::path> custom;
        std::istringstream parts(env);
        for (std::string part; std::getline(parts, part, ':');) {
            if (!part.empty()) {
                custom.emplace_back(part);
            }
        }
        return custom;
    }
    std::vector<fs::path> roots;
    if (const char *dataDir = g_get_user_data_dir(); dataDir && *dataDir) {
        roots.push_back(fs::path(dataDir) / "dewmorph" / "plugins");
    }
    roots.emplace_back("/usr/local/share/dewmorph/plugins");
    roots.emplace_back("/usr/lib/dewmorph/plugins");
    if (const fs::path dir = exeDirectory(); !dir.empty()) {
        roots.push_back(dir / "plugins");
    }
    return roots;
}

std::optional<PluginManifest> parsePluginManifest(const fs::path &manifestFile) {
    const std::string raw = readFile(manifestFile);
    if (raw.empty() || raw.size() > maxUpdateBytes) {
        return std::nullopt;
    }
    const Json root(wp_spa_json_new_from_stringn(raw.data(), raw.size()));
    if (!root || !wp_spa_json_is_object(root.get())) {
        return std::nullopt;
    }
    const auto api = integer(member(root, "apiVersion"));
    if (!api || *api != pluginApiVersion) {
        return std::nullopt;
    }
    PluginManifest manifest;
    manifest.apiVersion = *api;
    manifest.id = text(member(root, "id"));
    manifest.name = text(member(root, "name"));
    const std::string exec = text(member(root, "exec"));
    if (!isValidId(manifest.id) || manifest.name.empty() || exec.empty()) {
        return std::nullopt;
    }
    manifest.directory = manifestFile.parent_path();
    const auto resolved = resolveExecutable(manifest.directory, exec);
    if (!resolved) {
        return std::nullopt;
    }
    manifest.executable = *resolved;
    manifest.description = text(member(root, "description"));
    manifest.version = text(member(root, "version"));
    manifest.author = text(member(root, "author"));
    if (const std::string sym = text(member(root, "symbol")); !sym.empty()) {
        manifest.symbol = sym;
    }
    if (const auto tone = parseToneName(text(member(root, "color")))) {
        manifest.color = *tone;
    }
    if (const fs::path icon = manifest.directory / text(member(root, "icon"));
        isInsideDirectory(icon, manifest.directory) && !fs::is_directory(icon)) {
        manifest.icon = icon;
    }
    const std::string mode = text(member(root, "mode"));
    if (mode == "poll") {
        manifest.mode = PluginMode::Poll;
    } else if (mode.empty() || mode == "stream") {
        manifest.mode = PluginMode::Stream;
    } else {
        return std::nullopt;
    }
    if (const auto interval = integer(member(root, "intervalMs"))) {
        manifest.intervalMs = static_cast<unsigned>(
            std::clamp<int>(*interval, static_cast<int>(minIntervalMs), static_cast<int>(maxIntervalMs))
        );
    }
    if (const auto enabled = boolean(member(root, "enabledByDefault"))) {
        manifest.enabledByDefault = *enabled;
    }
    parseSettings(member(root, "settings"), {}, manifest);
    forEachObject(member(root, "widgets"), [&](const Json &each) {
        auto widget = parseWidget(each);
        if (widget && manifest.widgets.size() < maxWidgets &&
            std::ranges::find(manifest.widgets, widget->id, &PluginWidget::id) == manifest.widgets.end()) {
            manifest.widgets.push_back(std::move(*widget));
        }
    });
    return manifest;
}

std::vector<PluginManifest> discoverPlugins(const std::vector<fs::path> &roots) {
    std::vector<PluginManifest> found;
    std::set<std::string> seen;
    for (const fs::path &root : roots) {
        std::error_code ec;
        if (!fs::is_directory(root, ec)) {
            continue;
        }
        std::vector<fs::path> entries;
        for (const auto &entry : fs::directory_iterator(root, ec)) {
            if (entry.is_directory(ec)) {
                entries.push_back(entry.path());
            }
        }
        std::ranges::sort(entries);
        for (const fs::path &dir : entries) {
            const fs::path manifestFile = dir / "plugin.json";
            if (!fs::is_regular_file(manifestFile, ec)) {
                continue;
            }
            if (auto manifest = parsePluginManifest(manifestFile); manifest && seen.insert(manifest->id).second) {
                found.push_back(std::move(*manifest));
            }
        }
    }
    std::ranges::sort(found, [](const PluginManifest &a, const PluginManifest &b) {
        return std::tie(a.name, a.id) < std::tie(b.name, b.id);
    });
    return found;
}

bool parsePluginUpdate(const std::string &jsonLine, PluginItem &item) {
    if (jsonLine.empty() || jsonLine.size() > maxUpdateBytes) {
        return false;
    }
    const Json root(wp_spa_json_new_from_stringn(jsonLine.data(), jsonLine.size()));
    if (!root || !wp_spa_json_is_object(root.get())) {
        return false;
    }
    // Validate JSON structure: at least one recognized top-level field or valid segments/menu/visible.
    const Json segmentsJson = member(root, "segments");
    const Json menuJson = member(root, "menu");
    const Json visibleJson = member(root, "visible");
    const Json a11yJson = member(root, "accessibility");
    const Json widgetsJson = member(root, "widgets");
    if (!segmentsJson && !menuJson && !visibleJson && !a11yJson && !widgetsJson) {
        return false;
    }
    if (segmentsJson && !wp_spa_json_is_array(segmentsJson.get())) {
        return false;
    }
    if (menuJson && !wp_spa_json_is_array(menuJson.get())) {
        return false;
    }
    std::vector<PluginSegment> nextSegments = item.segments;
    if (segmentsJson) {
        nextSegments.clear();
        forEachObject(segmentsJson, [&](const Json &obj) {
            if (auto seg = parseSegment(obj)) {
                nextSegments.push_back(std::move(*seg));
            }
        });
    }
    std::vector<PluginMenuSection> nextMenu = item.menu;
    if (menuJson) {
        nextMenu.clear();
        size_t rowCounter = 0;
        forEachObject(menuJson, [&](const Json &secObj) {
            PluginMenuSection section;
            section.id = text(member(secObj, "id"));
            section.title = text(member(secObj, "title"));
            const Json rowsJson = member(secObj, "rows");
            forEachObject(rowsJson, [&](const Json &rowObj) {
                if (auto row = parseMenuRow(rowObj, rowCounter++)) {
                    section.rows.push_back(std::move(*row));
                }
            });
            if (!section.rows.empty()) {
                nextMenu.push_back(std::move(section));
            }
        });
    }
    if (const Json values = member(root, "settings"); values && wp_spa_json_is_object(values.get())) {
        PluginValues said;
        for (const PluginSetting &each : item.manifest.settings) {
            said[each.id] = text(member(values, each.id.c_str()));
        }
        item.values = item.manifest.valid(said);
    }
    for (const PluginWidget &each : item.manifest.widgets) {
        if (const Json content = member(widgetsJson, each.id.c_str())) {
            item.widgets[each.id] = {wp_spa_json_get_data(content.get()), wp_spa_json_get_size(content.get())};
        }
    }
    item.segments = std::move(nextSegments);
    item.menu = std::move(nextMenu);
    if (a11yJson) {
        item.accessibility = text(a11yJson);
    }
    if (const auto vis = boolean(visibleJson)) {
        item.visible = *vis;
    } else if (segmentsJson) {
        item.visible = !item.segments.empty();
    }
    return true;
}

} // namespace dewmorph
