//
//  Created by niihuel on 2027/01/01.
//  Copyright (c) 2027 niihuel. All rights reserved.
//

#include "Dock/DockItems.h"
#include "Applications/ApplicationIcon.h"
#include "Files/FilesWindow.h"
#include "Images/ImageFile.h"
#include "Images/Pixels.h"
#include "Language/Language.h"
#include "Services/Json.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <format>

namespace dewmorph {
namespace {
using namespace morphglass;

// The first one of all, as the Finder.
std::string filesEntry() {
    return std::string(filesIdentifier) + ".desktop";
}

// Of a picture of a window and of the icon over its corner, in parts of the whole, as the kit has them for
// one that it takes into the Dock itself.
constexpr double windowSide = 60.0 / 64;
constexpr double windowCorner = 1.5 / 64;
constexpr double iconSide = 19.5 / 64;
constexpr double iconMiddle = 50.7 / 64;

bool isSpecial(const DockItem &item) {
    return item.isFixed || item.isSeparator || item.identifier.starts_with(dockProgram);
}

} // namespace

std::string dockItemOf(const DockContent &content, const OpenWindow &window) {
    const auto found = applicationOf(content.applications, window.application);
    return found ? content.applications[*found].id : dockProgram + window.application;
}

std::vector<DockItem> dockItems(
    const DockContent &content,
    const std::function<std::shared_ptr<const Image>(const std::string &identifier)> &icon
) {
    std::vector<std::string> running;
    for (const OpenWindow &window : content.windows) {
        // One that does not say whose it is has no icon nor name.
        if (auto item = dockItemOf(content, window);
            !window.application.empty() && std::ranges::find(running, item) == running.end()) {
            running.push_back(std::move(item));
        }
    }
    std::vector<DockItem> items;
    const auto add = [&](const std::string &identifier, std::string title, bool isFixed = false) {
        items.push_back(
            {.identifier = identifier,
             .title = std::move(title),
             .image = icon(identifier),
             .isRunning = std::ranges::find(running, identifier) != running.end(),
             .isFixed = isFixed}
        );
    };
    const auto addApplication = [&](const std::string &id, bool isFixed = false) {
        const auto found = std::ranges::find(content.applications, id, &Application::id);
        const bool isThere = std::ranges::find(items, id, &DockItem::identifier) != items.end();
        if (found != content.applications.end() && !isThere) {
            add(id, found->name, isFixed);
        }
    };
    addApplication(filesEntry(), true);
    add(dockLauncher, tr("Apps"), true);
    for (const std::string &id : content.kept) {
        addApplication(id);
    }
    const size_t before = items.size();
    for (const std::string &id : running) {
        if (id.starts_with(dockProgram)) {
            add(id, applicationName(id.substr(std::string_view(dockProgram).size())));
        } else {
            addApplication(id);
        }
    }
    if (items.size() > before) {
        items.insert(items.begin() + static_cast<ptrdiff_t>(before), DockItem::separator(dockOpenSeparator));
    }
    items.push_back(DockItem::separator(dockLastSeparator));
    for (const OpenWindow &window : content.windows) {
        if (window.isMinimized) {
            const auto picture = content.pictures.find(window.id);
            items.push_back(
                {.identifier = dockWindow + window.id,
                 .title = window.title.empty() ? applicationName(window.application) : window.title,
                 .image = picture == content.pictures.end() ? nullptr : picture->second,
                 .isFixed = true}
            );
        }
    }
    add(dockDownloads, tr("Downloads"), true);
    add(dockTrash, tr("Trash"), true);
    return items;
}

std::vector<std::string> keptIn(const std::vector<DockItem> &items) {
    std::vector<std::string> kept;
    for (const DockItem &item : items) {
        if (item.isSeparator) {
            break;
        }
        if (!isSpecial(item)) {
            kept.push_back(item.identifier);
        }
    }
    return kept;
}

std::string requestForDock(const std::string &screen, DockEdge edge, const std::vector<DockPlace> &places) {
    std::string icons;
    for (const DockPlace &place : places) {
        icons += icons.empty() ? "{" : ",{";
        if (!place.application.empty()) {
            icons += R"("app_id":)" + quoted(place.application) + ",";
        } else if (!place.window.empty()) {
            icons += R"("window_id":)" + place.window + ",";
        }
        // Without the comma that some languages have.
        icons += std::format(
            R"("x":{:.1f},"y":{:.1f},"width":{:.1f},"height":{:.1f}}})",
            place.frame.origin.x,
            place.frame.origin.y,
            place.frame.size.width,
            place.frame.size.height
        );
    }
    const char *side = edge == DockEdge::Bottom ? "Bottom" : edge == DockEdge::Left ? "Left" : "Right";
    return R"({"Dock":{"output":)" + quoted(screen) + R"(,"edge":")" + side + R"(","icons":[)" + icons +
           "]}}";
}

std::shared_ptr<const Image> dockPicture(
    const std::shared_ptr<const Image> &window, const std::shared_ptr<const Image> &icon, size_t side
) {
    std::vector<uint32_t> values(side * side);
    const auto whole = static_cast<double>(side);
    const auto fitted = [](const std::shared_ptr<const Image> &image, double most) {
        return shrunk(image, most / image->scale());
    };
    // Both have their colors multiplied by their alpha.
    const auto draw = [&](const Image &image, double left, double top, double corner = 0) {
        const auto size = image.pixelSize();
        const auto width = static_cast<size_t>(size.width);
        const auto height = static_cast<size_t>(size.height);
        std::vector<uint8_t> bytes;
        if (!image.source()->rasterize(width, height, size, bytes)) {
            return;
        }
        const auto column = static_cast<size_t>(std::max(0L, std::lround(left)));
        const auto row = static_cast<size_t>(std::max(0L, std::lround(top)));
        for (size_t y = 0; y < height && row + y < side; ++y) {
            for (size_t x = 0; x < width && column + x < side; ++x) {
                // How far it is into the square of its corner.
                const double right = corner - std::min(x, width - 1 - x) - 0.5;
                const double down = corner - std::min(y, height - 1 - y) - 0.5;
                const double out = right > 0 && down > 0 ? std::hypot(right, down) - corner : -1;
                const auto part = static_cast<uint32_t>(std::lround(255 * std::clamp(0.5 - out, 0.0, 1.0)));
                const uint8_t *pixel = &bytes[4 * (y * width + x)];
                std::array<uint32_t, 4> from{};
                std::ranges::transform(pixel, pixel + 4, from.begin(), [part](uint32_t value) {
                    return value * part / 255;
                });
                uint32_t &under = values[(row + y) * side + column + x];
                uint32_t mixed = 0;
                for (int channel = 0; channel < 4; ++channel) {
                    const uint32_t below = (under >> (8 * channel)) & 255;
                    const uint32_t value = from[channel] + below * (255 - from[3]) / 255;
                    mixed |= std::min(value, 255U) << (8 * channel);
                }
                under = mixed;
            }
        }
    };
    const auto small = fitted(window, windowSide * whole);
    const auto size = small->pixelSize();
    draw(*small, (whole - size.width) / 2, (whole - size.height) / 2, windowCorner * whole);
    if (icon) {
        const double start = (iconMiddle - iconSide / 2) * whole;
        draw(*fitted(icon, iconSide * whole), start, start);
    }
    return Image::fromSource(
        std::make_shared<Pixels>(side, side, std::move(values), false), static_cast<double>(side) / 64
    );
}

} // namespace dewmorph
