# Dewmorph Plugins (API v1)

Dewmorph uses an **out-of-process, declarative plugin architecture** inspired by SketchyBar and Waybar.
Plugins run as separate executables (C++, Rust, Python, Bash, etc.) and send single-line JSON (NDJSON) describing what to display. Dewmorph renders every segment and Liquid Glass popover natively with Morphglass.

This gives a rolling-release distro two major benefits:
- **Zero ABI breakage**: plugins never link against Morphglass or Lightmorph internals.
- **Fault isolation**: a crashing plugin is restarted with backoff (up to 5 fast crashes) without taking down the bar.

## Search Paths

Directories are searched in priority order (first match for a given `id` wins):

1. `$XDG_DATA_HOME/dewmorph/plugins` (default `~/.local/share/dewmorph/plugins`)
2. `/usr/local/share/dewmorph/plugins`
3. `/usr/lib/dewmorph/plugins` (recommended target for `pacman` packages)
4. `<dewmorph-exe-dir>/plugins` (development build tree)

Set `DEWMORPH_PLUGINS_DIR=/path/a:/path/b` to override the search path list.

Each plugin lives in its own subdirectory containing a `plugin.json` manifest:

```
/usr/lib/dewmorph/plugins/system-stats/
├── plugin.json
└── dewmorph-plugin-stats
```

## Manifest (`plugin.json`)

```json
{
  "apiVersion": 1,
  "id": "system-stats",
  "name": "System Monitor",
  "description": "CPU, memory, GPU, network speed and temperature in the menu bar",
  "version": "1.0.0",
  "author": "Dewmorph",
  "symbol": "cpu",
  "color": "blue",
  "exec": "dewmorph-plugin-stats",
  "mode": "stream",
  "intervalMs": 1000,
  "enabledByDefault": true
}
```

| Field | Required | Notes |
| --- | --- | --- |
| `apiVersion` | Yes | Must be `1`. |
| `id` | Yes | Unique ID matching `[a-z0-9._-]+` (max 64 chars). |
| `name` | Yes | Display name in Settings and accessibility labels. |
| `exec` | Yes | Relative executable inside the plugin dir (no `..` escape) or command in `PATH`. |
| `mode` | No | `"stream"` (default, long-lived NDJSON over stdio) or `"poll"` (spawned every `intervalMs`). |
| `intervalMs` | No | Poll interval in ms, clamped to `[250, 3600000]`. Default `2000`. |
| `symbol` | No | Morphglass system symbol name for Settings. Default `"cube"`. |
| `icon` | No | A picture of its folder (`.svg`, `.png`) for Settings, in place of `symbol`. |
| `color` | No | Settings tile color tone. Default `"blue"`. |
| `enabledByDefault` | No | Default `true`. Users can toggle plugins in Settings → Plugins or drag them out in Edit Controls. |
| `widgets` | No | The widgets that it offers for the desktop and the notification center (see [Widgets](#widgets)). |
| `settings` | No | What the user can choose in the page of the plugin in Settings (see below). |

### Settings

Each plugin has its own page in Settings → Plugins. Dewmorph draws there what `settings` lists, keeps what the user chooses in `kept.ini`, and tells the plugin.

```json
"settings": [
  { "kind": "switch", "id": "cpu", "title": "Show processor", "default": true },
  { "kind": "popup", "id": "interval", "title": "Update every", "default": "1",
    "options": [{ "value": "1", "title": "1 second" }, { "value": "5", "title": "5 seconds" }] }
]
```

- `id` follows the rules of the plugin's `id`, and is unique in the plugin. At most 1024 settings, counting those of its pages; those that are not valid are skipped.
- `detail` (optional) is a line of text under the title.
- The value of a `switch` is `"on"` or `"off"`; that of a `popup` is the `value` of one of its options.
- A **stream** plugin gets `{"event":"setting","id":"cpu","value":"off"}` on `stdin`, when it starts (only for what the user has changed) and on each change.
- A **poll** plugin has every setting in its environment on each run, such as `DEWMORPH_SETTING_CPU=off` (capitals, with `-` and `.` as `_`), and runs at once with `DEWMORPH_EVENT=setting` on each change.
- `{"kind": "title", "id", "title"}` begins a group, and `{"kind": "page", "id", "title", "image", "settings": […]}` is a row that opens a page with settings of its own. A page that begins with a `switch` says in its row whether it is on, and those that are on go first.
- `{"kind": "button", "id", "title"}` and `{"kind": "secret", "id", "title"}` are not kept. Dewmorph runs `<exec> --setting <id>`, with what was written in a secret on `stdin`, and shows the first line that it prints; another exit code than 0 is a failure. Keep a key where its program does, never in an update.
- A plugin whose own menu changes its settings too sends them in its update, as `"settings": {"cpu": "off"}`, and the page shows them.

### Installing

Settings → Plugins → *Install Plugin…* takes an archive (`.zip`, `.tar.gz`, `.tar.xz`, `.tar.zst`, `.7z`) with the folder of the plugin, or with what is in it. It asks before it installs it in `~/.local/share/dewmorph/plugins/<id>`, since a plugin is a program with all the permissions of the user. Those installed there can be removed in their page, and go to the trash.

## Wire Protocol (NDJSON)

Each line written to `stdout` must be a valid JSON object (max 256 KB):

```json
{
  "visible": true,
  "accessibility": "CPU 19%, Memory 65%",
  "segments": [
    { "kind": "stacked", "label": "CPU", "value": "19%", "tone": "default", "minWidth": 28 },
    { "kind": "stacked", "label": "MEM", "value": "65%", "tone": "default", "minWidth": 30 },
    { "kind": "stacked", "label": "GPU", "value": "96%", "tone": "red", "minWidth": 28 },
    { "kind": "pair", "top": "↑155 kB/s", "bottom": "↓3.4 MB/s", "minWidth": 62 },
    { "kind": "stacked", "label": "TEMP", "value": "75°", "tone": "default", "minWidth": 28 }
  ],
  "menu": [
    {
      "title": "",
      "rows": [
        { "kind": "title", "id": "title", "title": "System Monitor", "value": "2h 14m" },
        { "kind": "property", "id": "cpu", "title": "Processor", "value": "19% (16 cores)" }
      ]
    },
    {
      "title": "",
      "rows": [
        { "kind": "choice", "id": "open-activity", "title": "Open Activity Monitor", "icon": "chart.bar.fill", "shellAction": "activity" }
      ]
    }
  ]
}
```

### Segment Kinds

- **`stacked`**: uppercase label above a bold value (`label`, `value`, `labelTone`, `tone`, `minWidth`).
- **`pair`**: two compact lines (`top`, `bottom`, `topTone`, `bottomTone`, `tone`, `minWidth`).
- **`text`**: single label (`value`, `tone`, `size`, `minWidth`).
- **`symbol`**: Morphglass system symbol (`name`, `tone`, `size`, `minWidth`).
- **`image`**: an SVG in the line (`svg`, `tone`, `size` 18, `minWidth`), drawn in one color as a symbol.
- **`meter`**: compact rounded progress pill (`progress` in `0..1`, `tone`, `minWidth`).

### Widgets

A plugin can offer widgets in the gallery (right click on the desktop → *Edit Widgets…*), beside those of Dewmorph. As in WidgetKit, the manifest says which ones there are and in which sizes, and the plugin says what is in them. Dewmorph draws it with the components of Morphglass, in light and dark, and in white when the widget steps back behind a window.

```json
"widgets": [
  { "id": "now", "name": "Weather", "description": "The weather of today.",
    "families": ["small", "medium"], "shellAction": "activity" }
]
```

| Field | Notes |
| --- | --- |
| `id` | As the `id` of a plugin, and unique in it. At most 16 widgets. |
| `name`, `description` | What the gallery says of it. |
| `families` | `small` (164 × 164 points), `medium` (344 × 164), `large` (344 × 344), `extraLarge` (704 × 344). Default `small`. |
| `background` | `"glass"` for one of Liquid Glass. Otherwise white or black, or what its content says. The user can have all of glass in Settings → Desktop & Dock. |
| `shellAction` | What a press of the widget does in Dewmorph. The plugin gets `{"event":"action","id":"widget","value":"<widget-id>"}` too. |

What is in them goes in any update, alone or with `segments` and `menu`. A plugin that has only widgets needs neither. Each size has its own, or one is for all:

```json
{"widgets": {"now": {
  "small": {"kind": "column", "background": ["#3A4A72", "#8A6A86"], "children": [
    {"kind": "text", "value": "Buenos Aires", "weight": "semibold", "tone": "#FFFFFF"},
    {"kind": "text", "value": "24°", "size": 42, "weight": "light", "tone": "#FFFFFF"},
    {"kind": "spacer"},
    {"kind": "symbol", "name": "sun.max.fill", "tone": "yellow"}]},
  "medium": {"kind": "chart", "style": "area", "values": [18, 21, 24, 23, 19]}
}}}
```

It changes in place each time that the plugin sends it, without blinking. The content keeps 18 points from the edges, as on a Mac; `background` is a tone, or two from top to bottom, and only that of the outermost part counts.

| `kind` | What it has |
| --- | --- |
| `column`, `row` | `children`, `spacing` (6), `align` (`leading`, `center`, `trailing`, `fill`, and `baseline` in a row), `distribution` (`fill`, `equal`, `spread`). |
| `layers` | `children`, each over the one before. |
| `text` | `value`, `size` (13), `weight` (`light` … `bold`), `tone`, `align`, `lines` (1, where it shrinks to fit; 0 for as many as it takes). |
| `symbol` | `name` of a symbol of Morphglass, `size`, `weight`, `tone`. |
| `image` | `file` in the folder of the plugin, or `svg` with the drawing itself; with a `tone` it has one color, `fit` (`fit`, `fill`), `radius`. Give it a `width` or a `height`. |
| `ring`, `bar` | `value` from 0 to 1, `tone`. A bar can have `marks`: `[{"value": 0.5, "width": 2, "tone": "red"}]`. A ring has a `text` or a `symbol` in its middle. |
| `chart` | `values` (up to 240), `style` (`line`, `area`, `bars`), `min`, `max`, `tone`. |
| `button` | `id`, `title`, `icon`, `value`, `prominent`, `tone`, `shellAction`. A press is an `action` event, as that of a row of the menu. |
| `divider`, `spacer` | |

Any part but the outermost can have `background`, `radius` and `padding`, and `press` with a `pressValue`, which make it a button that sends an `action` event.

All take `width`, `height`, `grow` (whether it takes the room that is left) and `accessibility` (what a screen reader says). At most 200 parts, 12 levels deep; what is not known is skipped.

### Color Tones

Named tones automatically adapt to light/dark wallpaper ink:
`default`, `muted`, `accent`, `green`, `yellow`, `orange`, `red`, `blue`, `cyan`, `purple`, `pink`.
You may also pass an explicit `#RRGGBB` hex color.

### Popover Menu Rows (API v1.1)

Supported `kind` values:
- **`title`**: bold section header (`title`, `value`, `detail`). With `on` it has a switch at its right.
- **`view`**: `content` with the parts of the [widgets](#widgets), 280 points wide and as tall as they are.
- **`property`**: label/value metric row (`title`, `value`).
- **`choice`**: clickable command row (`title`, `icon`, `shellAction`, `closesMenu` defaults to `true`). With `symbol` and `on` it has a circle that is filled while it is on, as in the menus of a Mac.
- **`switch`**: native toggle (`title`, `icon`, `on`, `enabled`, `tint`, keeps popover open by default and sends `value: "on"|"off"`).
- **`button`**: accent-colored action row (`title`, `closesMenu` defaults to `true`).
- **`note`**: secondary explanatory text (`title`, optional `tint` for warnings).
- **`header`**: compact header with `title`, `detail` subtitle, and capsule button (`buttonId`, `buttonTitle`, `buttonIcon`, `buttonProminent`, `buttonEnabled`, `tint`).
- **`segmented`**: capsule `SegmentedControl` (`options`, `selected`, sends chosen option string as `value`).
- **`popup`**: trailing popup selector (`title`, `value`, `options`, sends chosen option string as `value`).
- **`footer`**: split footer with left button (`id`, `title`, `icon`) and right button (`secondaryId`, `secondaryTitle`, `secondaryClosesMenu`, `shellAction`).

Special `shellAction` values:
- Any Dewmorph action name (`"activity"`, `"settings"`, `"search"`, etc.) closes the popover and runs that action.
- `"plugin-settings"` opens the page of the plugin in Settings.
- `"disable-plugin"` closes the popover, sends the row's action event so the plugin can clean up, and disables the plugin in `kept.ini`.

### Events (Host → Plugin)

- **Stream mode**: single-line JSON on `stdin`:
  - `{"event":"click"}` (when plugin has no `menu`)
  - `{"event":"action","id":"<row-id>","value":"<optional-value>"}`
  - `{"event":"popover","open":true|false}`
  - `{"event":"setting","id":"<setting-id>","value":"<value>"}`
  - `DEWMORPH_LANGUAGE` in its environment is the language of the user, for the texts that it puts in views; those of rows and settings are translated by Dewmorph when it knows them.
  - Exiting when `stdin` reaches EOF ensures no orphan processes remain.
- **Poll mode**: spawned with env vars:
  - `DEWMORPH_EVENT=tick|click|action|popover|setting`
  - `DEWMORPH_ACTION=<row-id>` (when `action`)
  - `DEWMORPH_VALUE=<optional-value>` (when `action` carries a value)
  - `DEWMORPH_POPOVER=1|0` (when `popover`)
  - `DEWMORPH_SETTING_<ID>=<value>` (always, one for each of its settings)

## Bundled Plugins

- **`system-stats`** (`Plugins/SystemStats/`): compact `CPU`, `MEM`, `GPU`, `↑/↓`, `TEMP` indicator with Liquid Glass popover, two widgets and *Open Activity Monitor*.
- **`awake`** (`Plugins/Awake/`): keeps your computer awake (including closed-lid sessions) via rootless **`systemd-logind` `Inhibit` FDs** with battery cutoff protection, optional backlight dimming via `SetBrightness`, its options in Settings, and the **`dewmorph-awake`** JSON CLI (`status`, `preflight`, `start`, `ensure`, `duration`, `display`, `config`, `stop`, `schema`).
- **`codexbar`** (`Plugins/CodexBar/`): [CodexBar](https://github.com/steipete/CodexBar), by Peter Steinberger (MIT), with its icons and design: what is left of each AI provider, its pace, cost and incidents. It asks the official `codexbar` program for Linux, which it installs on request after checking its SHA-256. Off until the user turns it on. `update.py` takes the providers of another version.

## Minimal Python Example (`poll` mode)

```python
#!/usr/bin/env python3
import json, time

print(json.dumps({
    "visible": True,
    "segments": [
        {"kind": "stacked", "label": "UTC", "value": time.strftime("%H:%M", time.gmtime()), "minWidth": 36}
    ],
    "menu": [
        {"title": "", "rows": [{"kind": "title", "id": "t", "title": "UTC Clock"}]}
    ]
}))
```

## Arch Linux `PKGBUILD` Template

```sh
pkgname=dewmorph-plugin-example
pkgver=1.0.0
pkgrel=1
arch=(x86_64)
depends=(dewmorph)

package() {
    install -Dm644 plugin.json "$pkgdir/usr/lib/dewmorph/plugins/example/plugin.json"
    install -Dm755 example "$pkgdir/usr/lib/dewmorph/plugins/example/example"
}
```
