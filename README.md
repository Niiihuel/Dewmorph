# Dewmorph

A desktop shell for Wayland, in C++20. Its interface is made with [Morphglass](https://github.com/Niiihuel/Morphglass) and drawn by [Lightmorph](https://github.com/Niiihuel/Lightmorph), and it follows macOS: a header with the application's menus, a dynamic island in the middle, and the icons that applications add.

For now it is the header, with its island and the icons at its right. At rest the island is a black pill. When the volume changes, whoever changes it, the island opens to show it and closes a moment later. Under the pointer, or when it is pressed, it shows a bar for each application that sounds too, and they can be dragged.

While something plays, the island has its artwork and a waveform in the color of the artwork. Pressed, it opens the player: the song, its timeline, and the buttons to pause and to change songs. With more than one player the wheel goes from one to the next, and in the open island to the volumes too. A paused song stays for 30 seconds.

At the right are Bluetooth, the battery and Wi-Fi, each while the computer has it. A press opens its menu in a popover of Liquid Glass, in its light or dark appearance; the pointer over another icon goes to that one, and a press elsewhere or Escape closes it:

- Wi-Fi turns on and off and lists the networks. A press on one takes the popover to a page of its own, where it is joined or left and a new one asks for its password, which is saved once it works. The networks of companies, which ask for a user too, are only joined when they are known.
- Bluetooth turns on and off, and connects the devices that are already paired.
- The battery tells its level, the time left and where the power comes from, and chooses the energy mode.

A program cannot see what is behind its own window, so as a menu opens the shell takes a picture of that part of the screen for the glass to bend (`Source/Windows/ScreenPicture.cpp`). It stays in memory while there is a menu and goes nowhere else. It needs a compositor with `wlr-screencopy`, as Sway, Hyprland and niri; with others the menus are of the system's thick material. What moves behind an open menu does not move in its glass.

## Build and run

It needs Clang or GCC, CMake, Ninja, SDL 3.4, Vulkan, Wayland with `wayland-protocols`, Pango, WirePlumber 0.5, GLib (GIO), libcurl 7.85, and a checkout of Morphglass on its branch `dewmorph` in `../UIKit-dewmorph` (or in `-DDEWMORPH_MORPHGLASS=<path>`).

```sh
cmake -G Ninja -S . -B .build/release -DCMAKE_BUILD_TYPE=Release
cmake --build .build/release
.build/release/dewmorph
```

The icons need NetworkManager, BlueZ, UPower and power-profiles-daemon; without one of them, what it stands for is not shown.

It runs in any compositor with `wlr-layer-shell`, such as niri, Hyprland or Sway, and not in GNOME.

With two graphics cards Lightmorph takes the dedicated one. To draw with the integrated one, name its driver: `VK_DRIVER_FILES=/usr/share/vulkan/icd.d/radeon_icd.json dewmorph`.

## Tests

```sh
cmake --build .build/release --target DewmorphTests && ctest --test-dir .build/release -R Dewmorph
Tests/headless.sh .build/bar.png 3024 600 2    # pictures of the bar in a compositor without a screen, with a sound, a player, a battery and radios of its own
```

## Layout

| Path | What |
| --- | --- |
| `Source/Windows` | The panels of the desktop, over the layer shell |
| `Source/Bar` | The header |
| `Source/Island` | The island and what it shows |
| `Source/Audio` | The volume of the output and of each application, through WirePlumber |
| `Source/Media` | What plays in any application, through MPRIS, and its artwork |
| `Source/Status` | The icons at the right and what their menus have |
| `Source/Menus` | What a menu shows in its popover, with the kit's list |
| `Source/Battery` | The battery and the energy modes, through UPower and power-profiles-daemon |
| `Source/Network` | The Wi-Fi, through NetworkManager |
| `Source/Bluetooth` | The paired devices, through BlueZ |
| `Source/Services` | The threads where the services listen, and D-Bus |
| `Source/Applications` | The icons of installed applications |
| `Protocols` | Wayland protocols that `wayland-protocols` does not bring |

What any application could use goes in Morphglass; what only a desktop needs goes here. [Noctalia](https://github.com/noctalia-dev/noctalia) (MIT) is the reference for how a shell is put together, and how `Source/Audio`, `Source/Media`, `Source/Network`, `Source/Bluetooth` and `Source/Battery` talk to the system comes from it.

## License

[MIT](LICENSE). What comes from Noctalia is under [its own MIT license](Licenses/Noctalia.txt).
