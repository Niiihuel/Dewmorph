# Dewmorph

A desktop shell for Wayland, in C++20. Its interface is made with [Morphglass](https://github.com/Niiihuel/Morphglass) and drawn by [Lightmorph](https://github.com/Niiihuel/Lightmorph), and it follows macOS: a header with the application's menus, a dynamic island in the middle, and the icons that applications add.

For now it is the header, with its island, the menus at its left, and the icons, the Control Center and the clock at its right. At rest the island is a black pill. When the volume changes, whoever changes it, the island opens to show it and closes a moment later. Under the pointer, or when it is pressed, it shows a bar for each application that sounds too, and they can be dragged.

While something plays, the island has its artwork and a waveform in the color of the artwork. Pressed, it opens the player: the song, its timeline, and the buttons to pause and to change songs. With more than one player the wheel goes from one to the next, and in the open island to the volumes too. A paused song stays for 30 seconds.

A press on anything else in the header opens its menu in a popover of Liquid Glass, in its light or dark appearance; the pointer over another one goes to that one, and a press elsewhere or Escape closes it. At the left are:

- The logo of the compositor, Hyprland, or a drop in others, with what the computer is, and to sleep, restart, shut down, lock the screen and log out. What closes the applications asks first, on a page of its own.
- The name of the application in use, to quit it, which closes all its windows.
- Window, to zoom the one in use, take it to the full screen and close it, and to minimize it where the compositor can.

At the right are the clock, whose menu is a calendar and which writes the date as the region of `LC_TIME` does, and Bluetooth, the battery and Wi-Fi, each while the computer has it:

- Wi-Fi turns on and off and lists the networks. A press on one takes the popover to a page of its own, where it is joined, left or forgotten and tells its security, its band and its addresses. A new one asks there for its password, which is saved once it works. The networks of companies, which ask for a user too, are only joined when they are known.
- Bluetooth turns on and off, and connects the devices that are already paired. The button at the end of each opens its page, with its battery and its address.
- The Control Center has Wi-Fi, Bluetooth, what plays, Focus, Dark Mode, Night Shift, a screenshot, the light of the screen and the volume in one panel, laid out as in macOS 26, each on a glass of its own. They can be put in another order, as below. The disc of a tile turns it on or off, and the rest of it takes the place of the panel with what it is about, as on a Mac: the networks, the devices, how long Do Not Disturb lasts, or, for the sound, the outputs to choose from. Dark Mode is the setting of the desktop that the other programs follow, with the theme of the older ones when it has a pair, as `adw-gtk3` and `adw-gtk3-dark`. Night Shift makes the screens warmer until it is turned off, where the compositor has wlr-gamma-control and no other program does the same. Do Not Disturb and Night Shift are as they were when the header starts again. What the computer does not have is not there.
- While a program uses a microphone or a camera there is a dot beside the icon of the Control Center, orange or, with a camera, green, and the panel tells which programs over its tiles, one beside the other. PipeWire tells of the microphones, and not of what only hears what sounds, as a visualizer. The kernel tells who opens a camera, and PipeWire who sees one through it. The recording of the screen is not told of.
- The battery tells its level, the time left and where the power comes from, and chooses the energy mode. Its page tells how much it still holds of what it did when it was new.

Between them and the island are the icons that the programs add, as Discord or OBS, the newest at the left. A press opens the menu of the program with its marks, and a row with others in it goes to a page of its own. "Open", over the rest, does what a press on the icon does in other desktops, for the programs that say that they do something then. Icons of a single gray are drawn in white, as the others, and those that would go under the island are not shown. Dewmorph does this as `org.kde.StatusNotifierWatcher`, which one program has at a time, as the notifications. The pictures inside the menus are not drawn.

The notifications of the programs come at the right under the header, on glass, and stay for five seconds, for the time they ask for, or while the pointer is on them. Those of one program lie in a pile, and those that are urgent wait for an answer. A press on one tells its program and goes to its window, and its buttons are under its text. After that they are kept in the notification center, the last hundred, until they are opened or cleared. The bell in the header, which has a dot while there are any, opens it: a column at the edge of the screen without a panel behind it, with a pile for each program, which a press opens and "Show Less" closes. With Do Not Disturb, in the Control Center, only the urgent ones come: the others go to the notification center at once, and the bell is a moon. All of this is only in memory. Dewmorph does this as `org.freedesktop.Notifications`, which one program has at a time: when there is another one already, as mako or dunst, it waits for that one to end.

"Edit Controls", at the foot of the Control Center, is as that of macOS 26: the free places of its grid are seen as circles, and a control is dragged to any of them while the others make room. The button at the corner of each takes it away, as a drag out of the panel does, and those that are not in the grid wait under it to be put back. A press of the other button of the mouse, also without editing, chooses its size, of the two or three that it has. The places are kept with the rest. There is one Control Center, and nothing goes from it to the header.

The button with a camera in the Control Center closes it and takes a picture of the whole screen, without the pointer. It goes to `Screenshots` in the folder of pictures, with its date and time, and is seen small at the corner of the screen for five seconds, or while the pointer is on it. A press there opens it in the application for pictures. There is no choice of a part or a window, and nothing records a video.

A program cannot see what is behind its own window, so as a menu opens the shell takes a picture of that part of the screen for the glass to bend (`Source/Windows/ScreenPicture.cpp`). That one stays in memory while there is a menu and goes nowhere else. It needs a compositor with `wlr-screencopy`, as Sway, Hyprland and niri; with others the menus are of the system's thick material. What moves behind an open menu does not move in its glass.

## Build and run

It needs Clang or GCC, CMake, Ninja, SDL 3.4, Vulkan, Wayland with `wayland-protocols`, Pango, WirePlumber 0.5, GLib (GIO), librsvg, libcurl 7.85, and a checkout of Morphglass on its branch `dewmorph` in `../UIKit-dewmorph` (or in `-DDEWMORPH_MORPHGLASS=<path>`).

```sh
cmake -G Ninja -S . -B .build/release -DCMAKE_BUILD_TYPE=Release
cmake --build .build/release
.build/release/dewmorph
```

The icons need NetworkManager, BlueZ, UPower and power-profiles-daemon, and the menu of the logo and the light of the screen logind; without one of the first four, what it stands for is not shown.

It runs in any compositor with `wlr-layer-shell`, such as niri, Hyprland or Sway, and not in GNOME. It is made for Hyprland, configured in Lua, which tells of the application in use and its window through its sockets; aqua-tide does too, and in others the header has neither of the two menus. The screen is locked by what listens to logind for it, as `hypridle` with `hyprlock`; without it Lock Screen does nothing.

With two graphics cards Lightmorph takes the dedicated one. To draw with the integrated one, name its driver: `VK_DRIVER_FILES=/usr/share/vulkan/icd.d/radeon_icd.json dewmorph`.

## Tests

```sh
cmake --build .build/release --target DewmorphTests && ctest --test-dir .build/release -R Dewmorph
Tests/headless.sh .build/bar.png 3024 600 2    # pictures of the bar in a compositor without a screen, with a sound, a player, windows, a battery and radios of its own
```

## Layout

| Path | What |
| --- | --- |
| `Source/Windows` | The panels of the desktop, over the layer shell, and what the compositor tells of the windows |
| `Source/Bar` | The header |
| `Source/Island` | The island and what it shows |
| `Source/Audio` | The volume of the output and of each application, and who uses a microphone, through WirePlumber |
| `Source/Media` | What plays in any application, through MPRIS, and its artwork |
| `Source/Status` | What is at both ends of the header, and what their menus have |
| `Source/Menus` | What a menu shows in its popover, with the kit's list |
| `Source/Tray` | The icons that programs add and their menus, through StatusNotifierItem and dbusmenu |
| `Source/Battery` | The battery and the energy modes, through UPower and power-profiles-daemon |
| `Source/Session` | To sleep, restart, shut down, lock and log out, through logind |
| `Source/Network` | The Wi-Fi, through NetworkManager |
| `Source/Bluetooth` | The paired devices, through BlueZ |
| `Source/ControlCenter` | The controls of the Control Center |
| `Source/Display` | The light of the screen, from the kernel and through logind, and its colors at night |
| `Source/Appearance` | Whether the desktop is dark, and its theme of icons, from its settings |
| `Source/Privacy` | Who has a camera open, from the kernel |
| `Source/Screenshots` | The pictures of the screen that are kept, and the small one at the corner |
| `Source/Services` | The threads where the services listen, D-Bus, and what is kept from one time to the next |
| `Source/Applications` | The icons and the names of installed applications |
| `Source/Images` | Pictures from files and from memory |
| `Protocols` | Wayland protocols that `wayland-protocols` does not bring |

What any application could use goes in Morphglass; what only a desktop needs goes here. [Noctalia](https://github.com/noctalia-dev/noctalia) (MIT) is the reference for how a shell is put together, and how `Source/Audio`, `Source/Media`, `Source/Network`, `Source/Bluetooth` and `Source/Battery` talk to the system comes from it.

## License

[MIT](LICENSE). Hyprland and its logo are trademarks of Hyprland Development, which has nothing to do with this project: the header shows the logo to tell which compositor it runs in, under [its policy](https://hypr.land/trademark-usage). What comes from Noctalia is under [its own MIT license](Licenses/Noctalia.txt).
