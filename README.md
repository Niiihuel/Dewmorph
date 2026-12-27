# Dewmorph

A desktop shell for Wayland, in C++20. Its interface is made with [Morphglass](https://github.com/Niiihuel/Morphglass) and drawn by [Lightmorph](https://github.com/Niiihuel/Lightmorph), and it follows macOS: a header with the application's menus, a dynamic island in the middle, and the icons that applications add.

For now it is the header with the island at rest.

## Build and run

It needs Clang or GCC, CMake, Ninja, SDL 3.4, Vulkan, Wayland with `wayland-protocols`, Pango, and a checkout of Morphglass on its branch `dewmorph` in `../UIKit-dewmorph` (or in `-DDEWMORPH_MORPHGLASS=<path>`).

```sh
cmake -G Ninja -S . -B .build/release -DCMAKE_BUILD_TYPE=Release
cmake --build .build/release
.build/release/dewmorph
```

It runs in any compositor with `wlr-layer-shell`, such as niri, Hyprland or Sway, and not in GNOME.

With two graphics cards Lightmorph takes the dedicated one. To draw with the integrated one, name its driver: `VK_DRIVER_FILES=/usr/share/vulkan/icd.d/radeon_icd.json dewmorph`.

## Tests

```sh
cmake --build .build/release --target DewmorphTests && ctest --test-dir .build/release -R Dewmorph
Tests/headless.sh .build/bar.png 3024 600 2    # a picture of the bar in a compositor without a screen
```

## Layout

| Path | What |
| --- | --- |
| `Source/Windows` | The panels of the desktop, over the layer shell |
| `Source/Bar` | The header and its island |
| `Protocols` | Wayland protocols that `wayland-protocols` does not bring |

What any application could use goes in Morphglass; what only a desktop needs goes here. [Noctalia](https://github.com/noctalia-dev/noctalia) (MIT) is the reference for how a shell is put together; none of its code is here.

## License

[MIT](LICENSE).
