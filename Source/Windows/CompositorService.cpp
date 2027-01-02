//
//  Created by niihuel on 2026/12/28.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Windows/CompositorService.h"
#include "Applications/ApplicationIcon.h"
#include "Services/Json.h"
#include "Services/ServiceLoop.h"
#include <cstdio>
#include <cstdlib>
#include <gio/gio.h>
#include <gio/gunixsocketaddress.h>
#include <algorithm>
#include <cmath>
#include <fstream>
#include <iomanip>
#include <sstream>
#include <optional>
#include <set>
#include <string_view>
#include <utility>
#include <wp/wp.h>

namespace dewmorph {
namespace {

// The seconds that an answer may take.
constexpr unsigned patience = 2;
// What Hyprland tells comes in bursts, and what it means is asked for once.
constexpr unsigned burstInMilliseconds = 20;
// The panel gives the keyboard back with its next frame, and Hyprland goes to the window under the pointer
// then. shortcut: longer than a frame takes; wait for the compositor's answer if some are still slower.
constexpr unsigned keyboardInMilliseconds = 100;
// Its icons move at each frame.
constexpr unsigned dockInMilliseconds = 50;

std::string variable(const char *name) {
    const char *value = std::getenv(name);
    return value ? value : "";
}

bool isTrue(const Json &value) {
    gboolean result = FALSE;
    return value && wp_spa_json_parse_boolean(value.get(), &result) && result;
}

// Empty, which no window has, when it is not a number.
std::string number(const Json &value) {
    int result = 0;
    return value && wp_spa_json_parse_int(value.get(), &result) ? std::to_string(result) : "";
}

std::string askNiri(const std::string &what, const std::string &window) {
    return R"({"Action":{")" + what + R"(":{"id":)" + window + "}}}";
}

// The same, with what they have after the point.
std::optional<lightmorph::Point> point(const Json &value) {
    if (!value || !wp_spa_json_is_array(value.get())) {
        return {};
    }
    g_autoptr(WpSpaJsonParser) parser = wp_spa_json_parser_new_array(value.get());
    float x = 0;
    float y = 0;
    if (!wp_spa_json_parser_get_float(parser, &x) || !wp_spa_json_parser_get_float(parser, &y)) {
        return {};
    }
    return lightmorph::Point{x, y};
}

int numberOr(const Json &value, int otherwise) {
    int result = 0;
    return value && wp_spa_json_parse_int(value.get(), &result) ? result : otherwise;
}

// The two numbers of a list, or nothing.
std::optional<std::pair<int, int>> pair(const Json &value) {
    std::pair<int, int> result;
    if (!value || !wp_spa_json_is_array(value.get())) {
        return {};
    }
    g_autoptr(WpSpaJsonParser) parser = wp_spa_json_parser_new_array(value.get());
    if (!wp_spa_json_parser_get_int(parser, &result.first) ||
        !wp_spa_json_parser_get_int(parser, &result.second)) {
        return {};
    }
    return result;
}

// Those of a list, or the values of an object, whose names come between them.
template <typename Visit> void forEachObject(const Json &container, const Visit &visit) {
    g_autoptr(WpIterator) iterator = wp_spa_json_new_iterator(container.get());
    g_auto(GValue) value = G_VALUE_INIT;
    for (; wp_iterator_next(iterator, &value); g_value_unset(&value)) {
        auto *each = static_cast<WpSpaJson *>(g_value_get_boxed(&value));
        if (wp_spa_json_is_object(each)) {
            visit(Json(wp_spa_json_ref(each)));
        }
    }
}

} // namespace

Compositor currentCompositor() {
    if (!variable("HYPRLAND_INSTANCE_SIGNATURE").empty()) {
        return Compositor::Hyprland;
    }
    if (!variable("AQUA_SOCKET_PATH").empty()) {
        return Compositor::AquaTide;
    }
    return variable("NIRI_SOCKET").empty() ? Compositor::Other : Compositor::Niri;
}

std::vector<DesktopWindow>
windowsOnScreen(const std::string &windows, const std::string &screens, const std::string &rounding) {
    const Json list(wp_spa_json_new_wrap_string(windows.c_str()));
    const Json screenList(wp_spa_json_new_wrap_string(screens.c_str()));
    const Json option(wp_spa_json_new_wrap_string(rounding.c_str()));
    if (!wp_spa_json_is_array(list.get()) || !wp_spa_json_is_array(screenList.get())) {
        return {};
    }
    std::set<std::string> shown;
    // Over the others of their screen, when one is open.
    std::set<std::string> special;
    forEachObject(screenList, [&](const Json &screen) {
        shown.insert(number(member(member(screen, "activeWorkspace"), "id")));
        if (const auto id = number(member(member(screen, "specialWorkspace"), "id")); !id.empty()) {
            special.insert(id);
        }
    });
    const std::string radius = number(member(option, "int"));
    std::vector<std::pair<int, DesktopWindow>> found;
    forEachObject(list, [&](const Json &window) {
        const std::string workspace = number(member(member(window, "workspace"), "id"));
        const bool isSpecial = special.contains(workspace);
        const bool isPinned = isTrue(member(window, "pinned"));
        const auto origin = pair(member(window, "at"));
        const auto size = pair(member(window, "size"));
        if (!isTrue(member(window, "mapped")) || isTrue(member(window, "hidden")) || !origin || !size ||
            size->first <= 0 || size->second <= 0 || !(isSpecial || isPinned || shown.contains(workspace))) {
            return;
        }
        const std::string mode = number(member(window, "fullscreen"));
        const bool isWhole = mode == "2" || mode == "3";
        const int height = (isSpecial ? 4 : 0) + (isWhole                              ? 3
                                                  : isPinned                           ? 2
                                                  : isTrue(member(window, "floating")) ? 1
                                                                                       : 0);
        found.emplace_back(
            height,
            DesktopWindow{
                .identifier = text(member(window, "stableId")),
                .frame =
                    {static_cast<double>(origin->first),
                     static_cast<double>(origin->second),
                     static_cast<double>(size->first),
                     static_cast<double>(size->second)},
                .cornerRadius = isWhole || radius.empty() ? 0 : std::stod(radius)
            }
        );
    });
    // It has the last ones over the others.
    std::ranges::reverse(found);
    std::ranges::stable_sort(found, std::ranges::greater(), &std::pair<int, DesktopWindow>::first);
    std::vector<DesktopWindow> result;
    for (auto &[height, window] : found) {
        result.push_back(std::move(window));
    }
    return result;
}

NiriLook niriLook(const std::filesystem::path &configuration) {
    NiriLook look;
    // Each file goes in the place where it is named. Not without end, if they name each other.
    const auto read = [&](const auto &self, const std::filesystem::path &file, int depth) -> void {
        std::ifstream lines(file);
        for (std::string line; depth < 8 && std::getline(lines, line);) {
            std::istringstream words(line);
            std::string name;
            words >> name;
            if (name == "gaps") {
                words >> look.gap;
            } else if (name == "geometry-corner-radius") {
                words >> look.cornerRadius;
            } else if (std::string other; name == "include" && words >> std::quoted(other)) {
                self(self, file.parent_path() / other, depth + 1);
            }
        }
    };
    read(read, configuration, 0);
    return look;
}

namespace {

// For each column of pixels, how much of it is not as the one before it, between two rows.
std::vector<double> sidesIn(const morphglass::Image &picture, double top, double bottom) {
    const auto size = picture.pixelSize();
    const auto width = static_cast<size_t>(size.width);
    const auto height = static_cast<size_t>(size.height);
    const auto rowAt = [&](double y) {
        return static_cast<size_t>(std::clamp(y * picture.scale(), 0.0, size.height));
    };
    std::vector<double> sides(width);
    std::vector<uint8_t> bytes;
    const size_t first = rowAt(top);
    const size_t last = rowAt(bottom);
    if (last <= first || !picture.source()->rasterize(width, height, size, bytes)) {
        return sides;
    }
    constexpr int same = 8;
    for (size_t y = first; y < last; ++y) {
        const uint8_t *pixel = bytes.data() + (y * width + 1) * 4;
        for (size_t x = 1; x < width; ++x, pixel += 4) {
            const int change = std::abs(pixel[0] - pixel[-4]) + std::abs(pixel[1] - pixel[-3]) +
                               std::abs(pixel[2] - pixel[-2]);
            sides[x] += change > same;
        }
    }
    for (double &side : sides) {
        side /= static_cast<double>(last - first);
    }
    return sides;
}

} // namespace

std::vector<DesktopWindow> windowsInColumns(
    const std::string &windows,
    const std::string &workspaces,
    const std::string &screen,
    const NiriLook &look,
    const morphglass::Image *picture
) {
    const auto answer = [](const std::string &text, const char *name) {
        const Json whole(wp_spa_json_new_wrap_string(text.c_str()));
        return member(member(whole, "Ok"), name);
    };
    const Json allWindows = answer(windows, "Windows");
    const Json allWorkspaces = answer(workspaces, "Workspaces");
    const Json area = member(answer(screen, "FocusedOutput"), "logical");
    const double width = numberOr(member(area, "width"), 0);
    const double height = numberOr(member(area, "height"), 0);
    if (!allWindows || !allWorkspaces || !wp_spa_json_is_array(allWindows.get()) ||
        !wp_spa_json_is_array(allWorkspaces.get()) || width <= 0 || height <= 0) {
        return {};
    }
    std::string workspace;
    std::string active;
    forEachObject(allWorkspaces, [&](const Json &each) {
        if (isTrue(member(each, "is_focused"))) {
            workspace = number(member(each, "id"));
            active = number(member(each, "active_window_id"));
        }
    });

    struct Tile {
        lightmorph::Point origin;
        lightmorph::Point size;
        lightmorph::Point inset;
        lightmorph::Point window;
        // From 1, and 0 for one that floats.
        int column;
        int row;
        std::pair<int, int> seen;
        bool isActive;
    };

    std::vector<Tile> tiles;
    forEachObject(allWindows, [&](const Json &each) {
        const Json layout = member(each, "layout");
        const auto size = point(member(layout, "tile_size"));
        const auto window = point(member(layout, "window_size"));
        const auto place = pair(member(layout, "pos_in_scrolling_layout"));
        const auto origin = point(member(layout, "tile_pos_in_workspace_view"));
        if (number(member(each, "workspace_id")) != workspace || !size || !window || !(place || origin)) {
            return;
        }
        const Json seen = member(each, "focus_timestamp");
        tiles.push_back(
            {.origin = origin.value_or(lightmorph::Point{}),
             .size = *size,
             .inset = point(member(layout, "window_offset_in_tile")).value_or(lightmorph::Point{}),
             .window = *window,
             .column = place ? place->first : 0,
             .row = place ? place->second : 0,
             .seen = {numberOr(member(seen, "secs"), 0), numberOr(member(seen, "nanos"), 0)},
             .isActive = number(member(each, "id")) == active}
        );
    });

    // The columns from the left of the first one, and each of them from its last window up.
    std::map<int, std::vector<Tile *>> columns;
    for (Tile &tile : tiles) {
        if (tile.column > 0) {
            columns[tile.column].push_back(&tile);
        }
    }
    double along = 0;
    // Where the view can begin: the window in use is whole in it.
    double least = -width;
    double most = 0;
    bool hasActive = false;
    double top = height;
    std::vector<double> ends;
    for (auto &[index, column] : columns) {
        std::ranges::sort(column, std::greater{}, &Tile::row);
        double wide = 0;
        double tall = look.gap;
        for (const Tile *tile : column) {
            wide = std::max(wide, tile->size.x);
            tall += tile->size.y + look.gap;
        }
        // One over the other, with only one in view.
        const bool isTabbed = tall > height && column.size() > 1;
        // What fills the screen has nothing around it.
        const double around = wide >= width ? 0 : look.gap;
        double below = height - around;
        for (Tile *tile : column) {
            tile->origin = {along, below - tile->size.y};
            top = std::min(top, tile->origin.y);
            below = isTabbed ? below : tile->origin.y - look.gap;
        }
        if (std::ranges::any_of(column, &Tile::isActive) && wide <= width) {
            const double beside = std::min((width - wide) / 2, around);
            least = along + wide + beside - width;
            most = along - beside;
            hasActive = true;
        }
        ends.push_back(along);
        ends.push_back(along + wide);
        along += wide + look.gap;
    }
    if (!hasActive) {
        most = std::max(along, 0.0);
    }

    double view = hasActive ? most : -look.gap;
    if (picture && !ends.empty() && most > least) {
        const double scale = picture->scale();
        // Not in the corners.
        const auto sides = sidesIn(*picture, top + look.cornerRadius, height - look.gap - look.cornerRadius);
        // With a little for one that is a pixel away, since sizes are rounded.
        const auto sideAt = [&](double x) {
            const auto at = std::lround(x * scale);
            const auto near = [&](long place) {
                return place > 0 && place < static_cast<long>(sides.size())
                           ? sides[static_cast<size_t>(place)]
                           : 0;
            };
            return near(at) + std::max(near(at - 1), near(at + 1)) / 2;
        };
        double best = -1;
        for (double start = most; start >= least; start -= 1 / scale) {
            double found = 0;
            for (const double end : ends) {
                found += sideAt(end - start);
            }
            if (found > best) {
                best = found;
                view = start;
            }
        }
    }

    // Those that float are over the rest, and of what is in the same place the last one that was used.
    std::ranges::sort(tiles, std::greater{}, [](const Tile &tile) {
        return std::pair(tile.column == 0, tile.seen);
    });
    const double left = numberOr(member(area, "x"), 0);
    const double above = numberOr(member(area, "y"), 0);
    std::vector<DesktopWindow> found;
    for (const Tile &tile : tiles) {
        const double x = tile.origin.x + tile.inset.x - (tile.column > 0 ? view : 0);
        const double y = std::max(tile.origin.y, 0.0) + tile.inset.y;
        // What is in view of it.
        const double from = std::max(x, 0.0);
        const double to = std::min(x + tile.window.x, width);
        if (to - from >= 1) {
            found.push_back(
                {.frame = {left + from, above + y, to - from, std::min(tile.window.y, height - y)},
                 .cornerRadius = look.cornerRadius}
            );
        }
    }
    return found;
}

std::string requestForScreens(Compositor compositor, bool on) {
    switch (compositor) {
        case Compositor::Hyprland:
            return on ? R"(dispatch hl.dsp.dpms({ action = "on" }))"
                      : R"(dispatch hl.dsp.dpms({ action = "off" }))";
        case Compositor::Niri:
            return on ? R"({"Action":{"PowerOnMonitors":{}}})" : R"({"Action":{"PowerOffMonitors":{}}})";
        case Compositor::AquaTide:
            return on ? R"({"action":"power-on-monitors"})" : R"({"action":"power-off-monitors"})";
        case Compositor::Other:
            break;
    }
    return "";
}

std::string requestToLogOut(Compositor compositor) {
    return compositor == Compositor::Niri ? R"({"Action":{"Quit":{"skip_confirmation":true}}})" : "";
}

void WindowList::read(const char *event) {
    const Json line(wp_spa_json_new_wrap_string(event));
    if (compositor_ == Compositor::Niri) {
        const auto add = [this](const Json &window) {
            const std::string id = number(member(window, "id"));
            if (id.empty()) {
                return;
            }
            windows_[id] = {
                .application = text(member(window, "app_id")),
                .workspace = number(member(window, "workspace_id")),
                .process = static_cast<uint32_t>(numberOr(member(window, "pid"), 0)),
                .title = text(member(window, "title")),
                .isMinimized = isTrue(member(window, "is_minimized")),
                .isUrgent = isTrue(member(window, "is_urgent"))
            };
            tellsMinimized_ = tellsMinimized_ || member(window, "is_minimized");
        };
        // Its name is that of the only member.
        if (const Json all = member(member(line, "WindowsChanged"), "windows");
            all && wp_spa_json_is_array(all.get())) {
            windows_.clear();
            forEachObject(all, add);
        } else if (const Json opened = member(line, "WindowOpenedOrChanged")) {
            add(member(opened, "window"));
        } else if (const Json closed = member(line, "WindowClosed")) {
            windows_.erase(number(member(closed, "id")));
        } else if (
            const Json places = member(member(line, "WorkspacesChanged"), "workspaces");
            places && wp_spa_json_is_array(places.get())
        ) {
            places_.clear();
            shown_.clear();
            forEachObject(places, [this](const Json &each) {
                const std::string id = number(member(each, "id"));
                places_[id] = {
                    .index = numberOr(member(each, "idx"), 0),
                    .screen = text(member(each, "output")),
                    .window = number(member(each, "active_window_id"))
                };
                if (isTrue(member(each, "is_active"))) {
                    shown_[places_[id].screen] = id;
                }
                if (isTrue(member(each, "is_focused"))) {
                    place_ = id;
                }
            });
        } else if (const Json activated = member(line, "WorkspaceActivated")) {
            const std::string id = number(member(activated, "id"));
            if (const auto place = places_.find(id); place != places_.end()) {
                shown_[place->second.screen] = id;
            }
            if (isTrue(member(activated, "focused"))) {
                place_ = id;
            }
        } else if (const Json changed = member(line, "WorkspaceActiveWindowChanged")) {
            if (const auto place = places_.find(number(member(changed, "workspace_id")));
                place != places_.end()) {
                place->second.window = number(member(changed, "active_window_id"));
            }
        }
        // Not the one that `WindowFocusChanged` tells: there is none while a menu of the header has the
        // keyboard, and the menu would close with its application.
        const auto place = places_.find(place_);
        focused_ = place == places_.end() ? "" : place->second.window;
        return;
    }
    const std::string kind = text(member(line, "event"));
    const Json data = member(line, "data");
    const auto add = [this](const Json &window) {
        if (const std::string id = number(member(window, "id")); !id.empty()) {
            windows_[id] = {
                .application = text(member(window, "app-id")),
                .isZoomed = isTrue(member(window, "maximized")),
                .isFullScreen = isTrue(member(window, "fullscreened")),
                .title = text(member(window, "title"))
            };
        }
    };
    if (kind == "windows" && data && wp_spa_json_is_object(data.get())) {
        windows_.clear();
        forEachObject(data, add);
    } else if (kind == "window-changed") {
        add(data);
    } else if (kind == "window-closed") {
        windows_.erase(number(member(data, "id")));
    } else if (kind == "focused-window-changed") {
        focused_ = number(member(data, "id"));
    }
}

void WindowList::read(const char *windows, const char *focused) {
    const Json list(wp_spa_json_new_wrap_string(windows));
    const Json window(wp_spa_json_new_wrap_string(focused));
    if (!wp_spa_json_is_array(list.get())) {
        return;
    }
    windows_.clear();
    forEachObject(list, [this](const Json &each) {
        // 1 is maximized, 2 the full screen, and 3 both.
        const std::string mode = number(member(each, "fullscreen"));
        windows_[text(member(each, "address"))] = {
            .application = text(member(each, "class")),
            .workspace = number(member(member(each, "workspace"), "id")),
            .process = static_cast<uint32_t>(std::max(numberOr(member(each, "pid"), 0), 0)),
            .isZoomed = mode == "1",
            .isFullScreen = mode == "2" || mode == "3",
            .title = text(member(each, "title"))
        };
    });
    // It answers with nothing in the object when there is none.
    focused_ = text(member(window, "address"));
}

void WindowList::readWorkspaces(const char *all, const char *active, const char *screens) {
    const Json list(wp_spa_json_new_wrap_string(all));
    const Json current(wp_spa_json_new_wrap_string(active));
    if (!wp_spa_json_is_array(list.get())) {
        return;
    }
    places_.clear();
    forEachObject(list, [this](const Json &each) {
        // shortcut: without the ones that have a name in place of a number, which are under 0 as the special
        // ones are; tell them apart by their name if someone uses them.
        if (const int id = numberOr(member(each, "id"), 0); id > 0) {
            places_[std::to_string(id)] = {.index = id, .screen = text(member(each, "monitor"))};
        }
    });
    place_ = number(member(current, "id"));
    shown_.clear();
    const Json monitors(wp_spa_json_new_wrap_string(screens));
    if (wp_spa_json_is_array(monitors.get())) {
        forEachObject(monitors, [this](const Json &each) {
            shown_[text(member(each, "name"))] = number(member(member(each, "activeWorkspace"), "id"));
        });
    }
}

std::string WindowList::screen() const {
    const auto current = places_.find(place_);
    return current == places_.end() ? "" : current->second.screen;
}

std::vector<Workspace> WindowList::workspaces(const std::string &screen) const {
    const std::string used = this->screen();
    const std::string &wanted = screen.empty() ? used : screen;
    if (wanted.empty()) {
        return {};
    }
    const auto shown = shown_.find(wanted);
    const std::string active = wanted == used ? place_ : shown == shown_.end() ? "" : shown->second;
    std::vector<Workspace> result;
    for (const auto &[id, place] : places_) {
        if (place.screen == wanted) {
            result.push_back(
                {.id = id,
                 .index = place.index,
                 .isActive = id == active,
                 .hasWindows = std::ranges::any_of(windows_, [&](const auto &each) {
                     return each.second.workspace == id;
                 })}
            );
        }
    }
    std::ranges::sort(result, {}, &Workspace::index);
    return result;
}

std::string WindowList::requestToGo(const std::string &workspace) const {
    if (!places_.contains(workspace)) {
        return "";
    }
    return compositor_ == Compositor::Hyprland
               ? "dispatch hl.dsp.focus({ workspace = " + workspace + " })"
               : R"({"Action":{"FocusWorkspace":{"reference":{"Id":)" + workspace + "}}}}";
}

const WindowList::Window *WindowList::focused() const {
    const auto found = windows_.find(focused_);
    return found != windows_.end() ? &found->second : nullptr;
}

std::vector<std::string> WindowList::requests(WindowAction action) const {
    const Window *focused = this->focused();
    if (!focused) {
        return {};
    }
    const bool isHyprland = compositor_ == Compositor::Hyprland;
    const bool isNiri = compositor_ == Compositor::Niri;
    const auto dispatch =
        [](const std::string &what, const std::string &window, const std::string &more = "") {
            return "dispatch hl.dsp.window." + what + "({ window = \"address:" + window + "\"" + more + " })";
        };
    const auto change = [this](const std::string &what) {
        return R"({"action-on":{"window":)" + focused_ + R"(,"action":")" + what + "\"}}";
    };
    const auto cover = [&](const std::string &mode) {
        return dispatch("fullscreen", focused_, R"(, mode = ")" + mode + R"(", action = "toggle")");
    };
    switch (action) {
        case WindowAction::Quit: {
            std::vector<std::string> all;
            for (const auto &[id, window] : windows_) {
                // Windows that do not say whose they are are not of the same application.
                if (id == focused_ ||
                    (!focused->application.empty() && window.application == focused->application)) {
                    all.push_back(requestToClose(id));
                }
            }
            return all;
        }
        case WindowAction::Close:
            return {requestToClose(focused_)};
        case WindowAction::Minimize:
            return canMinimize() ? std::vector<std::string>{requestToMinimize(focused_)}
                                 : std::vector<std::string>{};
        case WindowAction::Zoom:
            return {
                isHyprland ? cover("maximized")
                : isNiri   ? askNiri("MaximizeWindowToEdges", focused_)
                           : change("maximize-window-to-edges")
            };
        case WindowAction::FullScreen:
            return {
                isHyprland ? cover("fullscreen")
                : isNiri   ? askNiri("FullscreenWindow", focused_)
                           : change("fullscreen-window")
            };
    }
    return {};
}

std::vector<OpenWindow> WindowList::windows() const {
    std::vector<OpenWindow> all;
    for (const auto &[id, window] : windows_) {
        all.push_back(
            {.id = id,
             .application = window.application,
             .title = window.title,
             .isFocused = id == focused_,
             .isMinimized = window.isMinimized,
             .isUrgent = window.isUrgent}
        );
    }
    // Their numbers grow, and those of Hyprland are addresses of one length.
    std::ranges::stable_sort(all, {}, [](const OpenWindow &each) { return each.id.size(); });
    return all;
}

std::string WindowList::requestToFocus(const std::string &window) const {
    return compositor_ == Compositor::Hyprland
               ? "dispatch hl.dsp.focus({ window = \"address:" + window + "\" })"
           : compositor_ == Compositor::Niri ? askNiri("FocusWindow", window)
                                             : R"({"action":{"focus-window":{"window-id":)" + window + "}}}";
}

std::string WindowList::requestToMinimize(const std::string &window) const {
    return !canMinimize() ? ""
           : compositor_ == Compositor::Niri
               ? askNiri("MinimizeWindow", window)
               : R"({"action":{"minimize-window":{"window-id":)" + window + "}}}";
}

std::string WindowList::requestToClose(const std::string &window) const {
    return compositor_ == Compositor::Hyprland
               ? "dispatch hl.dsp.window.close({ window = \"address:" + window + "\" })"
           : compositor_ == Compositor::Niri ? askNiri("CloseWindow", window)
                                             : R"({"action":{"close-window":{"window-id":)" + window + "}}}";
}

std::map<uint32_t, std::string> WindowList::applications() const {
    std::map<uint32_t, std::string> all;
    for (const auto &[id, window] : windows_) {
        if (window.process) {
            all.try_emplace(window.process, window.application);
        }
    }
    return all;
}

std::vector<std::string> WindowList::requestsToQuit(const std::string &application) const {
    std::vector<std::string> all;
    for (const auto &[id, window] : windows_) {
        if (!application.empty() && window.application == application) {
            all.push_back(requestToClose(id));
        }
    }
    return all;
}

std::vector<std::string>
WindowList::requestsToFocus(const std::string &application, const std::vector<uint32_t> &processes) const {
    const std::string *best = nullptr;
    std::pair<bool, size_t> bestPlace;
    for (const auto &[id, window] : windows_) {
        const bool isOther =
            application.empty() || g_ascii_strcasecmp(window.application.c_str(), application.c_str()) != 0;
        const auto process = std::ranges::find(processes, window.process);
        if (isOther && process == processes.end()) {
            continue;
        }
        // The name first, and then how near the process is.
        const std::pair place(isOther, static_cast<size_t>(process - processes.begin()));
        if (!best || place < bestPlace) {
            best = &id;
            bestPlace = place;
        }
    }
    if (!best) {
        return {};
    }
    return {requestToFocus(*best)};
}

class CompositorService::Connection {
    public:
    // Hyprland has a socket for what happens and another one for what it is asked.
    Connection(
        Compositor compositor,
        std::string events,
        std::string requests,
        Handler changed,
        WordHandler told,
        std::string screen
    )
        : compositor_(compositor), events_(std::move(events)), requests_(std::move(requests)),
          handler_(std::make_shared<Handler>(std::move(changed))),
          wordHandler_(std::make_shared<WordHandler>(std::move(told))), screen_(std::move(screen)),
          windows_(compositor) {
        loop_.start([this] { return open(); }, [this] { close(); });
    }

    ~Connection() {
        loop_.stop();
    }

    void perform(WindowAction action) {
        loop_.perform([this, action] {
            for (const std::string &request : windows_.requests(action)) {
                command(request);
            }
        });
    }

    void followWindows(std::function<void(const std::vector<OpenWindow> &)> changed) {
        loop_.perform([this, changed = std::move(changed)] {
            windowsHandler_ = std::make_shared<std::function<void(const std::vector<OpenWindow> &)>>(changed);
            publishedWindows_.reset();
            publish();
        });
    }

    // What `request` gives for it. One that is gone has nothing to do.
    void ask(std::string window, std::string (WindowList::*request)(const std::string &) const) {
        loop_.perform([this, window = std::move(window), request] {
            if (const std::string line = (windows_.*request)(window); !line.empty()) {
                command(line);
            }
        });
    }

    void placeDock(std::string request) {
        loop_.perform([this, request = std::move(request)]() mutable {
            if (std::exchange(dock_, std::move(request)).empty()) {
                loop_.perform(
                    [this] {
                        const std::string line = std::exchange(dock_, {});
                        // One without Dewmorph's changes refuses it, and is not told again.
                        if (knowsDock_) {
                            const auto answer = ask(line);
                            knowsDock_ = answer && !answer->starts_with(R"({"Err")");
                        }
                    },
                    dockInMilliseconds
                );
            }
        });
    }

    void focus(std::string application, std::vector<uint32_t> processes) {
        loop_.perform(
            [this, application = std::move(application), processes = std::move(processes)] {
                for (const std::string &request : windows_.requestsToFocus(application, processes)) {
                    command(request);
                }
            },
            keyboardInMilliseconds
        );
    }

    void quit(std::string application) {
        loop_.perform([this, application = std::move(application)] {
            for (const std::string &request : windows_.requestsToQuit(application)) {
                command(request);
            }
        });
    }

    void findApplications(std::function<void(std::map<uint32_t, std::string>)> found) {
        loop_.perform([this, found = std::move(found)] {
            performOnMainThread([found, all = windows_.applications()] { found(all); });
        });
    }

    void findScreen(std::function<void(const std::string &)> found) {
        loop_.perform([this, found = std::move(found)] {
            performOnMainThread([found, screen = windows_.screen()] { found(screen); });
        });
    }

    void goToWorkspace(std::string id) {
        loop_.perform([this, id = std::move(id)] {
            if (const std::string request = windows_.requestToGo(id); !request.empty()) {
                command(request);
            }
        });
    }

    void findWindows(
        std::shared_ptr<const morphglass::Image> picture,
        std::function<void(std::vector<DesktopWindow>)> found
    ) {
        loop_.perform([this, picture = std::move(picture), found = std::move(found)] {
            if (compositor_ == Compositor::Niri) {
                const auto windows = ask(R"("Windows")");
                const auto workspaces = ask(R"("Workspaces")");
                const auto screen = ask(R"("FocusedOutput")");
                const char *own = std::getenv("NIRI_CONFIG");
                const auto look = niriLook(
                    own ? std::filesystem::path(own)
                        : std::filesystem::path(g_get_user_config_dir()) / "niri" / "config.kdl"
                );
                performOnMainThread([found,
                                     all = windowsInColumns(
                                         windows.value_or(""),
                                         workspaces.value_or(""),
                                         screen.value_or(""),
                                         look,
                                         picture.get()
                                     )] { found(all); });
                return;
            }
            const auto windows = ask("j/clients");
            const auto screens = ask("j/monitors");
            const auto rounding = ask("j/getoption decoration:rounding");
            performOnMainThread(
                [found,
                 all = windowsOnScreen(windows.value_or(""), screens.value_or(""), rounding.value_or(""))] {
                    found(all);
                }
            );
        });
    }

    void commandLater(std::string request) {
        loop_.perform([this, request = std::move(request)] { command(request); });
    }

    private:
    static GSocketConnection *connect(const std::string &path, unsigned timeout) {
        g_autoptr(GSocketClient) client = g_socket_client_new();
        g_socket_client_set_timeout(client, timeout);
        g_autoptr(GSocketAddress) address = g_unix_socket_address_new(path.c_str());
        return g_socket_client_connect(client, G_SOCKET_CONNECTABLE(address), nullptr, nullptr);
    }

    static bool write(GSocketConnection *socket, const std::string &text) {
        GOutputStream *output = g_io_stream_get_output_stream(G_IO_STREAM(socket));
        return g_output_stream_write_all(output, text.data(), text.size(), nullptr, nullptr, nullptr);
    }

    // On a connection of its own, which Hyprland waits for: it is written to at once and closed after its
    // answer.
    std::optional<std::string> ask(const std::string &request) const {
        g_autoptr(GSocketConnection) socket = connect(requests_, patience);
        // The others speak in lines, and Hyprland closes at the end.
        const bool hasLines = compositor_ != Compositor::Hyprland;
        if (!socket || !write(socket, hasLines ? request + "\n" : request)) {
            std::fprintf(stderr, "Dewmorph: the compositor does not listen\n");
            return std::nullopt;
        }
        g_autoptr(GDataInputStream) input =
            g_data_input_stream_new(g_io_stream_get_input_stream(G_IO_STREAM(socket)));
        g_autofree char *answer =
            g_data_input_stream_read_upto(input, hasLines ? "\n" : "\0", 1, nullptr, nullptr, nullptr);
        return answer ? std::optional<std::string>(answer) : std::nullopt;
    }

    void command(const std::string &request) const {
        const auto answer = ask(request);
        if (answer && (compositor_ == Compositor::Hyprland ? *answer != "ok"
                       : compositor_ == Compositor::Niri   ? answer->starts_with(R"({"Err")")
                                                           : answer->starts_with(R"({"error")"))) {
            std::fprintf(stderr, "Dewmorph: the compositor says %s\n", answer->c_str());
        }
    }

    bool open() {
        cancellable_ = g_cancellable_new();
        socket_ = connect(events_, 0);
        const char *subscription = compositor_ == Compositor::AquaTide ? "\"subscribe\"\n"
                                   : compositor_ == Compositor::Niri   ? "\"EventStream\"\n"
                                                                       : "";
        if (!socket_ || !write(socket_, subscription)) {
            return false;
        }
        input_ = g_data_input_stream_new(g_io_stream_get_input_stream(G_IO_STREAM(socket_)));
        next();
        if (compositor_ == Compositor::Hyprland) {
            askForWindows();
        }
        return true;
    }

    void close() {
        g_cancellable_cancel(cancellable_);
        g_clear_object(&cancellable_);
        g_clear_object(&input_);
        g_clear_object(&socket_);
        windows_ = WindowList(compositor_);
        publish();
    }

    void next() {
        g_data_input_stream_read_line_async(input_, G_PRIORITY_DEFAULT, cancellable_, received, this);
    }

    static void received(GObject *input, GAsyncResult *result, gpointer data) {
        g_autoptr(GError) error = nullptr;
        g_autofree char *line =
            g_data_input_stream_read_line_finish(G_DATA_INPUT_STREAM(input), result, nullptr, &error);
        // What was cancelled is of a connection that is gone.
        if (g_error_matches(error, G_IO_ERROR, G_IO_ERROR_CANCELLED)) {
            return;
        }
        auto &self = *static_cast<Connection *>(data);
        if (!line) {
            self.loop_.interrupt();
            return;
        }
        if (self.compositor_ != Compositor::Hyprland) {
            self.windows_.read(line);
            self.publish();
        } else {
            // Others tell of titles.
            const std::string_view event(line);
            constexpr std::string_view word = "custom>>dewmorph:";
            if (event.starts_with(word)) {
                performOnMainThread([handler = std::weak_ptr(self.wordHandler_),
                                     said = std::string(event.substr(word.size())),
                                     screen = self.windows_.screen()] {
                    if (const auto told = handler.lock()) {
                        (*told)(said, screen);
                    }
                });
            }
            for (const char *each :
                 {"activewindowv2>>",
                  "openwindow>>",
                  "closewindow>>",
                  "movewindowv2>>",
                  "fullscreen>>",
                  "workspacev2>>",
                  "createworkspacev2>>",
                  "destroyworkspacev2>>",
                  "focusedmonv2>>"}) {
                if (event.starts_with(each)) {
                    self.askForWindows();
                }
            }
        }
        self.next();
    }

    void askForWindows() {
        if (std::exchange(isAsking_, true)) {
            return;
        }
        loop_.perform(
            [this] {
                isAsking_ = false;
                const auto windows = ask("j/clients");
                const auto focused = ask("j/activewindow");
                const auto workspaces = ask("j/workspaces");
                const auto active = ask("j/activeworkspace");
                const auto screens = ask("j/monitors");
                if (socket_ && windows && focused && workspaces && active && screens) {
                    windows_.read(windows->c_str(), focused->c_str());
                    windows_.readWorkspaces(workspaces->c_str(), active->c_str(), screens->c_str());
                    publish();
                }
            },
            burstInMilliseconds
        );
    }

    void publish() {
        ApplicationState state;
        if (const WindowList::Window *window = windows_.focused()) {
            // Its entry is a file, and windows tell of themselves many times a second.
            // shortcut: the icon stays when the theme changes; ask again then if it is ever noticed.
            const auto [known, isNew] = known_.try_emplace(window->application);
            if (isNew) {
                known->second = {
                    applicationName(window->application), applicationIcon({window->application})
                };
            }
            state = {
                .name = known->second.first,
                .icon = known->second.second,
                .process = window->process,
                .isZoomed = window->isZoomed,
                .isFullScreen = window->isFullScreen,
                .canMinimize = windows_.canMinimize()
            };
        }
        if (windowsHandler_ && !loop_.isStopping()) {
            if (auto all = windows_.windows(); all != publishedWindows_) {
                publishedWindows_ = all;
                performOnMainThread([handler = std::weak_ptr(windowsHandler_), all = std::move(all)] {
                    if (const auto changed = handler.lock()) {
                        (*changed)(all);
                    }
                });
            }
        }
        auto workspaces = windows_.workspaces(screen_);
        if ((state == published_ && workspaces == publishedWorkspaces_) || loop_.isStopping()) {
            return;
        }
        published_ = state;
        publishedWorkspaces_ = workspaces;
        performOnMainThread([handler = std::weak_ptr(handler_),
                             state = std::move(state),
                             workspaces = std::move(workspaces)] {
            if (const auto changed = handler.lock()) {
                (*changed)(state, workspaces);
            }
        });
    }

    const Compositor compositor_;
    const std::string events_;
    const std::string requests_;
    // Of the main thread, which gets nothing more once this is gone.
    const std::shared_ptr<Handler> handler_;
    const std::shared_ptr<WordHandler> wordHandler_;
    const std::string screen_;
    ServiceLoop loop_;

    // Of the thread.
    GCancellable *cancellable_ = nullptr;
    GSocketConnection *socket_ = nullptr;
    GDataInputStream *input_ = nullptr;
    WindowList windows_;
    bool isAsking_ = false;
    std::map<std::string, std::pair<std::string, std::shared_ptr<const morphglass::Image>>> known_;
    ApplicationState published_;
    std::vector<Workspace> publishedWorkspaces_;
    std::shared_ptr<std::function<void(const std::vector<OpenWindow> &)>> windowsHandler_;
    std::optional<std::vector<OpenWindow>> publishedWindows_;
    // What was not told yet.
    std::string dock_;
    bool knowsDock_ = true;
};

CompositorService::CompositorService(Handler changed, WordHandler told, std::string screen) {
    const Compositor compositor = currentCompositor();
    if (compositor == Compositor::Hyprland) {
        const std::string folder =
            variable("XDG_RUNTIME_DIR") + "/hypr/" + variable("HYPRLAND_INSTANCE_SIGNATURE");
        connection_ = std::make_unique<Connection>(
            compositor,
            folder + "/.socket2.sock",
            folder + "/.socket.sock",
            std::move(changed),
            std::move(told),
            std::move(screen)
        );
    } else if (compositor != Compositor::Other) {
        const std::string path =
            variable(compositor == Compositor::Niri ? "NIRI_SOCKET" : "AQUA_SOCKET_PATH");
        connection_ = std::make_unique<Connection>(
            compositor, path, path, std::move(changed), std::move(told), std::move(screen)
        );
    }
}

CompositorService::~CompositorService() = default;

void CompositorService::perform(WindowAction action) {
    if (connection_) {
        connection_->perform(action);
    }
}

void CompositorService::followWindows(std::function<void(const std::vector<OpenWindow> &)> changed) {
    if (connection_) {
        connection_->followWindows(std::move(changed));
    }
}

void CompositorService::focusWindow(std::string window) {
    if (connection_) {
        connection_->ask(std::move(window), &WindowList::requestToFocus);
    }
}

void CompositorService::closeWindow(std::string window) {
    if (connection_) {
        connection_->ask(std::move(window), &WindowList::requestToClose);
    }
}

void CompositorService::minimizeWindow(std::string window) {
    if (connection_) {
        connection_->ask(std::move(window), &WindowList::requestToMinimize);
    }
}

void CompositorService::placeDock(std::string request) {
    if (connection_ && currentCompositor() == Compositor::Niri) {
        connection_->placeDock(std::move(request));
    }
}

void CompositorService::focus(std::string application, std::vector<uint32_t> processes) {
    if (connection_) {
        connection_->focus(std::move(application), std::move(processes));
    }
}

void CompositorService::quit(std::string application) {
    if (connection_) {
        connection_->quit(std::move(application));
    }
}

void CompositorService::findScreen(std::function<void(const std::string &)> found) {
    if (connection_) {
        connection_->findScreen(std::move(found));
    } else {
        found("");
    }
}

void CompositorService::findApplications(std::function<void(std::map<uint32_t, std::string>)> found) {
    if (connection_) {
        connection_->findApplications(std::move(found));
    } else {
        found({});
    }
}

void CompositorService::goToWorkspace(std::string id) {
    if (connection_) {
        connection_->goToWorkspace(std::move(id));
    }
}

void CompositorService::findWindows(
    std::shared_ptr<const morphglass::Image> picture, std::function<void(std::vector<DesktopWindow>)> found
) {
    const Compositor compositor = currentCompositor();
    if (compositor == Compositor::Hyprland || compositor == Compositor::Niri) {
        connection_->findWindows(std::move(picture), std::move(found));
    } else {
        found({});
    }
}

bool CompositorService::lock() {
    if (currentCompositor() != Compositor::AquaTide) {
        return false;
    }
    connection_->commandLater(R"({"action":"lock"})");
    return true;
}

bool CompositorService::sleep() {
    if (currentCompositor() != Compositor::AquaTide) {
        return false;
    }
    connection_->commandLater(R"({"action":"suspend"})");
    return true;
}

bool CompositorService::logOut() {
    const auto request = requestToLogOut(currentCompositor());
    if (request.empty() || !connection_) {
        return false;
    }
    connection_->commandLater(request);
    return true;
}

void CompositorService::setScreensOn(bool on) {
    if (connection_) {
        connection_->commandLater(requestForScreens(currentCompositor(), on));
    }
}

} // namespace dewmorph
