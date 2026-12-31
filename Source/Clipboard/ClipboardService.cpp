//
//  Created by niihuel on 2026/12/29.
//  Copyright (c) 2026 niihuel. All rights reserved.
//

#include "Clipboard/ClipboardService.h"
#include "Applications/ApplicationService.h"
#include "DataControl.h"
#include "Images/ImageFile.h"
#include "Language/Language.h"
#include "Windows/BareWindow.h"
#include <algorithm>
#include <array>
#include <cerrno>
#include <csignal>
#include <cstdio>
#include <cstring>
#include <fcntl.h>
#include <glib-unix.h>
#include <sstream>
#include <thread>
#include <unistd.h>
#include <utility>
#include <wayland-client.h>

namespace dewmorph {
namespace {
constexpr std::chrono::hours longestTime(8);
constexpr size_t mostClippings = 50;
constexpr size_t mostBytes = 64 << 20;
constexpr size_t largestClipping = 16 << 20;
// Of what is searched in a long text, and of what is seen of it, in characters.
constexpr long longestWords = 2000;
constexpr long longestTitle = 200;
constexpr const char *files = "text/uri-list";
// Of what is copied from here.
constexpr const char *ownType = "application/x-dewmorph-clipping";
constexpr const char *passwordType = "x-kde-passwordManagerHint";
constexpr std::array textTypes{"text/plain;charset=utf-8", "utf8_string", "text/plain"};
// All the names of a text.
constexpr std::array textNames{"text/plain;charset=utf-8", "text/plain", "UTF8_STRING", "STRING", "TEXT"};
// What goes beside another one: how a text looks, and whether the files are to be moved.
constexpr std::array otherTypes{
    "text/html", "x-special/gnome-copied-files", "application/x-kde-cutselection"
};

std::string cut(const std::string &text, long characters) {
    if (g_utf8_strlen(text.c_str(), -1) <= characters) {
        return text;
    }
    return text.substr(
        0, static_cast<size_t>(g_utf8_offset_to_pointer(text.c_str(), characters) - text.c_str())
    );
}

std::string readable(const std::string &data) {
    g_autofree char *valid = g_utf8_make_valid(data.data(), static_cast<gssize>(data.size()));
    return valid;
}

// Its words, one space apart.
std::string lineOf(const std::string &text) {
    std::istringstream words(text);
    std::string line;
    for (std::string word; words >> word && line.size() < size_t{4} * longestTitle;) {
        line += (line.empty() ? "" : " ") + word;
    }
    return cut(line, longestTitle);
}

std::string nameOfFile(const std::string &uri) {
    g_autofree char *path = g_filename_from_uri(uri.c_str(), nullptr, nullptr);
    g_autofree char *name = path ? g_filename_display_basename(path) : nullptr;
    return name ? name : uri;
}

std::optional<std::string> found(const std::vector<std::string> &offered, const char *type) {
    const auto known = std::ranges::find_if(offered, [&](const std::string &each) {
        return g_ascii_strcasecmp(each.c_str(), type) == 0;
    });
    return known == offered.end() ? std::nullopt : std::optional(*known);
}

bool isText(const std::string &type) {
    return std::ranges::any_of(textNames, [&](const char *name) {
        return g_ascii_strcasecmp(type.c_str(), name) == 0;
    });
}

// The program that pastes may be slow, or may end before it has it all.
void send(int pipe, std::shared_ptr<const std::string> data) {
    std::thread([pipe, data = std::move(data)] {
        sigset_t broken;
        sigemptyset(&broken);
        sigaddset(&broken, SIGPIPE);
        pthread_sigmask(SIG_BLOCK, &broken, nullptr);
        fcntl(pipe, F_SETFL, 0);
        for (size_t at = 0; at < data->size();) {
            const ssize_t count = ::write(pipe, data->data() + at, data->size() - at);
            if (count < 0 && errno != EINTR) {
                break;
            }
            at += static_cast<size_t>(std::max<ssize_t>(count, 0));
        }
        ::close(pipe);
    }).detach();
}

} // namespace

std::optional<std::string> wantedType(const std::vector<std::string> &offered) {
    const auto find = [&](const char *type) { return found(offered, type); };
    if (find(passwordType) || find(ownType)) {
        return {};
    }
    // A program that offers a picture of its text has the text for itself.
    for (const char *type :
         {files, textTypes[0], textTypes[1], textTypes[2], "image/png", "image/jpeg", "image/webp"}) {
        if (auto known = find(type)) {
            return known;
        }
    }
    return {};
}

std::vector<std::string> keptTypes(const std::vector<std::string> &offered) {
    const auto wanted = wantedType(offered);
    if (!wanted) {
        return {};
    }
    std::vector<std::string> kept{*wanted};
    const auto add = [&](const char *type) {
        const auto known = found(offered, type);
        if (known && std::ranges::find(kept, *known) == kept.end()) {
            kept.push_back(*known);
        }
        return known.has_value();
    };
    if (*wanted == files) {
        // The first that there is.
        static_cast<void>(std::ranges::any_of(textTypes, add));
    }
    std::ranges::for_each(otherTypes, add);
    return kept;
}

std::shared_ptr<const std::string>
dataOf(const std::map<std::string, std::shared_ptr<const std::string>> &kept, const std::string &type) {
    if (const auto known = kept.find(type); known != kept.end()) {
        return known->second;
    }
    if (!isText(type)) {
        return nullptr;
    }
    const auto text = std::ranges::find_if(kept, [](const auto &each) { return isText(each.first); });
    return text == kept.end() ? nullptr : text->second;
}

std::optional<Clipping> clippingOf(std::string type, std::string data) {
    Clipping one{.type = std::move(type), .time = std::chrono::system_clock::now()};
    if (one.type.starts_with("image/")) {
        const auto picture =
            morphglass::Image::fromData({reinterpret_cast<const uint8_t *>(data.data()), data.size()});
        if (!picture) {
            return {};
        }
        const auto size = picture->pixelSize();
        one.title = tr("Image, ") + std::to_string(std::lround(size.width)) + " × " +
                    std::to_string(std::lround(size.height));
        one.icon = shrunk(picture, 2 * Application::iconSide);
    } else if (one.type == files) {
        std::istringstream lines(readable(data));
        size_t count = 0;
        for (std::string line; std::getline(lines, line);) {
            if (line.ends_with('\r')) {
                line.pop_back();
            }
            if (!line.empty() && !line.starts_with('#')) {
                const std::string name = nameOfFile(line);
                one.title = count++ ? one.title : name;
                one.words += name + " ";
            }
        }
        one.title =
            lineOf(one.title) + (count > 1 ? tr(" and ") + std::to_string(count - 1) + tr(" more") : "");
    } else {
        const std::string text = readable(data);
        one.title = lineOf(text);
        one.words = cut(text, longestWords);
    }
    if (one.title.empty()) {
        return {};
    }
    one.data = std::make_shared<const std::string>(std::move(data));
    return one;
}

void remember(
    std::vector<Clipping> &all, std::optional<Clipping> one, std::chrono::system_clock::time_point now
) {
    if (one) {
        std::erase_if(all, [&](const Clipping &each) { return *each.data == *one->data; });
        one->time = now;
        all.insert(all.begin(), std::move(*one));
    }
    size_t bytes = 0;
    size_t count = 0;
    std::erase_if(all, [&](const Clipping &each) {
        bytes += each.data->size();
        return ++count > mostClippings || bytes > mostBytes || now - each.time > longestTime;
    });
}

struct ClipboardService::Listeners {
    static ClipboardService &of(void *data) {
        return *static_cast<ClipboardService *>(data);
    }

    static constexpr wl_registry_listener globals{
        .global =
            [](void *data, wl_registry *registry, uint32_t name, const char *interface, uint32_t) {
                auto &self = of(data);
                if (!self.manager_ &&
                    std::strcmp(interface, ext_data_control_manager_v1_interface.name) == 0) {
                    self.manager_ = static_cast<ext_data_control_manager_v1 *>(
                        wl_registry_bind(registry, name, &ext_data_control_manager_v1_interface, 1)
                    );
                } else if (!self.seat_ && std::strcmp(interface, wl_seat_interface.name) == 0) {
                    self.seat_ =
                        static_cast<wl_seat *>(wl_registry_bind(registry, name, &wl_seat_interface, 1));
                }
            },
        .global_remove = [](void *, wl_registry *, uint32_t) {},
    };
    static constexpr ext_data_control_offer_v1_listener offer{
        .offer = [](void *data, ext_data_control_offer_v1 *offer, const char *type) {
            of(data).offers_[offer].emplace_back(type);
        },
    };
    static constexpr ext_data_control_device_v1_listener device{
        .data_offer =
            [](void *data, ext_data_control_device_v1 *, ext_data_control_offer_v1 *one) {
                of(data).offers_[one] = {};
                ext_data_control_offer_v1_add_listener(one, &offer, data);
            },
        .selection = [](void *data,
                        ext_data_control_device_v1 *,
                        ext_data_control_offer_v1 *offer) { offer ? of(data).take(offer) : of(data).lose(); },
        .finished = [](void *data, ext_data_control_device_v1 *) { of(data).loop_.interrupt(); },
        // Of what is only selected.
        .primary_selection =
            [](void *data, ext_data_control_device_v1 *, ext_data_control_offer_v1 *offer) {
                if (offer) {
                    of(data).offers_.erase(offer);
                    ext_data_control_offer_v1_destroy(offer);
                }
            },
    };
    static constexpr ext_data_control_source_v1_listener source{
        .send =
            [](void *data, ext_data_control_source_v1 *source, const char *type, int32_t pipe) {
                // The one from before may still be asked for what it had.
                auto contents = of(data).source_ == source ? dataOf(of(data).copied_, type) : nullptr;
                contents ? send(pipe, std::move(contents)) : static_cast<void>(::close(pipe));
            },
        .cancelled =
            [](void *data, ext_data_control_source_v1 *source) {
                if (of(data).source_ == source) {
                    of(data).source_ = nullptr;
                    of(data).copied_.clear();
                }
                ext_data_control_source_v1_destroy(source);
            },
    };
};

ClipboardService::ClipboardService(Handler copied) : handler_(std::make_shared<Handler>(std::move(copied))) {
    loop_.start([this] { return open(); }, [this] { close(); });
}

ClipboardService::~ClipboardService() {
    loop_.stop();
}

bool ClipboardService::open() {
    display_ = wl_display_connect(nullptr);
    if (!display_) {
        return false;
    }
    wl_registry *registry = wl_display_get_registry(display_);
    wl_registry_add_listener(registry, &Listeners::globals, this);
    wl_display_roundtrip(display_);
    wl_registry_destroy(registry);
    if (!seat_ || !manager_) {
        std::fprintf(stderr, "Dewmorph: the compositor does not tell what is copied\n");
        return true;
    }
    device_ = ext_data_control_manager_v1_get_data_device(manager_, seat_);
    ext_data_control_device_v1_add_listener(device_, &Listeners::device, this);
    wl_display_roundtrip(display_);
    const auto condition = static_cast<GIOCondition>(G_IO_IN | G_IO_HUP | G_IO_ERR);
    events_ = g_unix_fd_source_new(wl_display_get_fd(display_), condition);
    const GUnixFDSourceFunc came = [](int, GIOCondition, void *data) -> gboolean {
        auto &self = Listeners::of(data);
        if (!readEvents(self.display_)) {
            self.loop_.interrupt();
            return G_SOURCE_REMOVE;
        }
        wl_display_flush(self.display_);
        return G_SOURCE_CONTINUE;
    };
    g_source_set_callback(events_, G_SOURCE_FUNC(came), this, nullptr);
    g_source_attach(events_, loop_.context());
    return true;
}

void ClipboardService::close() {
    endReading();
    if (events_) {
        g_source_destroy(events_);
        g_source_unref(std::exchange(events_, nullptr));
    }
    for (const auto &[offer, types] : std::exchange(offers_, {})) {
        ext_data_control_offer_v1_destroy(offer);
    }
    if (source_) {
        ext_data_control_source_v1_destroy(std::exchange(source_, nullptr));
    }
    if (device_) {
        ext_data_control_device_v1_destroy(std::exchange(device_, nullptr));
    }
    if (manager_) {
        ext_data_control_manager_v1_destroy(std::exchange(manager_, nullptr));
    }
    if (seat_) {
        wl_seat_destroy(std::exchange(seat_, nullptr));
    }
    if (display_) {
        wl_display_disconnect(std::exchange(display_, nullptr));
    }
}

void ClipboardService::take(ext_data_control_offer_v1 *offer) {
    const auto types = std::exchange(offers_[offer], {});
    offers_.erase(offer);
    // What is copied from here is all here.
    if (!found(types, ownType)) {
        // What was still coming is not what is copied now.
        endReading();
        kept_.clear();
        isLost_ = false;
        for (const auto &type : keptTypes(types)) {
            int ends[2];
            if (pipe2(ends, O_CLOEXEC) != 0) {
                break;
            }
            ext_data_control_offer_v1_receive(offer, type.c_str(), ends[1]);
            wl_display_flush(display_);
            ::close(ends[1]);
            fcntl(ends[0], F_SETFL, O_NONBLOCK);
            auto &reading = *readings_.emplace_back(
                std::make_unique<Reading>(Reading{this, type, readings_.empty(), ends[0]})
            );
            reading.source =
                g_unix_fd_source_new(reading.pipe, static_cast<GIOCondition>(G_IO_IN | G_IO_HUP | G_IO_ERR));
            const GUnixFDSourceFunc came = [](int, GIOCondition, void *data) -> gboolean {
                auto &one = *static_cast<Reading *>(data);
                return one.service->read(one) ? G_SOURCE_CONTINUE : G_SOURCE_REMOVE;
            };
            g_source_set_callback(reading.source, G_SOURCE_FUNC(came), &reading, nullptr);
            g_source_attach(reading.source, loop_.context());
        }
    }
    ext_data_control_offer_v1_destroy(offer);
}

bool ClipboardService::read(Reading &reading) {
    std::array<char, 1 << 16> part{};
    const ssize_t count = ::read(reading.pipe, part.data(), part.size());
    if (count < 0 && (errno == EAGAIN || errno == EINTR)) {
        return true;
    }
    if (count > 0 && reading.data.size() + static_cast<size_t>(count) <= largestClipping) {
        reading.data.append(part.data(), static_cast<size_t>(count));
        return true;
    }
    if (count == 0 && !reading.data.empty()) {
        if (reading.isMain) {
            if (auto clipping = clippingOf(reading.type, reading.data)) {
                performOnMainThread([handler = std::weak_ptr(handler_), clipping = std::move(*clipping)] {
                    if (const auto copied = handler.lock()) {
                        (*copied)(clipping);
                    }
                });
            }
        }
        kept_[reading.type] = std::make_shared<const std::string>(std::move(reading.data));
    }
    end(reading);
    std::erase_if(readings_, [&](const auto &each) { return each.get() == &reading; });
    if (readings_.empty() && isLost_) {
        lose();
    }
    return false;
}

void ClipboardService::end(const Reading &reading) {
    g_source_destroy(reading.source);
    g_source_unref(reading.source);
    ::close(reading.pipe);
}

void ClipboardService::endReading() {
    for (const auto &each : std::exchange(readings_, {})) {
        end(*each);
    }
}

void ClipboardService::lose() {
    isLost_ = true;
    // Once: whoever clears it after that wants it gone.
    if (readings_.empty() && !kept_.empty()) {
        offer(std::exchange(kept_, {}));
    }
}

void ClipboardService::offer(Contents contents) {
    if (!device_) {
        return;
    }
    // The one from before is told that it is not used any more, and goes then.
    source_ = ext_data_control_manager_v1_create_data_source(manager_);
    ext_data_control_source_v1_add_listener(source_, &Listeners::source, this);
    const auto tell = [this](const char *name) { ext_data_control_source_v1_offer(source_, name); };
    tell(ownType);
    for (const auto &each : contents) {
        tell(each.first.c_str());
    }
    for (const char *name : textNames) {
        if (!contents.contains(name) && dataOf(contents, name)) {
            tell(name);
        }
    }
    copied_ = std::move(contents);
    ext_data_control_device_v1_set_selection(device_, source_);
    wl_display_flush(display_);
}

void ClipboardService::copy(const Clipping &clipping) {
    loop_.perform([this, type = clipping.type, data = clipping.data] {
        // What the program had is not what is copied now.
        endReading();
        kept_.clear();
        offer({{type, data}});
    });
}

} // namespace dewmorph
