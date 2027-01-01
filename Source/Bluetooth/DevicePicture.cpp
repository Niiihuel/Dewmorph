//
//  Created by niihuel on 2027/01/01.
//  Copyright (c) 2027 niihuel. All rights reserved.
//

#include "Bluetooth/DevicePicture.h"
#include "Images/ImageFile.h"
#include <algorithm>
#include <array>
#include <gio/gio.h>

namespace dewmorph {
namespace {

// At twice the points that it has in the island, and a little more.
constexpr int pictureSide = 128;
constexpr std::string_view apple = "v004C";
constexpr std::string_view sony = "v054C";

} // namespace

std::string deviceKind(const BluetoothDevice &device) {
    const auto is = [&](const char *prefix) { return device.iconName.starts_with(prefix); };
    const auto isOneOf = [](const std::string &text, const auto &all) {
        return std::ranges::any_of(all, [&](std::string_view each) {
            return text.find(each) != std::string::npos;
        });
    };
    g_autofree char *lowered = g_utf8_strdown(device.name.c_str(), -1);
    const std::string name = lowered;
    if (is("audio-head")) {
        if (device.model.starts_with(apple)) {
            constexpr std::array<std::string_view, 4> pro{"p200E", "p2014", "p2024", "p2027"};
            constexpr std::array<std::string_view, 2> max{"p200A", "p201F"};
            constexpr std::array<std::string_view, 5> plain{"p2002", "p200F", "p2013", "p2019", "p201B"};
            if (isOneOf(device.model, pro)) {
                return "airpods-pro";
            }
            if (isOneOf(device.model, max)) {
                return "airpods-max";
            }
            if (isOneOf(device.model, plain)) {
                return "airpods";
            }
        }
        // They do not say which of the two they are.
        constexpr std::array<std::string_view, 6> small{"buds", "pods", "earbud", "tws", "wf-", "in-ear"};
        return isOneOf(name, small) ? "earbuds" : "headphones";
    }
    if (is("input-gaming")) {
        return device.model.starts_with(sony) ? "dualshock" : "gamepad";
    }
    return is("audio-input")      ? ""
           : is("audio")          ? "speaker"
           : is("input-mouse")    ? "mouse"
           : is("input-keyboard") ? "keyboard"
           : is("phone")          ? "phone"
                                  : "";
}

std::filesystem::path
devicePictureFile(const BluetoothDevice &device, const std::vector<std::filesystem::path> &folders) {
    for (const auto &folder : folders) {
        for (const std::string &name : {device.model, deviceKind(device)}) {
            for (const char *extension : {".png", ".webp", ".svg"}) {
                std::error_code ignored;
                if (const auto file = folder / (name + extension);
                    !name.empty() && std::filesystem::is_regular_file(file, ignored)) {
                    return file;
                }
            }
        }
    }
    return {};
}

std::shared_ptr<const morphglass::Image> devicePicture(const BluetoothDevice &device) {
    std::error_code ignored;
    const auto file = devicePictureFile(
        device,
        {std::filesystem::path(g_get_user_data_dir()) / "dewmorph" / "devices",
         std::filesystem::read_symlink("/proc/self/exe", ignored).parent_path() / "devices"}
    );
    return file.empty() ? nullptr : loadImage(file, pictureSide);
}

} // namespace dewmorph
