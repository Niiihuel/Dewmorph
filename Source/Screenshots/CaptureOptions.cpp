//
//  Created by niihuel on 2026/12/28.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Screenshots/CaptureOptions.h"
#include "Language/Language.h"
#include <algorithm>
#include <cmath>
#include <glib.h>

namespace dewmorph {
namespace {

// As they are kept.
constexpr const char *modeName = "CaptureMode";
constexpr const char *recordsName = "CaptureRecords";
constexpr const char *clipboardName = "CaptureToClipboard";
constexpr const char *delayName = "CaptureDelay";
// Those that are on until the user turns them off say so.
constexpr const char *noThumbnailName = "CaptureWithoutThumbnail";
constexpr const char *noMemoryName = "CaptureForgetsPart";
constexpr const char *pointerName = "CapturePointer";
constexpr const char *freezeName = "CaptureFreezes";
constexpr const char *tilesName = "CaptureTilesEditor";
constexpr const char *partNames[]{"CaptureX", "CaptureY", "CaptureWidth", "CaptureHeight"};
constexpr const char *folderName = "CaptureFolder";
constexpr const char *microphoneName = "CaptureMicrophone";

std::filesystem::path userFolder(GUserDirectory which) {
    const char *folder = g_get_user_special_dir(which);
    return folder ? folder : "";
}

} // namespace

std::vector<MenuSection> captureMenu(
    const CaptureOptions &options,
    const std::vector<AudioInput> &microphones,
    const std::function<void(CaptureOptions options)> &choose,
    std::function<void()> chooseFolder
) {
    const auto row = [&](std::string title, bool isChosen, const auto &change) {
        CaptureOptions changed = options;
        change(changed);
        return MenuRow{
            .id = title,
            .title = title,
            .icon = "checkmark",
            .hidesIcon = !isChosen,
            .action = [choose, changed] { choose(changed); }
        };
    };

    MenuSection places{.title = tr("Save to")};
    const bool isInFolder = options.records || !options.goesToClipboard;
    const auto addFolder = [&](std::string title, const std::filesystem::path &folder) {
        places.rows.push_back(row(std::move(title), isInFolder && options.folder == folder, [&](auto &to) {
            to.folder = folder;
            to.goesToClipboard = false;
        }));
    };
    const auto desktop = userFolder(G_USER_DIRECTORY_DESKTOP);
    const auto documents = userFolder(G_USER_DIRECTORY_DOCUMENTS);
    if (!desktop.empty()) {
        addFolder(tr("Desktop"), desktop);
    }
    if (!documents.empty()) {
        addFolder(tr("Documents"), documents);
    }
    addFolder(tr("Screenshots"), "");
    if (!options.folder.empty() && options.folder != desktop && options.folder != documents) {
        // One of these names in another place.
        std::string name = options.folder.filename().string();
        if (std::ranges::find(places.rows, name, &MenuRow::id) != places.rows.end()) {
            name = options.folder.string();
        }
        addFolder(name, options.folder);
    }
    if (!options.records) {
        places.rows.push_back(row(tr("Clipboard"), options.goesToClipboard, [](auto &to) {
            to.goesToClipboard = true;
        }));
    }
    MenuRow other = row(tr("Other Location"), false, [](auto &) {});
    other.action = std::move(chooseFolder);
    places.rows.push_back(std::move(other));

    MenuSection timer{.title = tr("Timer")};
    for (const int seconds : {0, 5, 10}) {
        timer.rows.push_back(
            row(seconds ? std::to_string(seconds) + tr(" Seconds") : tr("None"),
                options.delay == seconds,
                [&](auto &to) { to.delay = seconds; })
        );
    }

    MenuSection sound{.title = tr("Microphone")};
    const bool isHeard =
        std::ranges::find(microphones, options.microphone, &AudioInput::node) != microphones.end();
    sound.rows.push_back(row(tr("None"), !isHeard, [](auto &to) { to.microphone.clear(); }));
    // The timer has one too.
    sound.rows.back().id = tr("No Microphone");
    for (const AudioInput &each : microphones) {
        sound.rows.push_back(row(each.name, options.microphone == each.node, [&](auto &to) {
            to.microphone = each.node;
        }));
        sound.rows.back().id = each.node;
    }

    MenuSection more{.title = tr("Options")};
    more.rows.push_back(row(tr("Show Floating Thumbnail"), options.showsThumbnail, [](auto &to) {
        to.showsThumbnail = !to.showsThumbnail;
    }));
    more.rows.push_back(row(tr("Remember Last Selection"), options.remembersPart, [](auto &to) {
        to.remembersPart = !to.remembersPart;
    }));
    if (options.records) {
        return {std::move(places), std::move(timer), std::move(sound), std::move(more)};
    }
    more.rows.push_back(row(tr("Show Mouse Pointer"), options.showsPointer, [](auto &to) {
        to.showsPointer = !to.showsPointer;
    }));
    more.rows.push_back(row(tr("Freeze Screen"), options.freezes, [](auto &to) {
        to.freezes = !to.freezes;
    }));
    return {std::move(places), std::move(timer), std::move(more)};
}

CaptureOptions keptCaptureOptions(const std::filesystem::path &folder) {
    const auto number = [&](const char *name) { return kept(name, folder); };
    CaptureOptions options{
        .mode = static_cast<CaptureMode>(std::clamp<int64_t>(number(modeName), 0, 2)),
        .records = number(recordsName) != 0,
        .folder = keptText(folderName, folder),
        .goesToClipboard = number(clipboardName) != 0,
        .delay = static_cast<int>(std::clamp<int64_t>(number(delayName), 0, 10)),
        .showsThumbnail = number(noThumbnailName) == 0,
        .remembersPart = number(noMemoryName) == 0,
        .showsPointer = number(pointerName) != 0,
        .freezes = number(freezeName) != 0,
        .tilesEditor = number(tilesName) != 0,
        .microphone = keptText(microphoneName, folder)
    };
    const auto side = [&](size_t index) { return static_cast<double>(number(partNames[index])); };
    options.part = {side(0), side(1), std::max(side(2), 0.0), std::max(side(3), 0.0)};
    return options;
}

void keep(const CaptureOptions &options, const std::filesystem::path &folder) {
    const auto &[origin, size] = options.part;
    keep(
        {{modeName, static_cast<int64_t>(options.mode)},
         {recordsName, options.records},
         {clipboardName, options.goesToClipboard},
         {delayName, options.delay},
         {noThumbnailName, !options.showsThumbnail},
         {noMemoryName, !options.remembersPart},
         {pointerName, options.showsPointer},
         {freezeName, options.freezes},
         {tilesName, options.tilesEditor},
         {partNames[0], std::lround(origin.x)},
         {partNames[1], std::lround(origin.y)},
         {partNames[2], std::lround(size.width)},
         {partNames[3], std::lround(size.height)}},
        folder,
        {{folderName, options.folder.string()}, {microphoneName, options.microphone}}
    );
}

} // namespace dewmorph
