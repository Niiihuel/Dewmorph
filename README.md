<div align="center">

# Dewmorph

**A desktop shell for Wayland with the look, the feel and the motion of macOS, in C++20.**

[![Stars](https://img.shields.io/github/stars/Niiihuel/Dewmorph?style=flat&logo=github&color=ffcc00)](https://github.com/Niiihuel/Dewmorph/stargazers)
[![Version](https://img.shields.io/github/v/release/Niiihuel/Dewmorph?label=version&color=0088ff)](https://github.com/Niiihuel/Dewmorph/releases)
[![Arch Linux](https://img.shields.io/badge/Arch_Linux-pacman-1793d1?logo=archlinux&logoColor=white)](#arch)
[![C++20](https://img.shields.io/badge/C%2B%2B-20-0088ff?logo=cplusplus&logoColor=white)](CMakeLists.txt)
[![Wayland](https://img.shields.io/badge/Wayland-niri%20%7C%20Hyprland%20%7C%20Sway-6155f5?logo=wayland&logoColor=white)](#build-and-run)
[![MIT License](https://img.shields.io/github/license/Niiihuel/Dewmorph?color=34c759)](LICENSE)
[![Sponsor](https://img.shields.io/badge/sponsor-%E2%9D%A4-ff2d55?logo=githubsponsors&logoColor=white)](https://github.com/sponsors/Niiihuel)

[![Play the film of Dewmorph, seven minutes long](Documentation/Images/Film.webp)](https://github.com/Niiihuel/Dewmorph/releases/download/v0.0.1-14/dewmorph.mp4)

**[Website](https://dewmorph.pages.dev)** · **[Watch the whole film](https://github.com/Niiihuel/Dewmorph/releases/download/v0.0.1-14/dewmorph.mp4)** · **[Install it](#arch)** · **[Build it](#build-and-run)**

</div>

## A look at it

| ![Light](Documentation/Images/Desktop.jpg)<br>**Light**. The windows side by side, as niri puts them | ![Dark](Documentation/Images/Dark.jpg)<br>**Dark**. Every window at once |
|:-:|:-:|
| ![Dynamic island](Documentation/Images/Island.jpg)<br>**Dynamic island**. The player, the volume, timers and a search | ![Calls](Documentation/Images/Call.jpg)<br>**Calls**. Of Discord and others, to answer there |
| ![Control Center](Documentation/Images/ControlCenter.jpg)<br>**Control Center**. Its controls are moved, added and resized | ![Notifications](Documentation/Images/Notifications.jpg)<br>**Notifications**. In piles, with widgets under them |
| ![Screenshots](Documentation/Images/Screenshot.jpg)<br>**Screenshots**. The screen, a window or a part, in a picture or a video | ![Dragged to the island](Documentation/Images/DragToIsland.jpg)<br>**Dragged to the island**. It keeps a capture, or any file, at hand |
| ![Markup](Documentation/Images/Markup.jpg)<br>**Markup**. What is drawn by hand becomes a clean shape | ![Files](Documentation/Images/Files.jpg)<br>**Files**. Icons, list, columns and gallery |
| ![Storage](Documentation/Images/Storage.jpg)<br>**Storage**. What takes room in the disk, beside Activity | ![Settings](Documentation/Images/Settings.jpg)<br>**Settings**. All of them in one window |
| ![Wallpapers](Documentation/Images/Wallpapers.jpg)<br>**Wallpapers**. Chosen on the desktop itself | ![Face ID](Documentation/Images/FaceID.jpg)<br>**Face ID**. The lock screen, with an infrared camera |

The film and the pictures are of a session made for them, in niri: the user, the files, the devices and the call are made up, and so is the answer of the camera in Face ID.

## What it does

Its interface is made with [Morphglass](https://github.com/Niiihuel/Morphglass) and drawn by [Lightmorph](https://github.com/Niiihuel/Lightmorph), and it follows macOS: a header with the application's menus, a dynamic island in the middle, and the icons that applications add.

For now it is the header, with its island, the menus at its left, and the icons, the search, the Control Center and the clock at its right, in the order of a Mac. They are white, or black where the wallpaper that the shell draws is light. At rest the island is a black pill, which grows a little under the pointer. When the volume changes, whoever changes it, the island opens to show it and closes a moment later. Under the pointer, or when it is pressed, it shows a bar for each application that sounds too, and they can be dragged.

While something plays, the island has its artwork and a waveform in the color of the artwork. Its bars are what the song or the video sounds like at that moment, from the low sounds to the high ones, whatever else sounds: a game or a notice never move them. Pressed, it opens the player: the song, its timeline, and the buttons to pause and to change songs. When a song follows another, the island opens once its artwork is there, and says its name and who it is by for a moment, and a press then opens the player. It says so too when the light of the screen, the microphone or the capitals are changed with a key, and when there is 20, 10 or 5% of the battery left. With more than one player the wheel goes from one to the next, and in the open island to the volumes too. A paused song stays for 30 seconds.

With nothing in it, a press opens the search: the pill grows into the field, finds the applications and calculates, as the launcher does, and goes back to the pill with Escape or a press elsewhere. A time that is typed there, or in the launcher, as "15 min" or "1h 30m", starts a timer; with a key, or with the wheel from the player, there are also those of 5, 15 and 25 minutes. While it goes on, the island has its ring and the time that is left, and a press opens its buttons to pause and to stop it. When it ends the island opens by itself, and it rings for a minute or until it is stopped or repeated. A video of the screen has its time there too, and a button to end it. What does not fit in the island, as the timer while a song plays, is in a circle beside it, which opens it. Once it is kept, the island shows how it begins and how long it is. The island also says when the charger is plugged in, and when Do Not Disturb goes on or off. A timer is lost if the shell starts again.

A call has the island too. One that comes opens it until it is answered, with who it is and the buttons to take it or not, in place of its notification; without an action of its program to refuse it, the cross only silences it. One that goes on has its time there, and a waveform of what the others say, and a press opens the buttons to mute the microphone, for every program, and to go to its window; while a song plays it is in the circle. It works with Discord and the programs made from it, Telegram, Signal, Zoom, Teams, Slack, Element and others of their kind, and with what is called from a browser. No program tells that it is in a call, so that is known by its sound: it hears the microphone and sounds at once. One that comes is known by its notification, so a program that shows none does not ring there. A call is hung up in its program.

A Bluetooth device that is connected is shown with its picture and its battery, and again when it has 20 or 10% left. The pictures are drawings of each kind, in `Devices`, and the AirPods and the controllers of a PlayStation have their own. To have another one, put it in `~/.local/share/dewmorph/devices` as a PNG, WebP or SVG with the name of one of those, as `headphones.png`, or with that of the very model, as `v004Cp201B.png`, which is in the `Modalias` that `bluetoothctl info` says.

A disk or a card that is plugged in opens the island for a few seconds, with its name, a button that opens its files and one that ejects it, and is in the circle until it is taken away. "Safe to Remove" says when it can be: all that was written to it is there by then, which may take a while with a slow one. With "Disk in Use" a program still has something of it open. Those that are encrypted are not shown.

The island is a shelf too. When files, a photo, a link or a text are dragged to the header, from any program, it grows and says what it would add. What is dropped stays there, up to twelve things, with its picture and how many there are, while the user goes to another window or workspace. A press opens them: each one can be dragged to where it is wanted, which takes it out of the island, or pressed, which opens it, or copies it if it is a text. The cross empties it. Nothing is copied or moved: it only remembers where each file is, on that screen and until the shell starts again. The picture of a screenshot in the corner can be dragged in the same way, to a window, to a terminal, which gets the path of its file, or to the island.

The Dock is at the foot of the screen, or at one of its sides, measured on that of a Mac. It has the applications that the user keeps there, those that are open, with a dot, the windows that were minimized, the downloads, which open in a fan over it, and the trash. An icon is dragged to another place or out of it to take it away, and the other button of the mouse has what can be done with each. The pointer between the applications and the rest changes its size. It can magnify what is under the pointer and hide itself, in "Desktop & Dock" of the settings, where it can be taken away too. It is a program that the shell starts, with what it has in the same file as the rest of the settings. In niri a window goes into the Dock only with `dewmorph-niri`, with the yellow button or with `minimize-window` in the keys of niri, and comes out of it with a press. What is seen through its glass is the wallpaper, and through the one of its names and its menus also the windows that are behind them.

The right button of the mouse on the desktop opens its menu, as in a Mac: a new folder, the information of the folder of the desktop, another wallpaper, and "Edit Widgets…". That one shows the gallery of Morphglass, from which a calendar, a clock and the batteries are pressed or dragged to any place of the desktop. Each screen keeps its own, and they step back while there is a window over them. The plugins can offer theirs too, which they describe in JSON and the kit draws ([how](Documentation/Plugins.md#widgets)): that of the system shows what is used of the processor, the memory and the graphics. They are white or black as those of a Mac, or all of glass with "Glass widgets" in the settings of the Dock. The files of the desktop are not shown on it yet.

"Applications", in the settings, has those that are installed, each with its size, and removes them: before that it tells what goes with it, how much is free afterwards, or which other one needs it. What is typed there is looked for among the new ones too, those of the repositories of the system, which it installs. pacman does it in `dewmorph-package@.service`, for which the shell asks for the password, and it goes on if the settings are closed. The applications of Flatpak are only removed. The list of the new ones comes with `archlinux-appstream-data`.

"Automatically hide and show the menu bar", in "Menu Bar" of the settings, gives its place to the windows: the header comes down over them when the pointer gets to the top of the screen or a key opens one of its menus, and what the island has to tell is seen all the same. Over what is in the full screen niri shows no header, hidden or not. "Show menu bar background", there too, puts a light or a dark color behind it in place of the wallpaper, and "Show Control Center background" a panel of glass behind its tiles, which are over the desktop without it. Both are off at first, as in macOS 27.

A press on anything else in the header opens its menu in a popover of Liquid Glass, in its light or dark appearance; the pointer over another one goes to that one, and a press elsewhere or Escape closes it. At the left are:

- The logo of the compositor, Hyprland, or a drop in others, with what the computer is, the settings, and to sleep, restart, shut down, lock the screen and log out. What closes the applications asks first, in the middle of the screen.
- A dot for each workspace of the screen in use, long for the one where the user is and dim for those without windows. A press goes to it. They are there in Hyprland and niri.
- The icon of the application in use, to zoom its window, take it to the full screen and close it, to minimize it where the compositor can, and to quit the application, which closes all its windows.

At the right are the clock, which opens the notification center and writes the date as the region of `LC_TIME` does, the magnifying glass, which opens the search in the island, and Bluetooth, the battery and Wi-Fi, each while the computer has it:

- Wi-Fi turns on and off and lists the networks, with those that are not known put away under "Other Networks". A press joins one, or leaves the one in use, and a new one asks for its password on a page of its own, which is saved once it works. The other button of the mouse opens the page of any of them, with its security, its band and its addresses, and where it is forgotten. The networks of companies, which ask for a user too, are only joined when they are known.
- Bluetooth turns on and off, and connects the devices that are already paired, with the battery of each. The other button of the mouse opens the page of one, which also forgets it, as its page in the settings does. New ones are paired in the settings, which look for those that are near. A keyboard that asks for a code to be typed cannot be paired yet.
- The sound chooses its output. After those of the computer come the Bluetooth ones that are paired or near, which are connected at a press and heard as soon as they are there, and the televisions and speakers of the network that announce AirPlay or Google Cast. These are found, but nothing sends them the sound yet, so they cannot be pressed. It does not look for Bluetooth ones while one is connected, whose sound would be cut. Its menu has the volume too.
- The screen has its light, Dark Mode and Night Shift in one menu, what plays has its picture and the buttons to pause it and to go to the next, and Focus turns Do Not Disturb on, and then tells for how long it can be. The other button of the mouse shows those times before it is on.
- The Control Center has Wi-Fi, Bluetooth, what plays, Focus, Dark Mode, Night Shift, a screenshot, the light of the screen and the volume in one panel, laid out as in macOS 26, each on a glass of its own. It opens at the edge of the screen, where the notification center does. They can be put in another order, as below. The disc of a tile turns it on or off, and the rest of it takes the place of the panel with what it is about, as on a Mac: the networks, the devices, how long Do Not Disturb lasts, or, for the sound, the outputs to choose from. Dark Mode is the setting of the desktop that the other programs follow, with the theme of the older ones when it has a pair, as `adw-gtk3` and `adw-gtk3-dark`. Night Shift makes the screens warmer until it is turned off, where the compositor has wlr-gamma-control and no other program does the same. Do Not Disturb and Night Shift are as they were when the header starts again. What the computer does not have is not there.
- While a program uses a microphone or a camera there is a dot beside the icon of the Control Center, orange or, with a camera, green, and the panel tells which programs over its tiles, one beside the other. PipeWire tells of the microphones, and not of what only hears what sounds, as a visualizer. The kernel tells who opens a camera, and PipeWire who sees one through it. The recording of the screen is not told of.
- The battery tells its level, the time left and where the power comes from, chooses the energy mode, and lists the applications that are using much of it, which it looks for only while it is open. In the settings, "Limit Charge to 80%" has it stop there, for a computer that is always plugged in to keep its battery for more years, where UPower or `asusd` can do it, and it stays so. There too is how much it still holds of what it did when it was new.

Between them and the island are the icons that the programs add, as Discord or OBS, the newest at the left. A press opens the menu of the program with its marks, and a row with others in it goes to a page of its own. "Open", over the rest, does what a press on the icon does in other desktops, for the programs that say that they do something then. Icons of a single gray are drawn in white, as the others, and those that do not fit before the island go on at its other side. The one of the program whose window is in use is not among them: the program is at the left then, as any other application, and what it adds is in the menu there, under what is of the window. Dewmorph does this as `org.kde.StatusNotifierWatcher`, which one program has at a time, as the notifications. The pictures inside the menus are not drawn.

The notifications of the programs come at the right under the header, on glass, and stay for five seconds, for the time they ask for, or while the pointer is on them. Those of one program lie in a pile, and those that are urgent wait for an answer. A press on one tells its program and goes to its window, and its buttons are under its text. After that they are kept in the notification center, the last hundred, until they are opened or cleared. The clock opens it: a column at the edge of the screen as that of macOS 27, without a panel behind it, with a pile for each program, which a press opens, and its widgets under them: the calendar, a clock and the batteries of the computer and its devices. "Edit Widgets" opens the gallery, where they are added, and there they are moved, resized and taken away. With Do Not Disturb, in the Control Center, only the urgent ones come: the others go to the notification center at once, and there is a moon in the header. They are there too when the header or the computer start again, then without their buttons: `~/.local/state/dewmorph/notifications` has them, which only its user can read. Dewmorph does this as `org.freedesktop.Notifications`, which one program has at a time: when there is another one already, as mako or dunst, it waits for that one to end.

"Edit Controls", at the foot of the Control Center, is as that of iOS 26: the tiles get more room and a border that glows, the free places of the grid are seen as circles, and a control is dragged to any of them while the others make room. The arc at the lower corner of a tile makes it larger or smaller: the tile goes with the pointer, over the place that it is going to take, and falls into it when it is let go. A control is small, wide or large, with its name where there is room for it, and a slider is two, three or four places wide. The button at the other corner takes a tile away, as a drag out of the panel does. "Add Controls", under the grid, has those that are not in it, which a press adds and a drag puts in a place: also Low Power, Mute Mic, Lock, Timer, Clipboard, Wallpapers, Activity and Settings, which are not in the grid at first and have no icon in the header. A press of the other button of the mouse, also without editing, chooses the size.

Meanwhile the icons at the right of the header are dragged too, those of the programs with them, and the order that they are left in is kept. A control that is dragged from the panel to the header has an icon there as well: Dark Mode, Night Shift and the screenshot do what they do at a press, and the others open their menu. A drag down takes a control away from the header, or puts it in the panel that is open if that one does not have it. The clock, the battery, the bell and the icons of the programs only change places. The "+" that appears in the header opens another Control Center, up to four, with an icon of its own and all the controls to choose from; one that is left empty is gone. "Reset", beside "Done", asks for a second press and puts everything back as it was at first. Escape is "Done" while there is something being edited.

The button with a camera in the Control Center opens the bar of Shift-Command-5 of a Mac at the bottom of the screen, on glass, which can be dragged away. It takes a picture or a video of the whole screen, of a window or of a part of it:

- The screen is taken with a press anywhere, Return or the button of the bar.
- A window is tinted under the pointer, and a press takes it alone, also what others cover of it, with its corners and a shadow around it. With Alt it has no shadow. Hyprland and niri tell of the windows: in others this is not offered. niri does not say which part of its columns is in view, so the sides of the windows are looked for in the picture of the screen, and one that others cover is taken as it is seen.
- A part is moved from its inside, made larger from its circles and its sides, and drawn again from outside of it. It is there the next time.
- A video has the pointer, and goes on until the square in a ring in the header is pressed. A microphone that stops or is unplugged leaves silence in it. `ffmpeg` writes it, in H.264 with the processor: without it only pictures are offered. There is one at a time.
- "Options" has the folder where they go, or only the clipboard, a timer of 5 or 10 seconds, in which the screen can be used, the microphone of the videos, and whether there is a thumbnail, the part is remembered and the pointer is in the pictures. All of it is kept.
- "Freeze Screen", there too, leaves the screen as it was when the bar or the cross came, and that is what the picture has: a menu that closes or a video that goes on can be taken. Without it the screen goes on moving under the bar. It does not count for videos, nor with a timer.

They go to `Screenshots` in the folder of pictures until another place is chosen, with their date and time, and a picture can be pasted at once too, through `wl-copy`. They are seen small at the corner of the screen for eight seconds, or while the pointer is there. A press opens a picture to draw on it and a video in the application of the user for it, and a drag to the edge sends them away. At their foot are the tools: to draw, to show the file in its folder, and to put it in the trash. Escape leaves without taking anything.

What draws on a picture is a window as those of any other application, with a program of its own, `dewmorph markup <file>`. It comes over the other windows, or beside them without "Open Markup Over Other Windows", in "Screenshots" of the settings. Its bar moves it and its edges resize it: the picture fits in it, and the tools take more rows in a narrow one. A rule of the compositor for `io.github.niiihuel.Dewmorph.Markup` says how it opens. What is behind it is blurred if the compositor does that (`ext-background-effect`), and not seen if it does not. The tool, its colors, how thick its lines are and the letters are there in the next picture as they were left in the last one.

It is as the one of a Mac: a line by hand, arrows, lines, rectangles and ovals, a loupe, texts, a highlighter and signatures, with a color for the lines, another for what is in the shapes, four sizes, and the font, the size and the style of the letters. A line by hand that looks like a shape becomes it, tidy, and a small panel gives the drawing back. A shape is chosen and then drawn with a drag, from one end or corner to the other, and is chosen as it ends, so the next drag moves it. A text comes in the middle, chosen. With no tool, a press chooses what is drawn and a drag moves it; its blue handles make it larger, the colors and the sizes of the bar change it, Delete takes it away, and a press on a chosen text writes it again. With Alt a drag leaves a copy, and yellow lines tell what it is level with. The green handle of a loupe is for how much larger it shows. "Rotate Left" turns the picture with what is on it, to the right with Alt. The crop has a frame with handles, and its own button. A signature is written once with the pointer, and is kept in `~/.local/state/dewmorph/signatures`, which only its user can read. What is there can be copied, opened in another application, or mailed if one does that, without leaving. Ctrl+Z and Ctrl+Shift+Z go back and forth, and "Revert" to the picture alone. "Done", or Return, writes the file with what is drawn, which is also what is pasted from then on; the cross leaves the file as it was, and so does Escape while nothing is drawn.

The first time that the user enters, a greeting written by hand comes before the desktop, over the blurred colors of the wallpaper, and then one thing to choose at a time, each in all of the screen and seen at once: the appearance and the accent color, the wallpaper, the size of everything, only with niri, some known applications, and the keys to begin with. Return goes on and Escape goes back. What cannot be chosen there is not asked, nothing comes chosen, and "Set Up Later" leaves it all as it is. The applications that are chosen are installed together once the desktop is there, with the password asked for once: the island tells how it goes, and a notification when it is done. "Show the Welcome", in "About" of the settings, or `dewmorph welcome`, opens it again.

"System Settings", in the menu of the logo, opens a window as that of macOS 27, with its panes at the side: Wi-Fi, Bluetooth, the network by cable, the VPNs, the battery, General, the light or dark appearance, or each by the time of day, and the accent color, the desktop and the Dock, the screen and the size of all that is on it, what the header shows, the wallpaper, the notifications, the sound, Focus, the lock screen and the keyboard with its keys. In General are what the computer is, the updates, the storage, the applications, the usual ones, the screenshots, the language and what opens with the session. Each page has the places, the sizes and the words of the one of a Mac, without the rows of what there is not here. In the dark the windows have a little of the color of the wallpaper, which "Tint window background with wallpaper color", in "Appearance", takes away. The field over the panes, or Ctrl+F, finds a setting by its name and goes to it, the arrows at the top, or Ctrl+[ and Ctrl+], go back and forward, and Ctrl+W closes the window. What is changed there is seen at once in the shell, and the other way around: what other programs follow is in the settings of GNOME (`org.gnome.desktop.interface`: the appearance, the accent color, the clock and the percentage of the battery), and the rest in `~/.local/state/dewmorph/kept.ini`. The size, in "Displays" and only with niri, is the scale of the screen in use, so all the programs change with it at once, those of others too: from larger text to more space, around the size that a Mac has. It is written in the file of niri that has the screen, with a copy beside it as with the keys. A program that is turned off in the notifications tells only in the notification center. A press on one of the keys waits for others to be typed, which the compositor does not get meanwhile: Escape leaves it as it was and Backspace takes it away. They are written in the file of niri or Hyprland that has them, of which a copy is left beside it the first time (`.before-dewmorph`), unless something else there has the same ones, or niri does not accept the file. The layouts of the keyboard, only with niri, are in a file of their own beside it, `dewmorph.kdl`. It is a program of its own, `dewmorph settings`, with one window at a time, that the compositor puts where it wants: `io.github.niiihuel.Dewmorph.Settings` is its name for a rule.

"Software Update", among them, has the updates of the whole system, as Arch wants them: all, or none. The shell looks for them once a day, with `checkupdates`, and tells of them in a notification and in the menu of the logo; they are installed only when it is asked for, by `dewmorph-update.service`, so they go on if the window is closed and the computer does not sleep meanwhile. It wants 2 GB free in the disk, and some battery or the charger; where Snapper is set up there is a snapshot from before. What it wrote is in `/run/dewmorph-update.log`. The packages of the AUR and of Flatpak are left to their own programs.

The applications are apart from the parts of the system there, and each one opens what it is, the version that it goes to, and what is new in it: what its project wrote of that release in GitHub, with the pictures and the videos that are kept there, and a button that opens its page. It is asked of GitHub only when the page of an update is opened, and nothing is loaded from anywhere else. What GitHub does not have, or a project tells only in its own site, is said so.

"Activity", in the same menu, is the window for what uses the computer. It is laid out as the Activity Monitor of a Mac. The line between two columns is dragged, or moved with the arrows, to give them another width while the window is open. Above there are the resources, the processor, the memory, the energy, the disk and the network, to choose with the pointer or with Ctrl and a number from 1 to 5. At its foot is what is known of the one that is chosen, with a chart of the last two minutes. The list has the programs of the user by what they use of it, from the most, and the title of a column changes the order. The energy has the applications, by what they took in the last twelve hours, or in all of their life when that is longer. The menu with three dots has all of the programs instead, or the applications: then each one has the programs that it started, which the arrow shows, and after them are those that are of none, "Background", of the user, and "System". "Info", or Ctrl+I, tells all that is known of the one that is selected: what it uses, who started it and when, and its file. Delete, "Quit" or the other button of the mouse end the one that is selected, and ask first: "Quit" closes the windows of an application, for it to ask about what is not saved, and "Force Quit" ends all of its programs at once. Those of the system are only seen. The magnifying glass, or Ctrl+F, finds an application or a program by its name. In the list 100% is the whole of one core, so a program can have more, and the memory is without what a program shares with others. A card of NVIDIA that sleeps is not woken to ask it. The network of each application is what goes through its connections of TCP, which the kernel tells to anyone. It is a program of its own, `dewmorph activity`, and `io.github.niiihuel.Dewmorph.Activity` is its name for a rule.

Calls and some videos go through UDP, which only an administrator can see by application, as what the system sends. "Activity" has them too with [nethogs](https://github.com/raboof/nethogs), once it is given the permission:

```sh
sudo pacman -S nethogs
sudo setcap cap_net_admin,cap_net_raw,cap_dac_read_search,cap_sys_ptrace+ep /usr/bin/nethogs
```

From then on any program of the computer can run `nethogs` and see which programs use the network and where they connect to. `sudo setcap -r /usr/bin/nethogs` takes it back, and so does a new version of it, after which the second line is needed again.

`dewmorph-files` is the file manager, laid out as the Finder. The places are at its side, and the files are seen as icons, a list, columns or a gallery, with Ctrl and a number from 1 to 4. The places let through what is behind the window, as in the other programs that have something at their side. Ctrl+T and Ctrl+W open and close a tab and Ctrl+Tab goes to the next one, Space looks at a file without opening it, in a panel of glass that can also turn a picture, write on it and share it, Ctrl+I has what is known of it in a window of its own, with its comments and the program that opens it, Ctrl+F finds in the folder and in those inside, and Ctrl+Z undoes what was done last. At its foot is the path: a press on a folder goes to it, Ctrl+Alt+C copies the path of what is selected, or of the folder without any, Ctrl+L writes another, and Ctrl+Alt+P hides it. Ctrl+Alt+S hides the places, as in the other windows that have something at their side. Files are dragged to a folder, to a place or to another window, and with Ctrl held they are copied. The menu of what is selected turns pictures to the left, which writes the file again, compresses it in a ZIP, and opening an archive (ZIP, tar, 7z, RAR and others) extracts it beside it, asking for its password when it has one.

It is also where the other programs have a file, a folder or the place of a new file chosen, through the portal of the desktop (`dewmorph-files --portal`, which the bus starts). The window is the same one, with the kinds of files and the button that chooses in its bar. The name of a new file is asked in a dialog over its folder, as the window opens, which can be left to go to another folder. Return chooses, or goes into the folder that is selected, Escape leaves it, and it asks before one is written over another. `dewmorph-desktop` sets it for niri in `/etc/xdg-desktop-portal/niri-portals.conf`; elsewhere it is `org.freedesktop.impl.portal.FileChooser=dewmorph;gtk;` under `[preferred]` in `~/.config/xdg-desktop-portal/portals.conf`, with the lines that the desktop had there. Firefox asks the portal once `widget.use-xdg-desktop-portal.file-picker` is 1.

`dewmorph-player` plays a video in a window with nothing else: its controls and its title come with the pointer and leave with it. Space plays and pauses, the arrows go back and forward and change the sound, M silences it and F fills the screen. The screen stays on only while a video moves.

`dewmorph-viewer` has the pictures and the PDF documents, as the Preview of a Mac. The arrows go to the next picture of the folder or to the next page, Ctrl with + and - changes the size, Ctrl+0 is its own size and Ctrl+9 the whole of it, Ctrl+R turns it, Ctrl+B has the thumbnails at the side and Ctrl+I what is known of it. The text of a document is selected with the pointer and copied with Ctrl+C, and Ctrl+F finds a word, with Ctrl+G for the next one. Nothing is written to the files.

`dewmorph-calculator` is the calculator of a Mac: basic, scientific and programmer, with Ctrl and a number from 1 to 3, and Ctrl+Alt+C converts units. The whole expression is seen as it is written, and Ctrl+Alt+S has the calculations of before. It does not convert currencies.

`dewmorph-storage` tells what takes room in the disk, folder by folder, from the largest: in a list, and in a ring that has around each folder what is in it. A press on an arrow of the list or two on the ring go in, and one on the middle goes out, as do Right and Left. What is selected goes to the trash with Delete, and Ctrl+Z brings it back; the room is free once the trash is emptied, which is one of the places at the side with the downloads, the caches and the old packages of pacman, which `paccache` cleans. It measures again with Ctrl+R. In a disk that compresses, or that shares what is copied, as Btrfs does, the files take less than it says, and less is freed.

`dewmorph-editor` writes plain text, as TextEdit without formats. What is written in a file is saved by itself a moment later and when the window closes, in the encoding and with the line endings that it had, and it asks before going over what another program wrote there. A new document asks where to be kept as it closes, and is there again if the program ended without asking. Ctrl+F finds, Ctrl+Alt+F replaces, Ctrl+L goes to a line, and Ctrl with + and - changes the size of the letters. Its name, at the top, has the rest of TextEdit: to duplicate, rename and move the file, capitals, curved quotes and long dashes, and to only read it. What is selected is seen as in the editors of code, as far as the text of each line. Files of up to 8 MB are opened.

All of it can be used with the keyboard. Tab and Shift+Tab go through what is open, the arrows to what is at a side, and Space or Return press it. In a menu of the header, left and right go to the ones beside it, and down goes into it. Delete clears the notification that has the ring. What comes by itself, as the island, the notifications as they arrive and the small picture of a screenshot, does not take the keyboard from the application in use: what they do is in the Control Center, in the notification center and in the folder.

The applications are found as with Spotlight in macOS 26 and 27. A field of glass comes over the middle of the screen, and grows into a list as something is typed: by the name, its words, the name in English, that of the program and its keywords, without regard for capital letters or accents. The rest of the name is written after what is typed, Return opens the one that is selected, and the arrows go to the others. With nothing typed, the arrow down, or the button that appears beside the field when the pointer moves, opens all of them in a grid, with the last ones that were opened over the others. The button with three dots makes a list of it. "Show applications in", in "Desktop & Dock" of the settings, has them over the whole screen instead, in pages that the wheel, the arrows or two fingers turn, as Launchpad did until macOS 26. In both, a press on a kind, as "Creativity", leaves only its own. Escape forgets what was typed, and then closes. "Applications", in the menu of the logo, opens the grid too. What is for a terminal opens in the first one that is installed. A calculation, as "12*4", has its result over the others, and Return copies it.

What was copied is in the same list, with its own key: the last fifty texts, files and pictures, for 8 hours, as in macOS 26, with the icon of the application where each one was, and found by what they say. Return copies one again, to paste it by hand. What was copied last is still there to be pasted after the program that had it closes. All of it is only kept in memory, so it is empty after a restart, and what a password manager marks as a password is not there.

When a program needs an administrator, as `pkexec` or the settings of another application, the password is asked for in the middle of the screen, over anything else that is open. It is polkit that asks and its own helper that checks it: Dewmorph is the agent of the session, once no other program is. It answers for passwords, and for the face when that is set up, and not with a finger or a second factor.

The passwords of gpg are asked for in the same window, with a second field for a new one: `dewmorph pinentry` talks as pinentry does. `dewmorph-desktop` sets it in `/etc/pinentry/preexec`; elsewhere, `packaging/arch/pinentry` goes in `~/.config/pinentry/preexec`. Without the compositor, as in a console, gpg asks as before.

The wallpaper is chosen on the desktop itself, from "Wallpapers" in the menu of the logo: it draws back into a card, with those of `Wallpapers`, in the folder of pictures, and the eight that come with the shell at its sides, over the colors of the one in the middle. The arrows, the wheel, a drag or a press go to another, and to type goes to the one with that name. Return, or a press on the one in the middle, has it grow until it is the desktop, and the windows come back over it; Escape goes back into the desktop as it was. A picture with a video of the same name beside it, as `Sea.jpg` and `Sea.mp4`, moves: in its card, on the lock screen, and on the desktop while it is in view, which stops as soon as an application is in front of it. With Reduce Motion it does not. Until one is chosen Dewmorph draws none, and another program can; from then on it does, on the screen of the header. The choice is in the settings of GNOME (`org.gnome.desktop.background`), and the small pictures of the cards in `~/.cache/dewmorph/wallpapers`.

The lock screen is that of macOS 26: the date and the time on glass over the wallpaper, and at the foot the user. A key or a press asks for the password, and a wrong one shakes the field. It comes over what the screen showed, drawing back to its place, and leaves the same way over the windows as they are then, or only fades with Reduce Motion. It is a program of its own, `dewmorph lock`, so the session stays locked if the header ends, and it starts again if it is what ends. Locked, it fades to black after 30 seconds and the screens are off, until a key or the pointer. After 5 minutes without the user, or the 1, 2 or 10 that are chosen in the settings, the screens only go off, with their light down for the last 10 seconds: the computer is neither locked nor put to sleep. What plays a video keeps them on through Wayland (`idle-inhibit`), and not a program that only asks `org.freedesktop.ScreenSaver`. It is locked, and black, before the computer sleeps too, whoever makes it sleep, and when the last screen goes, as with the lid closed. With more than one screen, the others are black, and it comes and goes at once. The wallpaper is that of the settings of GNOME (`org.gnome.desktop.background`), or colors without one, and the picture of the user that of AccountsService or `~/.face`.

Both can know the user by the face, with an infrared camera and [Biopass](https://github.com/phucvinh57/biopass), which is who recognizes it: `sudo FaceID/install.sh` installs it and sets up the lock screen, and tells how to save a face. The camera looks when the user is back or presses something, never as the screen is locked, and it goes off when the password comes first or the screen is dark. The island shows what comes of it. After five faces that are not the user's only the password is taken, which always is. `sudo FaceID/install.sh admin` has it for the rights of an administrator too, and `undo` leaves all as before. The login screen always asks for the password.

It can be the login screen too, with [greetd](https://git.sr.ht/~kennylevinsen/greetd) and niri: `sudo Greeter/install.sh niri` leaves a copy in `/usr/local/lib/dewmorph` to enter niri, or another session of `/usr/share/wayland-sessions`, as who runs it. It is run again after building or to enter another session. Its wallpaper follows that of the desktop, or the one that the settings keep for the lock screen. When it fails, the login screen of before comes.

The keys are for the compositor to tell, in its configuration, which "Keyboard Shortcuts" in the settings writes too. In Hyprland, the names after `dewmorph:` are all that there are:

```lua
hl.bind("SUPER + SPACE", hl.dsp.event("dewmorph:search"))                -- the field that finds the applications
hl.bind("SUPER + A", hl.dsp.event("dewmorph:applications"))              -- all of them
hl.bind("SUPER + W", hl.dsp.event("dewmorph:wallpapers"))                -- what chooses the wallpaper
hl.bind("SUPER + N", hl.dsp.event("dewmorph:notifications"))             -- the notification center, or away with it
hl.bind("SUPER + S", hl.dsp.event("dewmorph:controls"))                  -- the Control Center, and "edit-controls" to change it
hl.bind("SUPER + I", hl.dsp.event("dewmorph:settings"))                  -- the settings
hl.bind("CTRL + SHIFT + Escape", hl.dsp.event("dewmorph:activity"))      -- what uses the computer
hl.bind("CTRL + F2", hl.dsp.event("dewmorph:menu"))                      -- the first menu of the header
hl.bind("SUPER + SHIFT + 3", hl.dsp.event("dewmorph:screenshot-screen")) -- the whole screen, at once
hl.bind("SUPER + SHIFT + 4", hl.dsp.event("dewmorph:screenshot-part"))   -- a cross that draws a part; the space bar changes it for a window
hl.bind("SUPER + SHIFT + 5", hl.dsp.event("dewmorph:screenshot"))        -- the bar
hl.bind("SUPER + CTRL + Q", hl.dsp.event("dewmorph:lock"))               -- the lock screen
hl.bind("SUPER + V", hl.dsp.event("dewmorph:clipboard"))                 -- what was copied
hl.bind("SUPER + F1", hl.dsp.event("dewmorph:keys"))                      -- the keys of niri's configuration and what they do
hl.bind("SUPER + T", hl.dsp.event("dewmorph:timer"))                     -- the timer of the island
hl.bind("SUPER + SHIFT + E", hl.dsp.event("dewmorph:disk"))                  -- the disk that is plugged in
hl.bind("XF86AudioRaiseVolume", hl.dsp.event("dewmorph:volume-up"), { locked = true, repeating = true })
hl.bind("XF86AudioLowerVolume", hl.dsp.event("dewmorph:volume-down"), { locked = true, repeating = true })
hl.bind("XF86AudioMute", hl.dsp.event("dewmorph:mute"), { locked = true })
hl.bind("XF86AudioMicMute", hl.dsp.event("dewmorph:mute-microphone"), { locked = true })
hl.bind("XF86AudioPlay", hl.dsp.event("dewmorph:play"), { locked = true })  -- or a pause
hl.bind("XF86AudioNext", hl.dsp.event("dewmorph:next"), { locked = true })
hl.bind("XF86AudioPrev", hl.dsp.event("dewmorph:previous"), { locked = true })
hl.bind("XF86MonBrightnessUp", hl.dsp.event("dewmorph:brightness-up"), { locked = true, repeating = true })
hl.bind("XF86MonBrightnessDown", hl.dsp.event("dewmorph:brightness-down"), { locked = true, repeating = true })
```

The others, as niri, run a command with the same names:

```kdl
Mod+Space { spawn "gapplication" "action" "io.github.niiihuel.Dewmorph" "search"; }
XF86AudioMute allow-when-locked=true { spawn "gapplication" "action" "io.github.niiihuel.Dewmorph" "mute"; }
```

In niri each workspace has its own wallpaper, which goes with it. For a single one that stays still behind them all, also in the overview:

```kdl
layout { background-color "transparent"; }
layer-rule {
    match namespace="^dewmorph-wallpaper$"
    place-within-backdrop true
}
```

A program cannot see what is behind its own window, so as a menu opens the shell takes a picture of that part of the screen for the glass to bend (`Source/Windows/ScreenPicture.cpp`). That one stays in memory while there is a menu and goes nowhere else. It needs a compositor with `wlr-screencopy`, as Sway, Hyprland and niri; with others, or when the picture takes more than half a second, the menus are of the system's thick material. What moves behind an open menu does not move in its glass.

## Build and run

It needs Clang or GCC, CMake, Ninja, SDL 3.4, Vulkan, Wayland with `wayland-protocols`, Pango, WirePlumber 0.5, xkbcommon, GLib (GIO), PAM, polkit, librsvg, libcurl 7.85, the libraries of FFmpeg 7.1, and a checkout of Morphglass in `../Morphglass` (or in `-DDEWMORPH_MORPHGLASS=<path>`).

```sh
cmake -G Ninja -S . -B .build/release -DCMAKE_BUILD_TYPE=Release
cmake --build .build/release
.build/release/dewmorph
```

The icons need NetworkManager, BlueZ, UPower and power-profiles-daemon, and the menu of the logo and the light of the screen logind; without one of the first four, what it stands for is not shown. The disks need UDisks. The televisions and speakers of the network need Avahi running. What is pasted needs `wl-clipboard`, the videos of the screen `ffmpeg`, and the choice of a folder for them a portal of the desktop with a file dialog, as that of `dewmorph-files` or `xdg-desktop-portal-gtk`.

The one that is started keeps the shell running, and starts it again a moment later if it falls. To end it, end that one: `pkill -o -x dewmorph`.

Each screen has a shell of its own, which comes and goes with it: the header with the workspaces of that screen, the island, the menus and the wallpaper. What a key asks for opens on the screen in use. The main one also has what there is once: the notifications, the icons of the programs, the passwords of the administrator, the capitals, and what locks the screen or turns it off. It is that of the computer itself, or the first one, and it stays where it is until its screen is gone; then another one takes its place, without the notifications that were kept. A timer and a video of the screen are in the island where they began.

It runs in any compositor with `wlr-layer-shell`, such as niri, Hyprland or Sway, and not in GNOME. It is made for Hyprland, configured in Lua, which tells of the application in use and its window through its sockets; niri and aqua-tide do too, and in others the header does not have its menu. niri does not tell whether a window is maximized or in the full screen, so the menu always offers to do it. The lock screen needs `ext-session-lock` and `ext-idle-notify`, and what was copied `ext-data-control`, which niri, Hyprland and Sway have. The screens are turned off in Hyprland, niri and aqua-tide only. Another program that locks when there is nobody, as `hypridle` or a shell beside this one, has to leave it to this one: whichever comes first locks.

With two graphics cards Lightmorph takes the dedicated one. To draw with the integrated one, name its driver: `VK_DRIVER_FILES=/usr/share/vulkan/icd.d/radeon_icd.json dewmorph`.

## Arch

On Arch Linux and what is made from it, the packages are in [a repository of pacman](https://github.com/Niiihuel/dewmorph-packages), whose updates come with those of the system:

```sh
curl -fsSLO https://github.com/Niiihuel/dewmorph-packages/releases/download/x86_64/install.sh
sudo bash install.sh dewmorph-desktop
```

With `dewmorph-desktop` it installs `dewmorph-niri` too, the niri that the shell needs for its glass to be live and for its windows to go into the Dock. Who has Dewmorph with the niri of Arch changes it with `sudo pacman -S dewmorph-niri`, and enters the session again.

`cd packaging/arch && makepkg -si` builds and installs them from here: `dewmorph`, the shell alone; `dewmorph-files`, the file manager (`xdg-mime default io.github.niiihuel.Dewmorph.Files.desktop inode/directory` makes it the one that opens folders); `dewmorph-player` and `dewmorph-viewer`, for the videos and for the pictures and documents, which are made the usual ones in the same way; `dewmorph-calculator` and `dewmorph-editor`, the calculator and the editor of text; `dewmorph-storage`, what takes room in the disk; `dewmorph-greeter` and `dewmorph-faceid`, the login screen and the face, which `sudo dewmorph-greeter niri` and `sudo dewmorph-faceid` set up; `dewmorph-boot`, which keeps the splash of Plymouth on the screen until that login screen is over it, without the text console in between; and `dewmorph-desktop`, with niri, kitty and Neovim, and a clean configuration of niri in `/usr/share/dewmorph/niri.kdl`. `cd packaging/arch/niri && makepkg -si` puts `dewmorph-niri` in the place of niri: the same one with the light of glass on the edge of its windows, which it draws where the border and the focus ring are off and the window is clipped to its corners, and with windows that can be minimized, which pour into their place in the Dock. It also puts a bar over the windows that draw none.

In `dewmorph-niri` the glass of the shell follows what moves behind it, through a protocol of its own (`Protocols/dewmorph-backdrop-v1.xml`) that gives a panel what is beneath it and nothing of itself. In the other compositors it keeps the picture that it had when it came. "Liquid Glass", in "Appearance" of the settings, is the slider of macOS 27: from clear to tinted, for all the glass of the shell and of its programs at once. Under it are the space between the windows and the radius of their corners, which are written in `dewmorph-windows.kdl`, beside the configuration of niri, and named at its end.

`dewmorph-desktop` also gives the lights of the windows of Dewmorph to the programs of GTK that draw their own bar. Those of GTK 3 have them from the themes `Dewmorph` and `Dewmorph-dark`, which are `adw-gtk3` with the lights, and the theme and the side of the lights are only what niri starts with: who had chosen others keeps them until `gsettings set org.gnome.desktop.interface gtk-theme Dewmorph` and `gsettings set org.gnome.desktop.wm.preferences button-layout close,minimize,maximize:`. Those of GTK 4 read `~/.config/gtk-4.0/gtk.css`, which the shell writes as it starts, unless there is one without its first line. The ones of Flatpak see it after `flatpak override --user --filesystem=xdg-config/gtk-4.0:ro`. A program that leaves its bar to the compositor, as kitty, those of Qt and most of those of X11, has it from `dewmorph-niri`, with the same lights and its title, where niri has `prefer-no-csd`. The bar is of glass: what is behind it is seen, blurred, and it is dark or light as that is. Only the color of the lights tells which window is in use. `title-bar-height` in `layout` is its height, 28 unless it says another and none with 0, and `window-rule { match app-id="^kitty$"; title-bar false; }` takes it from a program. With the niri of the repositories, which does not know these two options, it has none.

`packaging/repository/build.sh`, and `packaging/repository/build.sh niri` for `dewmorph-niri`, make the packages of what is committed without the traces of the computer where it runs, and `packaging/repository/publish.sh <folder>` makes a repository of pacman with them, signed with the key `DEWMORPH_KEY`, and `--upload` publishes it as a release of GitHub. What is new in a version, for "Software Update" to show it, is in `packaging/notes/<version>/notes.md`, with its pictures and videos beside it and what is in Spanish after a line with `<!-- es -->`: it is published with the packages, as a release of this repository. The `install.sh` that it leaves there adds it to a computer, whose updates bring those of Dewmorph from then on.

## Tests

```sh
cmake --build .build/release --target DewmorphTests && ctest --test-dir .build/release -R Dewmorph
Tests/headless.sh .build/bar.png 3024 600 2    # pictures of the bar in a compositor without a screen, with a sound, a player, windows, a battery and radios of its own
```

## Layout

| Path | What |
| --- | --- |
| `Source/Windows` | The panels of the desktop, over the layer shell, the window of the lock screen, and what the compositor tells of the windows |
| `Source/Bar` | The header |
| `Source/Island` | The island and what it shows |
| `Source/Audio` | The volume of the output and of each application, and who uses a microphone, through WirePlumber, and the receivers of the network, through Avahi |
| `Source/Media` | What plays in any application, through MPRIS, and its artwork |
| `Source/Status` | What is at both ends of the header, and what their menus have |
| `Source/Menus` | What a menu shows in its popover, with the kit's list |
| `Source/Clipboard` | What is copied in any program, through `ext-data-control` |
| `Source/Authorization` | The password of an administrator, as the agent of polkit, and those of gpg, as a pinentry |
| `Source/Tray` | The icons that programs add and their menus, through StatusNotifierItem and dbusmenu |
| `Source/Plugins` | Out-of-process declarative plugin runtime, NDJSON parser, and native Morphglass header renderer ([guide](Documentation/Plugins.md)) |
| `Plugins` | Bundled out-of-process plugins, starting with `system-stats` (CPU, memory, GPU, network and temperature) |
| `Source/Battery` | The battery and the energy modes, through UPower and power-profiles-daemon |
| `Source/Lock` | The lock screen, which is the login screen too, and who tells whether it is the password: PAM, or greetd |
| `FaceID` | The installer of what knows the user by the face |
| `Greeter` | What greetd runs for the login screen, and its installer |
| `Source/Session` | To sleep, restart, shut down, lock and log out, through logind |
| `Source/Network` | The Wi-Fi, through NetworkManager |
| `Source/Bluetooth` | The devices that are paired and those that are near, through BlueZ, and their pictures |
| `Source/Calls` | The calls, by their sound and by their notifications |
| `Source/Drives` | The disks that are plugged in, through UDisks |
| `Source/ControlCenter` | The controls of the Control Center, and where each of them and of the icons is |
| `Source/Display` | The light of the screen, from the kernel and through logind, its colors at night, and whether the user is there |
| `Source/Appearance` | Whether the desktop is dark, its accent color, its clock and its theme of icons, from its settings |
| `Source/Settings` | The window of the settings, and what it shares with the shell |
| `Source/Updates` | The updates of the system, through `checkupdates` and a unit of systemd, and what is new in them, from GitHub |
| `Source/Privacy` | Who has a camera open, from the kernel |
| `Source/Screenshots` | The pictures and the videos of the screen: what chooses them, keeps them and shows them small at the corner |
| `Source/Services` | The threads where the services listen, D-Bus, and what is kept from one time to the next |
| `Source/Applications` | The installed applications: their icons and names, what they are for, how they are found, and opening them |
| `Source/Launcher` | The field that finds the applications, and all of them |
| `Source/Welcome` | What is seen the first time that the user enters, and the applications that it offers |
| `Devices` | The drawings of the devices that the island shows |
| `Wallpapers` | Those that come with the shell, under CC0, and who made each |
| `Source/Wallpaper` | The wallpapers of the user, what chooses one, and what draws it on the desktop |
| `Source/Files` | The file manager, through GIO, and the archives, through libarchive |
| `Source/Calculator` | The calculator, its units, and the calculations of the launcher |
| `Source/Storage` | What takes room in the disk: the measure of it, its ring and its list |
| `Source/Editor` | The editor of plain text |
| `Source/Player` | The window of a video |
| `Source/Viewer` | The pictures, through glycin, and the PDF documents, through Poppler |
| `Source/Images` | Pictures from files and from memory |
| `Documentation/Images` | The pictures of this page |
| `Documentation/Plugins.md` | Plugin manifest, wire protocol, and Arch packaging guide |
| `Protocols` | Wayland protocols that `wayland-protocols` does not bring |

What any application could use goes in Morphglass; what only a desktop needs goes here. [Noctalia](https://github.com/noctalia-dev/noctalia) (MIT) is the reference for how a shell is put together, and how `Source/Audio`, `Source/Media`, `Source/Network`, `Source/Bluetooth` and `Source/Battery` talk to the system comes from it.

## Contributing

Bug reports, fixes, plugins and trials in other compositors are welcome, in English or Spanish. So are AI tools, as long as a person understands the work, says that they were used and answers for it. Read [CONTRIBUTING.md](CONTRIBUTING.md) ([en español](CONTRIBUTING.es.md)) before opening a pull request.

## Support

If Dewmorph is useful to you, a star helps others find it, and [a sponsorship](https://github.com/sponsors/Niiihuel) helps me keep working on it.

## License

[MIT](LICENSE). `dewmorph-viewer` is linked with Poppler, so that program, once built, is under the GPL; the others have nothing of it. Hyprland and its logo are trademarks of Hyprland Development, which has nothing to do with this project: the header shows the logo to tell which compositor it runs in, under [its policy](https://hypr.land/trademark-usage). What comes from Noctalia is under [its own MIT license](Licenses/Noctalia.txt), and so are how a shape is recognized, from [Neat](https://github.com/monsefknk/Neat) ([license](Licenses/Neat.txt)), and how the width of a signature follows the hand, from [Signature Pad](https://github.com/szimek/signature_pad) ([license](Licenses/SignaturePad.txt)). The receivers of the calls are from [Phosphor](https://github.com/phosphor-icons/core) ([license](Licenses/Phosphor.txt)).
