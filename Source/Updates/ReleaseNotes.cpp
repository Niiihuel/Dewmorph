//
//  Created by niihuel on 2027/01/01.
//  Copyright (c) 2027 niihuel. All rights reserved.
//

#include "Updates/ReleaseNotes.h"
#include "Language/Language.h"
#include "Services/Download.h"
#include "Services/Json.h"
#include <algorithm>
#include <fstream>
#include <optional>

namespace dewmorph {
namespace {

using Kind = NoteBlock::Kind;

constexpr std::string_view gitHub = "https://github.com/";
constexpr size_t mostBlocks = 80;
constexpr size_t mostReleases = 5;
constexpr size_t mostMedia = 8;
// shortcut: each one that is open has more than 100 MB, open them as they come into view if notes need more.
constexpr long mostVideos = 3;
constexpr DownloadOptions asking{.isSecure = true, .program = "Dewmorph"};
constexpr DownloadOptions watching{
    .mostBytes = 64 * 1024 * 1024, .seconds = 90, .isSecure = true, .program = "Dewmorph"
};

// Not those of the standard library, which a long line of others can bring down.
std::string replaced(const std::string &text, const char *pattern, const char *by) {
    g_autoptr(GRegex) expression = g_regex_new(pattern, G_REGEX_OPTIMIZE, G_REGEX_MATCH_DEFAULT, nullptr);
    g_autofree char *result = g_regex_replace(
        expression, text.c_str(), static_cast<gssize>(text.size()), 0, by, G_REGEX_MATCH_DEFAULT, nullptr
    );
    return result ? result : "";
}

// Whoever wrote the notes does not choose who else knows that they are read.
bool isOfGitHub(std::string_view address) {
    constexpr std::string_view scheme = "https://";
    if (!address.starts_with(scheme)) {
        return false;
    }
    address.remove_prefix(scheme.size());
    const std::string_view host = address.substr(0, address.find_first_of("/?#"));
    return host == "github.com" || host.ends_with(".githubusercontent.com");
}

// Takes them out of the line.
std::vector<std::string> takeMedia(std::string &line) {
    static const char *pattern =
        R"re((?iJ)!\[[^\]]*\]\(\s*(?<a>[^)\s]+)[^)]*\)|<(?:img|video|source)\b[^>]*?\bsrc\s*=\s*["'](?<a>[^"']+)["'][^>]*>|^\s*(?<a>https://github\.com/(?:user-attachments/assets|[^/\s]+/[^/\s]+/assets)/\S+)\s*$)re";
    g_autoptr(GRegex) expression = g_regex_new(pattern, G_REGEX_DEFAULT, G_REGEX_MATCH_DEFAULT, nullptr);
    std::vector<std::string> found;
    g_autoptr(GMatchInfo) match = nullptr;
    g_regex_match(expression, line.c_str(), G_REGEX_MATCH_DEFAULT, &match);
    for (; g_match_info_matches(match); g_match_info_next(match, nullptr)) {
        g_autofree char *address = g_match_info_fetch_named(match, "a");
        if (address && isOfGitHub(address)) {
            found.emplace_back(address);
        }
    }
    line = replaced(line, pattern, "");
    return found;
}

// Without the marks of Markdown and of HTML.
std::string plain(std::string line) {
    for (const auto &[pattern, by] : std::initializer_list<std::pair<const char *, const char *>>{
             // Who did it and where is for who works on it.
             {R"( by @\S+ in https?://\S+)", ""},
             {R"(\[([^\]]*)\]\([^)]*\))", R"(\1)"},
             {"</kbd>\\s*<kbd>", "+"},
             {R"(<[^>]*>)", ""},
             {R"(^\s*\[!\w+\]\s*$)", ""},
             {R"((\*\*|__|`|~~))", ""},
             {R"((?<!\w)[*_](\S(?:[^*_]*\S)?)[*_](?!\w))", R"(\1)"},
             {"&nbsp;", " "},
             {"&lt;", "<"},
             {"&gt;", ">"},
             {"&quot;", "\""},
             {"&#39;", "'"},
             {"&amp;", "&"},
             {R"(^\s+|\s+$)", ""}
         }) {
        line = replaced(line, pattern, by);
    }
    return line;
}

// What is for a language, as readNotes() says.
std::string spokenIn(const std::string &text, const std::string &language) {
    const auto begins = [&](size_t from) {
        for (size_t at = text.find("<!-- ", from); at != std::string::npos; at = text.find("<!-- ", at + 1)) {
            if (text.compare(at + 7, 4, " -->") == 0) {
                return at;
            }
        }
        return text.size();
    };
    const size_t own = text.find("<!-- " + language + " -->");
    if (own == std::string::npos) {
        return text.substr(0, begins(0));
    }
    const size_t start = own + 11;
    return text.substr(start, begins(start) - start);
}

// As "1:2.3-4": what it was before its maker packed it.
std::string_view withoutEpoch(std::string_view version) {
    return version.substr(version.find(':') + 1);
}

std::string_view withoutBuild(std::string_view version) {
    version = withoutEpoch(version);
    return version.substr(0, version.rfind('-'));
}

} // namespace

std::string repositoryOf(std::string_view website) {
    if (!website.starts_with(gitHub)) {
        return "";
    }
    website.remove_prefix(gitHub.size());
    const size_t name = website.find('/');
    if (name == std::string_view::npos || name == 0) {
        return "";
    }
    std::string_view whole = website.substr(0, website.find_first_of("/?#", name + 1));
    if (whole.ends_with(".git")) {
        whole.remove_suffix(4);
    }
    // It goes in an address.
    const bool isName = std::ranges::all_of(whole, [](char each) {
        return g_ascii_isalnum(each) || each == '/' || each == '-' || each == '_' || each == '.';
    });
    return isName && whole.size() > name + 1 ? std::string(whole) : "";
}

bool isBuiltAgain(const Update &update) {
    return withoutBuild(update.before) == withoutBuild(update.after);
}

std::vector<NoteBlock> readNotes(const std::string &markdown, const std::string &language) {
    if (!g_utf8_validate(markdown.data(), static_cast<gssize>(markdown.size()), nullptr)) {
        return {};
    }
    // What is between fences is for a terminal.
    const std::string text = replaced(
        replaced(spokenIn(markdown, language), R"((?s)<!--.*?-->|\r)", ""),
        R"((?ms)^\s*```.*?(^\s*```|\z))",
        ""
    );
    std::vector<NoteBlock> blocks;
    g_auto(GStrv) lines = g_strsplit(text.c_str(), "\n", -1);
    for (size_t index = 0; lines[index] && blocks.size() < mostBlocks; ++index) {
        std::string line = replaced(lines[index], R"(^\s*>+\s?)", "");
        for (std::string &address : takeMedia(line)) {
            blocks.push_back({Kind::Media, std::move(address)});
        }
        const std::string item = replaced(line, R"(^\s*([-*+]|\d+[.)])\s+(\[[ xX]\]\s+)?)", "");
        const std::string heading = replaced(line, R"(^\s*#{1,6}\s+)", "");
        // Neither tables, nor lines, nor the list of every change, which is on its page.
        if (line.find("Full Changelog") != std::string::npos ||
            g_regex_match_simple(
                R"(^\s*(\||([-*_=]\s*){3,}$))", line.c_str(), G_REGEX_DEFAULT, G_REGEX_MATCH_DEFAULT
            )) {
            continue;
        }
        const Kind kind = heading != line ? Kind::Heading : item != line ? Kind::Item : Kind::Text;
        std::string words = plain(kind == Kind::Heading ? heading : kind == Kind::Item ? item : line);
        if (!words.empty()) {
            blocks.push_back({kind, std::move(words)});
        }
    }
    // A title of nothing.
    while (!blocks.empty() && blocks.back().kind == Kind::Heading) {
        blocks.pop_back();
    }
    return blocks;
}

std::vector<ReleaseNotes>
readReleases(const std::string &answer, const Update &update, const std::string &language) {
    const Json all(wp_spa_json_new_from_string(answer.c_str()));
    if (!all || !wp_spa_json_is_array(all.get())) {
        return {};
    }
    // "v1.2" and "name-1.2" are both 1.2. What is only packed again has no notes, but for who tells its
    // builds.
    const auto isOf = [&](std::string_view tag, std::string_view version) {
        tag.remove_prefix(std::min(tag.find_first_of("0123456789"), tag.size()));
        return !tag.empty() &&
               (tag == withoutEpoch(version) || (!isBuiltAgain(update) && tag == withoutBuild(version)));
    };
    std::vector<ReleaseNotes> found;
    bool hasBefore = false;
    g_autoptr(WpSpaJsonParser) parser = wp_spa_json_parser_new_array(all.get());
    while (!hasBefore) {
        const Json each(wp_spa_json_parser_get_json(parser));
        if (!each) {
            break;
        }
        const std::string tag = text(member(each, "tag_name"));
        const bool isWanted = isOf(tag, update.after);
        hasBefore = !isWanted && isOf(tag, update.before);
        gboolean isEarly = false;
        if (const Json early = member(each, "prerelease")) {
            wp_spa_json_parse_boolean(early.get(), &isEarly);
        }
        if (isWanted || (!found.empty() && !hasBefore && !isEarly)) {
            found.push_back({tag, readNotes(text(member(each, "body")), language)});
        }
    }
    // Where the one that there is now is not told, the others may be from long before it.
    found.resize(std::min(found.size(), hasBefore ? mostReleases : 1));
    std::erase_if(found, [](const ReleaseNotes &each) { return each.blocks.empty(); });
    return found;
}

NotesService::NotesService(Handler changed)
    : handler_(std::make_shared<Handler>(std::move(changed))),
      folder_(
          std::filesystem::path(g_get_user_cache_dir()) / "dewmorph" / ("notes-" + std::to_string(getpid()))
      ) {
    loop_.start([] { return true; }, [] {});
}

NotesService::~NotesService() {
    stop_.request_stop();
    loop_.stop();
    std::error_code ignored;
    std::filesystem::remove_all(folder_, ignored);
}

void NotesService::ask(const Update &update) {
    stop_.request_stop();
    stop_ = {};
    UpdateNotes notes{.update = update, .isLoading = !repositoryOf(update.website).empty()};
    (*handler_)(notes);
    if (notes.isLoading) {
        loop_.perform([this, notes = std::move(notes), stop = stop_.get_token()] { read(notes, stop); });
    }
}

void NotesService::read(UpdateNotes notes, const std::stop_token &stop) const {
    const auto publish = [&] {
        performOnMainThread([handler = handler_, notes, stop] {
            if (!stop.stop_requested()) {
                (*handler)(notes);
            }
        });
    };
    const auto answer = download(
        "https://api.github.com/repos/" + repositoryOf(notes.update.website) + "/releases?per_page=30",
        stop,
        asking
    );
    notes.isLoading = false;
    notes.hasFailed = answer.empty();
    notes.releases = readReleases(std::string(answer.begin(), answer.end()), notes.update, userLanguage());
    publish();
    for (const ReleaseNotes &release : notes.releases) {
        for (const NoteBlock &block : release.blocks) {
            if (stop.stop_requested()) {
                return;
            }
            if (block.kind == Kind::Media && !notes.media.contains(block.text)) {
                NoteMedia media = notes.media.size() < mostMedia ? load(block.text, stop) : NoteMedia();
                const auto videos = std::ranges::count_if(notes.media, [](const auto &each) {
                    return !each.second.video.empty();
                });
                if (videos >= mostVideos) {
                    media.video.clear();
                }
                notes.media[block.text] = std::move(media);
                publish();
            }
        }
    }
}

// GitHub does not say what it is in the address.
NoteMedia NotesService::load(const std::string &address, const std::stop_token &stop) const {
    const auto bytes = download(address, stop, watching);
    if (bytes.empty()) {
        return {};
    }
    if (auto picture = morphglass::Image::fromData(bytes)) {
        return {.picture = std::move(picture)};
    }
    g_autofree char *name = g_compute_checksum_for_string(G_CHECKSUM_SHA256, address.c_str(), -1);
    std::error_code problem;
    std::filesystem::create_directories(folder_, problem);
    const auto file = folder_ / name;
    std::ofstream(file, std::ios::binary)
        .write(reinterpret_cast<const char *>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
    return {.video = file};
}

} // namespace dewmorph
