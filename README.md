# Dewmorph

A desktop shell for Wayland, in C++20. Its interface is made with [Morphglass](https://github.com/Niiihuel/Morphglass) and drawn by [Lightmorph](https://github.com/Niiihuel/Lightmorph), and it follows macOS: a header with the application's menus, a dynamic island in the middle, and the icons that applications add.

For now it is the header with its island. At rest the island is a black pill. When the volume changes, whoever changes it, the island opens to show it and closes a moment later. Under the pointer, or when it is pressed, it shows a bar for each application that sounds too, and they can be dragged.

## Build and run

It needs Clang or GCC, CMake, Ninja, SDL 3.4, Vulkan, Wayland with `wayland-protocols`, Pango, WirePlumber 0.5, and a checkout of Morphglass on its branch `dewmorph` in `../UIKit-dewmorph` (or in `-DDEWMORPH_MORPHGLASS=<path>`).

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
Tests/headless.sh .build/bar.png 3024 600 2    # pictures of the bar in a compositor without a screen, with a sound of its own
```

## Layout

| Path | What |
| --- | --- |
| `Source/Windows` | The panels of the desktop, over the layer shell |
| `Source/Bar` | The header |
| `Source/Island` | The island and what it shows |
| `Source/Audio` | The volume of the output and of each application, through WirePlumber |
| `Source/Applications` | The icons of installed applications |
| `Protocols` | Wayland protocols that `wayland-protocols` does not bring |

What any application could use goes in Morphglass; what only a desktop needs goes here. [Noctalia](https://github.com/noctalia-dev/noctalia) (MIT) is the reference for how a shell is put together, and how `Source/Audio` talks to WirePlumber comes from it.

## License

[MIT](LICENSE). What comes from Noctalia is under [its own MIT license](Licenses/Noctalia.txt).
