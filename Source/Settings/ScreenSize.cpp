//
//  Created by niihuel on 2026/12/31.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Settings/ScreenSize.h"
#include "Language/Language.h"
#include "Services/Json.h"
#include "Settings/Shortcuts.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <format>
#include <gio/gio.h>
#include <regex>
#include <utility>

namespace dewmorph {
namespace {

// Of the protocol: a scale is a number of these.
constexpr double parts = 120;
constexpr double usualDensity = 127;
// From one size to the next.
constexpr double step = 1.125;
// Less than this is hardly seen.
constexpr double leastStep = 1.08;

int numberOf(const Json &value) {
    int result = 0;
    return value && wp_spa_json_parse_int(value.get(), &result) ? result : 0;
}

int partsOf(double scale) {
    return static_cast<int>(std::lround(scale * parts));
}

std::string escaped(const std::string &name) {
    static const std::regex special(R"([.^$|()\[\]{}*+?\\])");
    return std::regex_replace(name, special, R"(\$&)");
}

// Where the braces that open before this place close, or the end.
size_t endOfBlock(const std::string &text, size_t start) {
    size_t depth = 1;
    for (size_t index = start; index < text.size(); ++index) {
        if (text.compare(index, 2, "//") == 0) {
            index = std::min(text.find('\n', index), text.size());
        } else if (text[index] == '"') {
            index = std::min(text.find('"', index + 1), text.size());
        } else if (text[index] == '{') {
            ++depth;
        } else if (text[index] == '}' && --depth == 0) {
            return index;
        }
    }
    return text.size();
}

} // namespace

std::optional<Screen> readScreen(const std::string &answer) {
    const Json output(wp_spa_json_new_from_string(answer.c_str()));
    const Json logical = member(output, "logical");
    const Json modes = member(output, "modes");
    const Json current = member(output, "current_mode");
    int index = 0;
    if (!logical || !modes || !wp_spa_json_is_array(modes.get()) || !current ||
        !wp_spa_json_parse_int(current.get(), &index)) {
        return std::nullopt;
    }
    Json mode;
    g_autoptr(WpSpaJsonParser) all = wp_spa_json_parser_new_array(modes.get());
    for (int each = 0; each <= index; ++each) {
        mode.reset(wp_spa_json_parser_get_json(all));
    }
    Screen screen{.name = text(member(output, "name"))};
    screen.width = numberOf(member(mode, "width"));
    screen.height = numberOf(member(mode, "height"));
    const Json scale = member(logical, "scale");
    float now = 0;
    if (screen.width <= 0 || screen.height <= 0 || !scale || !wp_spa_json_parse_float(scale.get(), &now) ||
        now <= 0) {
        return std::nullopt;
    }
    screen.scale = partsOf(now) / parts;
    if (const Json size = member(output, "physical_size"); size && wp_spa_json_is_array(size.get())) {
        g_autoptr(WpSpaJsonParser) sides = wp_spa_json_parser_new_array(size.get());
        int length = 0;
        int other = 0;
        if (wp_spa_json_parser_get_int(sides, &length) && wp_spa_json_parser_get_int(sides, &other)) {
            screen.length = std::max(length, other);
        }
    }
    if ((numberOf(member(logical, "width")) < numberOf(member(logical, "height"))) !=
        (screen.width < screen.height)) {
        std::swap(screen.width, screen.height);
    }
    for (const char *part : {"make", "model", "serial"}) {
        const std::string word = text(member(output, part));
        screen.fullName += (screen.fullName.empty() ? "" : " ") + (word.empty() ? tr("Unknown") : word);
    }
    return screen;
}

double usualScale(const Screen &screen) {
    if (screen.length <= 0) {
        return screen.scale;
    }
    const double scale =
        std::max(1.0, std::max(screen.width, screen.height) / (screen.length / 25.4) / usualDensity);
    // A whole one is sharper in the programs that know of no other.
    const double whole = std::round(scale);
    return std::abs(whole / scale - 1) <= 0.1 ? whole : scale;
}

std::vector<double> screenScales(const Screen &screen) {
    // The nearest one to what is wanted, from the least to the most.
    const auto nearest = [&](double wanted, double least, double most) {
        std::optional<int> best;
        for (int each = static_cast<int>(std::ceil(least)); each <= most; ++each) {
            const bool isWhole = screen.width * static_cast<int>(parts) % each == 0 &&
                                 screen.height * static_cast<int>(parts) % each == 0;
            if (isWhole &&
                (!best || std::abs(std::log(each / wanted)) < std::abs(std::log(*best / wanted)))) {
                best = each;
            }
        }
        return best;
    };
    constexpr double largest = 4 * parts;
    std::vector<int> all{partsOf(screen.scale)};
    const auto usual = nearest(usualScale(screen) * parts, parts, largest);
    for (auto each = usual; each && all.size() < 4;
         each = nearest(*each * step, *each * leastStep, largest)) {
        all.push_back(*each);
    }
    auto each = usual;
    for (int count = 0; each && count < 2; ++count) {
        if (each = nearest(*each / step, parts, *each / leastStep); each) {
            all.push_back(*each);
        }
    }
    std::ranges::sort(all, std::greater());
    const auto rest = std::ranges::unique(all);
    all.erase(rest.begin(), rest.end());
    std::vector<double> scales;
    std::ranges::transform(all, std::back_inserter(scales), [](int each) { return each / parts; });
    return scales;
}

std::string screenSizeText(const Screen &screen, double scale) {
    return std::format("{} × {}", std::lround(screen.width / scale), std::lround(screen.height / scale));
}

std::optional<std::string> withScale(const std::string &configuration, const Screen &screen, double scale) {
    // One that is out of use begins with "/-" or "//".
    const std::regex start(
        R"re((?:^|\n)[ \t]*output[ \t]+"(?:)re" + escaped(screen.name) + "|" + escaped(screen.fullName) +
            R"re()"[ \t]*\{)re",
        std::regex::icase
    );
    std::smatch found;
    if (!std::regex_search(configuration, found, start)) {
        return std::nullopt;
    }
    const auto from = static_cast<size_t>(found.position() + found.length());
    const size_t end = endOfBlock(configuration, from);
    const std::string written = std::format("{:.6g}", scale);
    std::string block = configuration.substr(from, end - from);
    static const std::regex line(R"re((^|[\n;])([ \t]*scale[ \t]+)[0-9.]+)re");
    if (std::smatch known; std::regex_search(block, known, line)) {
        block.replace(
            static_cast<size_t>(known.position()),
            static_cast<size_t>(known.length()),
            known[1].str() + known[2].str() + written
        );
    } else {
        block.insert(0, "\n    scale " + written + (block.starts_with('\n') ? "" : "\n"));
    }
    return configuration.substr(0, from) + block + configuration.substr(end);
}

std::optional<Screen> userScreen() {
    if (!isNiri()) {
        return std::nullopt;
    }
    std::array<char *, 5> words{
        const_cast<char *>("niri"),
        const_cast<char *>("msg"),
        const_cast<char *>("--json"),
        const_cast<char *>("focused-output"),
        nullptr
    };
    g_autofree char *answer = nullptr;
    const auto flags = static_cast<GSpawnFlags>(G_SPAWN_SEARCH_PATH | G_SPAWN_STDERR_TO_DEV_NULL);
    const bool isAnswered = g_spawn_sync(
        nullptr, words.data(), nullptr, flags, nullptr, nullptr, &answer, nullptr, nullptr, nullptr
    );
    return isAnswered && answer ? readScreen(answer) : std::nullopt;
}

std::string setUserScale(const Screen &screen, double scale) {
    const auto files = configurationFiles();
    if (!isNiri() || !std::filesystem::is_regular_file(files.front())) {
        return tr("There is no configuration of niri to write it in");
    }
    std::filesystem::path file = files.front();
    std::string before = readConfiguration(file);
    std::string after = before + (before.empty() || before.ends_with('\n') ? "" : "\n") +
                        std::format("output \"{}\" {{\n    scale {:.6g}\n}}\n", screen.name, scale);
    for (const auto &each : files) {
        const std::string text = readConfiguration(each);
        if (const auto changed = withScale(text, screen, scale)) {
            file = each;
            before = text;
            after = *changed;
            break;
        }
    }
    if (!writeConfiguration(file, after)) {
        return file.filename().string() + tr(" cannot be written");
    }
    if (!isAccepted(files.front())) {
        writeConfiguration(file, before);
        return tr("niri does not accept it, and nothing was changed");
    }
    return "";
}

} // namespace dewmorph
