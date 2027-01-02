#!/usr/bin/env python3
"""CodexBar in the menu bar of Dewmorph: what is left of each AI provider, and when it comes back.

The design, the icons and the engine are those of CodexBar, by Peter Steinberger (MIT, see LICENSE). The engine
is its official command line program for Linux, which reads the accounts and is asked for JSON.
"""

import bisect
import datetime as dt
import hashlib
import json
import math
import os
import pathlib
import queue
import shutil
import subprocess
import sys
import tarfile
import tempfile
import threading
import time
import urllib.request

HERE = pathlib.Path(__file__).resolve().parent
VERSION = "0.88.3"
ARCHIVES = {
    "x86_64": "205e70ab77d5709ab88fe9ed120bc2f2948dbb0651cc18cde113704ff752856c",
}
SITE = "https://github.com/steipete/CodexBar"
DATA = pathlib.Path(os.environ.get("XDG_DATA_HOME") or pathlib.Path.home() / ".local/share") / "dewmorph/codexbar"
CONFIG = pathlib.Path(
    os.environ.get("CODEXBAR_CONFIG")
    or pathlib.Path(os.environ.get("XDG_CONFIG_HOME") or pathlib.Path.home() / ".config") / "codexbar/config.json"
)
PROVIDERS = json.loads((HERE / "providers.json").read_text())
SIGN_IN = {"codex": "codex login", "claude": "claude /login", "gemini": "gemini"}
WIDTH = 280
TABS = 6
RANGES = (7, 30, 90)
ICON = 36
GRAY = "#8E8E93"

SPANISH = {
    "Updated just now": "Actualizado ahora mismo", "Updated {}m ago": "Actualizado hace {} min",
    "Updated {}h ago": "Actualizado hace {} h", "Refreshing…": "Actualizando…", "Resets in {}": "Se restablece en {}",
    "Resets {}": "Se restablece {}", "Resets now": "Se restablece ahora", "{}% in deficit": "{}% de déficit",
    "{}% in reserve": "{}% de reserva", "On pace": "Al ritmo previsto", "Lasts until reset": "Dura hasta el restablecimiento",
    "Runs out in {}": "Se agota en {}", "{}% used": "{}% usado", "{}% left": "{}% restante", "Overview": "Resumen",
    "Cost": "Costo", "Today": "Hoy", "Last {} days": "Últimos {} días", "Session": "Sesión", "Weekly": "Semanal",
    "Monthly": "Mensual", "Credits": "Créditos", "{} left": "{} restantes", "Extra usage": "Uso adicional",
    "This month": "Este mes", "Usage breakdown": "Desglose de uso", "tokens": "tokens", "Hidden": "Oculto",
    "No providers are on. Choose them in Settings.": "No hay proveedores activados. Elegilos en Ajustes.",
    "{} session is used up": "Se agotó la sesión de {}", "{} session is back": "Volvió la sesión de {}",
    "It comes back in {}.": "Vuelve en {}.", "There is room again.": "Ya hay lugar otra vez.",
    "{}: {}% left": "{}: queda {}%", "{} was reset": "Se restableció {}", "{} may run out": "{} se puede agotar",
    "At this pace it runs out in {}.": "A este ritmo se agota en {}.",
    "Usage & Spend": "Uso y gasto", "Estimated spend": "Gasto estimado", "Sources": "Fuentes", "Models": "Modelos",
    "Token activity": "Actividad de tokens", "in the last year": "en el último año",
    "No usage yet": "Todavía no hay uso", "{} only": "Solo {}", "{} days": "{} días",
}
IS_SPANISH = os.environ.get("DEWMORPH_LANGUAGE", "en").startswith("es")


def say(words, *values):
    return (SPANISH.get(words, words) if IS_SPANISH else words).format(*values)


# ---- The engine

def engine():
    for each in (os.environ.get("CODEXBAR_CLI"), shutil.which("codexbar"), str(DATA / "codexbar")):
        if each and os.access(each, os.X_OK):
            return each
    return None


def ask(*words, text=None, timeout=100):
    """Its answer, which it writes also when some provider fails."""
    program = engine()
    if not program:
        raise FileNotFoundError("codexbar")
    return subprocess.run([program, *words], input=text, capture_output=True, text=True, timeout=timeout)


def ask_json(*words):
    try:
        return json.loads(ask(*words).stdout or "[]")
    except (OSError, ValueError, subprocess.SubprocessError):
        return None


def install():
    """Only the version that this was written for, and only if it is the one that was published."""
    wanted = ARCHIVES.get(os.uname().machine)
    if not wanted:
        raise RuntimeError("There is no engine for this kind of computer")
    DATA.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(dir=DATA.parent, prefix=".codexbar-") as folder:
        archive = pathlib.Path(folder) / "engine.tar.gz"
        name = f"CodexBarCLI-v{VERSION}-linux-{os.uname().machine}.tar.gz"
        with urllib.request.urlopen(f"{SITE}/releases/download/v{VERSION}/{name}", timeout=60) as source:
            with archive.open("wb") as file:
                shutil.copyfileobj(source, file)
        with archive.open("rb") as file:
            if hashlib.file_digest(file, "sha256").hexdigest() != wanted:
                raise RuntimeError("What was downloaded is not the engine")
        new = pathlib.Path(folder) / "new"
        with tarfile.open(archive) as files:
            files.extractall(new, filter="data")
        if DATA.exists():
            DATA.rename(pathlib.Path(folder) / "old")
        new.rename(DATA)


# ---- What the numbers say

def moment(text):
    try:
        return dt.datetime.fromisoformat(text.replace("Z", "+00:00"))
    except (AttributeError, ValueError):
        return None


def span(seconds):
    minutes = max(1, math.ceil(seconds / 60))
    days, hours, minutes = minutes // 1440, minutes // 60 % 24, minutes % 60
    if days:
        return f"{days}d {hours}h" if hours else f"{days}d"
    if hours:
        return f"{hours}h {minutes}m" if minutes else f"{hours}h"
    return f"{minutes}m"


def money(value, code="USD"):
    return f"${value:,.2f}" if code == "USD" else f"{value:,.2f} {code}"


def short(count):
    for size, name in ((1e9, "B"), (1e6, "M"), (1e3, "K")):
        if count >= size:
            value = count / size
            return f"{value:.1f}{name}" if value < 10 else f"{value:.0f}{name}"
    return str(int(count))


def windows(entry):
    """The quotas of a provider, in order: how it is called, the window and its pace."""
    usage = entry.get("usage") or {}
    labels = entry.get("rateWindowLabels") or {}
    paces = entry.get("pace") or {}
    usual = {"primary": "Session", "secondary": "Weekly", "tertiary": "Monthly"}
    found = []
    for key, name in usual.items():
        window = usage.get(key)
        if window and window.get("usedPercent") is not None:
            found.append((key, labels.get(key) or name, window, paces.get(key)))
    for extra in usage.get("extraRateWindows") or []:
        window = extra.get("window") or {}
        if window.get("usedPercent") is not None:
            title = extra.get("title") or ""
            model = title.removesuffix(" only")
            found.append((extra.get("id") or title, say("{} only", model) if model != title else title, window, None))
    return found


def remaining(entry, key):
    window = ((entry or {}).get("usage") or {}).get(key) or {}
    used = window.get("usedPercent")
    return None if used is None else max(0.0, min(100.0, 100 - used))


def least(entry):
    """What is left of the quota that is nearest to its end."""
    left = [100 - window["usedPercent"] for _, _, window, _ in windows(entry)]
    return min(left) if left else 101


# ---- The icon of the menu bar: IconRenderer.swift, in its 36 pixels, with zero at the bottom

def meter_icon(primary, weekly, look=(), reserves=False, credits=None, stale=False, issue=None):
    body, holes = [], []
    level = 0.55 if stale else 1

    def rect(x, y, w, h, radius=0, opacity=1, extra=""):
        return f"<rect x='{x:g}' y='{ICON - y - h:g}' width='{w:g}' height='{h:g}' rx='{radius:g}' fill-opacity='{opacity:g}' {extra}/>"

    def star(x, y, points, radius, inner):
        path = []
        for index in range(2 * points):
            angle = index * math.pi / points - math.pi / 2
            far = radius if index % 2 == 0 else radius * inner
            path.append(f"{x + math.cos(angle) * far:.2f},{ICON - y - math.sin(angle) * far:.2f}")
        return f"<polygon points='{' '.join(path)}'/>"

    def bar(y, h, left, alpha=1.0, look=()):
        x, w = 3, 30
        radius = 0 if "notches" in look else 3 if "warp" in look else h / 2
        middle, center = x + w // 2, y + h // 2
        full = level * alpha
        body.append(rect(x, y, w, h, radius, (0.18 if stale else 0.28) * alpha))
        body.append(
            rect(x + 1, y + 1, w - 2, h - 2, max(0, radius - 1), 0,
                 f"stroke='#000' stroke-width='2' stroke-opacity='{(0.28 if stale else 0.44) * alpha:g}'"))
        if left is not None:
            width = round(w * max(0, min(left / 100, 1)))
            clip = f"c{y}"
            body.append(f"<clipPath id='{clip}'>{rect(x, y, w, h, radius)}</clipPath>")
            body.append(rect(x, y, width, h, 0, full, f"clip-path='url(#{clip})'"))
        if "face" in look:
            holes.extend(rect(middle + side - 2, center - 2, 4, 4) for side in (-7, 7))
            body.append(rect(middle - 9, y + h - 4, 18, 4, 0, full))
        if "notches" in look:
            body.extend(rect(side, y + 3, 3, max(0, h - 6), 0, full) for side in (x - 3, x + w))
            body.extend(rect(x + w // 5 * (leg + 1) - 1, y - 3, 2, 3, 0, full) for leg in range(4))
            holes.extend(rect(middle + side - 1, y + h - 7, 2, 5) for side in (-6, 6))
        if "gemini" in look:
            holes.extend(star(middle + side, center, 4, 8, 0.25) for side in (-8, 8))
            top, low = ICON - y - h, ICON - y
            line = ICON - center
            body.append(
                f"<path fill-opacity='{full:g}' d='M{middle - 2} {top}l2 -4l2 4zM{middle - 2} {low}l2 4l2 -4z"
                f"M{x} {line - 1}l-3 1l3 1zM{x + w} {line - 1}l3 1l-3 1z'/>")
        if "antigravity" in look:
            body.append(f"<circle cx='{x + w + 1.5}' cy='{ICON - (y + h - 2)}' r='1.5'/>")
        if "factory" in look:
            holes.extend(star(middle + side, center, 8, 6, 0.3) for side in (-8, 8))
            body.extend(rect(middle + side - 1, at, 3, 2, 0, full) for at in (y + h, y - 2) for side in (-5, 5))
        if "warp" in look:
            holes.extend(
                f"<ellipse cx='{middle + side}' cy='{ICON - center}' rx='2.5' ry='4' "
                f"transform='rotate({turn} {middle + side} {ICON - center})'/>" for side, turn in ((-7, -60), (7, 60)))
        if "grok" in look:
            body.extend(rect(middle + side - 2, y + h, 4, 3, 0, full) for side in (-8, 8))
            holes.append(rect(middle - 7, center - 1, 14, 3, 1.5))

    has_weekly = (weekly or 0) > 0
    single = not reserves and "warp" not in look
    alone = weekly if single and primary is None and has_weekly else primary if single and weekly is None else None
    if alone is not None:
        bar(14, 16, alone, look=look)
    elif has_weekly:
        bar(19, 12, primary, look=look)
        bar(5, 8, weekly)
    elif "warp" in look:
        bar(19, 12, primary, look=look)
        bar(5, 8, None, 0.45)
    else:
        ratio = None if credits is None else min(credits / 10, 100)
        ratio = ratio if weekly is not None or primary is None else None
        bar(*((19, 12) if ratio is None else (14, 16)), primary if ratio is None else ratio, look=look)
        bar(*((5, 8) if ratio is None else (4, 6)), weekly, 0.45 if weekly is None else 1)
    mark = ""
    if issue in ("minor", "maintenance"):
        y = 10 if alone is not None else 4
        holes.append(f"<circle cx='28' cy='{ICON - y - 4}' r='6'/>")
        mark = f"<circle cx='28' cy='{ICON - y - 4}' r='4'/>"
    elif issue in ("major", "critical", "unknown"):
        holes.append(rect(22, 2, 8, 20, 4))
        mark = rect(24, 8, 4, 12, 2) + rect(24, 4, 4, 4, 2)
    return (f"<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 {ICON} {ICON}'>"
            f"<mask id='m'><rect width='{ICON}' height='{ICON}' fill='#fff'/>{''.join(holes)}</mask>"
            f"<g mask='url(#m)'>{''.join(body)}</g>{mark}</svg>")


# ---- Parts, as those of the widgets

def words(value, size=13, **more):
    return {"kind": "text", "value": value, "size": size, **more}


def note(value, **more):
    return words(value, 11, **{"tone": "muted", **more})


def column(*children, spacing=6, **more):
    return {"kind": "column", "spacing": spacing, "children": [each for each in children if each], **more}


def row(*children, spacing=6, **more):
    return {"kind": "row", "spacing": spacing, "children": [each for each in children if each], **more}


def ends(*first, last):
    return row(*first, {"kind": "spacer"}, last, align="baseline", width=WIDTH)


def lately(cost, days):
    """What was spent each day, of the last ones."""
    first = (dt.date.today() - dt.timedelta(days=days - 1)).isoformat()
    return [each for each in cost.get("daily") or [] if each["date"] >= first]


def activity_map(tokens):
    """The days of a year in columns of a week, stronger the more tokens they had. One drawing, and not a view for each day."""
    today = dt.date.today()
    sunday = today - dt.timedelta(days=(today.weekday() + 1) % 7 + 52 * 7)
    used = sorted(each for each in tokens.values() if each)
    cells = []
    for at in range((today - sunday).days + 1):
        count = tokens.get((sunday + dt.timedelta(days=at)).isoformat(), 0)
        strength = .25 * (1 + min(3, 4 * bisect.bisect_left(used, count) // len(used))) if count else .08
        cells.append(f"<rect x='{at // 7 * 5.3:.1f}' y='{at % 7 * 5.3:.1f}' width='4.3' height='4.3' rx='1' opacity='{strength}'/>")
    return (f"<svg xmlns='http://www.w3.org/2000/svg' width='280' height='37' viewBox='0 0 280 37'>{''.join(cells)}</svg>")


def icon(provider, side=16, tone="default"):
    file = f"icons/{PROVIDERS[provider]['icon']}.svg"
    return {"kind": "image", "file": file, "width": side, "height": side, "tone": tone}


class Plugin:
    def __init__(self):
        manifest = json.loads((HERE / "plugin.json").read_text())
        self.settings = {}
        for each in manifest["settings"]:
            if "default" in each:
                usual = each["default"]
                self.settings[each["id"]] = ("on" if usual else "off") if isinstance(usual, bool) else usual
        self.events = queue.Queue()
        self.work = queue.Queue()
        self.enabled = []
        self.sources = {}
        # The providers that the shell knows something of, which are told of each time.
        self.told = set()
        self.entries = {}
        self.costs = {}
        self.fetched = 0.0
        self.busy = False
        self.installing = False
        self.problem = ""
        self.tab = "overview"
        self.shows_chart = False
        self.days = 30
        self.source = None
        self.is_open = False
        self.config_seen = None
        self.last = ""

    def is_on(self, name):
        return self.settings.get(name) == "on"

    # ---- What takes a while, one after another

    def worker(self):
        while True:
            job = self.work.get()
            try:
                result = job()
            except Exception as error:  # noqa: BLE001: whatever it is, the menu says it and goes on.
                result = ("failed", str(error) or type(error).__name__)
            self.events.put(result)

    def read_providers(self):
        if not CONFIG.exists():
            # As the application does the first time that it is opened.
            home = pathlib.Path.home()
            for provider, program, kept in (
                ("claude", "claude", ".claude/.credentials.json"),
                ("gemini", "gemini", ".gemini/oauth_creds.json"),
            ):
                if shutil.which(program) and (home / kept).exists():
                    ask("config", "enable", "--provider", provider)
        listed = ask_json("config", "providers", "--json") or []
        kept = ask_json("config", "dump") or {}
        kept = kept.get("providers", []) if isinstance(kept, dict) else []
        return ("providers", [each["provider"] for each in listed if each["enabled"] and each["provider"] in PROVIDERS],
                {each["id"]: each.get("source") or "auto" for each in kept})

    def fetch(self):
        more = ["--status"] if self.is_on("status") else []
        return ("usage", ask_json("usage", "--format", "json", *more))

    def fetch_cost(self):
        return ("cost", ask_json("cost", "--format", "json", "--days", "365") or [])

    def do_install(self):
        install()
        return ("installed",)

    def refresh(self):
        if not self.busy and engine():
            self.busy = True
            self.work.put(self.fetch)
            if self.is_on("cost"):
                # Apart, as the first time it reads all the logs.
                self.work.put(self.fetch_cost)

    # ---- What it is told

    def choose(self, name, value):
        provider, _, what = name.partition(".")
        if provider not in PROVIDERS:
            self.settings[name] = value
            if name in ("status", "cost") and value == "on":
                self.refresh()
            return
        self.told.add(provider)
        if not engine():
            return
        if what == "source":
            if self.sources.get(provider, "auto") == value:
                return
            self.sources[provider] = value
            change = ("config", "set-source", "--provider", provider, "--source", value)
        else:
            if (provider in self.enabled) == (value == "on"):
                return
            self.enabled = ([*self.enabled, provider] if value == "on"
                            else [each for each in self.enabled if each != provider])
            change = ("config", "enable" if value == "on" else "disable", "--provider", provider)
        self.work.put(lambda: (ask(*change), ("changed",))[1])

    def act(self, name, value):
        provider = self.shown()
        if name in ("spend", "overview"):
            self.tab = name
        elif name == "tab":
            self.tab = value
            self.shows_chart = False
        elif name == "chart":
            self.shows_chart = not self.shows_chart
        elif name == "days":
            self.days = next((each for each in RANGES if say("{} days", each) == value), 30)
        elif name == "source":
            self.source = None if self.source == value else value
        elif name == "refresh":
            self.refresh()
        elif name == "install" and not self.installing:
            self.installing, self.problem = True, ""
            self.work.put(self.do_install)
        elif name in ("dashboard", "status") and provider:
            open_site(PROVIDERS[provider][name])
        elif name == "about":
            open_site(SITE)
        elif name == "account" and provider:
            sign_in(provider)

    def hear(self, event):
        kind = event[0]
        if kind == "line":
            told = event[1]
            if told.get("event") == "popover":
                self.is_open = bool(told.get("open"))
                if self.is_open and self.is_on("refresh-on-open"):
                    self.refresh()
            elif told.get("event") == "setting":
                self.choose(told.get("id", ""), told.get("value", ""))
            elif told.get("event") == "action":
                self.act(told.get("id", ""), told.get("value", ""))
        elif kind == "providers":
            self.enabled, self.sources = event[1], event[2]
            self.refresh()
        elif kind == "installed":
            self.installing = False
            self.work.put(self.read_providers)
        elif kind == "changed":
            self.config_seen = config_stamp()
            self.refresh()
        elif kind == "usage":
            self.busy = False
            self.fetched = time.time()
            if event[1] is None:
                return
            entries = {each["provider"]: each for each in event[1]}
            self.notify(self.entries, entries)
            self.entries = entries
        elif kind == "cost":
            self.costs = {each["provider"]: each for each in event[1]}
        elif kind == "failed":
            self.busy = self.installing = False
            self.problem = event[1]

    def tick(self):
        stamp = config_stamp()
        if engine() and stamp != self.config_seen:
            # Someone else wrote there, such as the page of the settings that keeps a key.
            self.config_seen = stamp
            self.work.put(self.read_providers)
        every = self.settings.get("refresh", "5")
        if every != "manual" and self.fetched and time.time() - self.fetched >= 60 * int(every):
            self.refresh()

    # ---- Notifications

    def notify(self, before, after):
        for provider, entry in after.items():
            old = {key: window for key, _, window, _ in windows(before.get(provider, {}))}
            name = PROVIDERS[provider]["name"]
            for key, label, window, pace in windows(entry):
                if key not in old:
                    continue
                left, was = 100 - window["usedPercent"], 100 - old[key]["usedPercent"]
                title = f"{name} · {say(label)}"
                until = moment(window.get("resetsAt"))
                wait = span((until - dt.datetime.now(dt.timezone.utc)).total_seconds()) if until else ""
                if key == "primary" and self.is_on("notify-quota") and left <= 0 < was:
                    tell(provider, say("{} session is used up", name), say("It comes back in {}.", wait) if wait else "")
                elif key == "primary" and self.is_on("notify-quota") and was <= 0 < left:
                    tell(provider, say("{} session is back", name), say("There is room again."))
                elif self.is_on("notify-reset") and left - was >= 20 and left >= 95:
                    tell(provider, say("{} was reset", title), say("There is room again."))
                elif self.is_on("notify-threshold") and any(left <= each < was for each in self.thresholds()):
                    tell(provider, say("{}: {}% left", title, round(left)), say("It comes back in {}.", wait) if wait else "")
                was_pace = ((before.get(provider, {}).get("pace") or {}).get(key) or {}).get("willLastToReset", True)
                if self.is_on("notify-pace") and pace and was_pace and not pace.get("willLastToReset", True) and left > 0:
                    tell(provider, say("{} may run out", title),
                         say("At this pace it runs out in {}.", span(pace.get("etaSeconds") or 0)))

    def thresholds(self):
        return [int(each) for each in self.settings.get("thresholds", "50,20").split(",")]

    # ---- What is seen

    def shown(self):
        """The provider of the tab, or None for all of them."""
        if self.tab in self.enabled:
            return self.tab
        return self.enabled[0] if len(self.enabled) == 1 else None

    def fraction(self, used):
        """Of a bar, and what it is called."""
        used = max(0.0, min(100.0, used))
        return (used / 100, say("{}% used", round(used))) if self.settings.get("fill") == "used" else (
            1 - used / 100, say("{}% left", round(100 - used)))

    def reset(self, window):
        until = moment(window.get("resetsAt"))
        if not until:
            return window.get("resetDescription") or ""
        left = (until - dt.datetime.now(dt.timezone.utc)).total_seconds()
        if left <= 0:
            return say("Resets now")
        if self.settings.get("resets") == "clock":
            there = until.astimezone()
            return say("Resets {}", there.strftime("%H:%M" if left < 86400 else "%a %H:%M"))
        return say("Resets in {}", span(left))

    def bar(self, provider, used, pace=None, width=WIDTH, height=6, marked=True):
        value, _ = self.fraction(used)
        marks = []
        is_used = self.settings.get("fill") == "used"
        if marked and self.is_on("markers"):
            marks += [{"value": (100 - each if is_used else each) / 100, "width": 1, "tone": "muted"}
                      for each in self.thresholds()]
        if marked and pace and self.is_on("pace"):
            expected = pace.get("expectedUsedPercent")
            if expected is not None and 0 < expected < 100 and abs(pace.get("deltaPercent") or 0) > 2:
                at = expected / 100 if is_used else 1 - expected / 100
                # One over the other would hide both.
                marks = [each for each in marks if abs(each["value"] - at) > 0.03]
                marks.append({"value": at, "width": 2, "tone": "green" if pace["deltaPercent"] < 0 else "red"})
        # Under half of a hundredth there is nothing, as in the number.
        value = 0 if value < 0.005 else value
        return {"kind": "bar", "value": round(value, 4), "tone": PROVIDERS[provider]["color"], "marks": marks,
                "width": width, "height": height}

    def metric(self, provider, label, window, pace):
        _, percent = self.fraction(window["usedPercent"])
        meta = []
        if pace and self.is_on("pace"):
            delta = round(pace.get("deltaPercent") or 0)
            meta.append(say("On pace") if abs(delta) <= 2 else say(
                "{}% in deficit" if delta > 0 else "{}% in reserve", abs(delta)))
            if pace.get("willLastToReset"):
                meta.append(say("Lasts until reset"))
            elif pace.get("etaSeconds") is not None:
                meta.append(say("Runs out in {}", span(pace["etaSeconds"])))
        return column(
            ends(words(say(label), weight="medium"), words(percent), last=note(self.reset(window))),
            self.bar(provider, window["usedPercent"], pace),
            note(" · ".join(meta)) if meta else None,
        )

    def updated(self, entry):
        if self.busy:
            return say("Refreshing…")
        at = moment((entry.get("usage") or {}).get("updatedAt"))
        minutes = int((dt.datetime.now(dt.timezone.utc) - at).total_seconds() // 60) if at else 0
        return (say("Updated just now") if minutes < 1 else say("Updated {}m ago", minutes) if minutes < 60
                else say("Updated {}h ago", minutes // 60))

    def head(self, provider, entry):
        usage = entry.get("usage") or {}
        who = usage.get("identity") or usage
        mail = who.get("accountEmail") or ""
        plan = who.get("loginMethod") or ""
        error = (entry.get("error") or {}).get("message")
        status = entry.get("status") or {}
        issue = status.get("indicator") not in (None, "none")
        return column(
            ends(words(PROVIDERS[provider]["name"], weight="semibold"),
                 last=note(say("Hidden") if mail and self.is_on("hide-info") else mail)),
            ends(note(self.updated(entry)), last=note(plan[:1].upper() + plan[1:])),
            note(error, lines=4, tone="red", width=WIDTH) if error else None,
            note(status.get("description") or "", lines=2, tone="orange", width=WIDTH) if issue else None,
            spacing=3,
        )

    def extras(self, provider, entry):
        """Credits and what is paid for apart."""
        if not self.is_on("credits"):
            return []
        parts = []
        credits = entry.get("credits") or {}
        if credits.get("remaining"):
            parts.append(column(
                words(say("Credits"), weight="medium"),
                self.bar(provider, 100 - min(100, credits["remaining"] / 10), marked=False),
                note(say("{} left", f"{credits['remaining']:,.2f}"))))
        cost = (entry.get("usage") or {}).get("providerCost") or {}
        if cost.get("limit"):
            used = 100 * cost["used"] / cost["limit"]
            code = cost.get("currencyCode") or "USD"
            parts.append(column(
                ends(words(say(cost.get("period") or "Extra usage"), weight="medium"), last=note(self.fraction(used)[1])),
                self.bar(provider, used, marked=False),
                note(f"{say('This month')}: {money(cost['used'], code)} / {money(cost['limit'], code)}")))
        for detail in (entry.get("usage") or {}).get("details") or []:
            lines = [ends(note(each.get("label") or ""), last=note(str(each.get("value") or ""), tone="default"))
                     for each in (detail.get("rows") or [])[:8]]
            if lines:
                parts.append(column(words(say(detail.get("title") or ""), weight="medium"), *lines, spacing=3))
        return parts

    def spent(self, cost, days=None):
        """Of today, or of all the days that it knows."""
        daily = lately(cost, 30 if days else 1)
        total = sum(each.get("totalCost") or 0 for each in daily)
        tokens = sum(each.get("totalTokens") or 0 for each in daily)
        name = say("Last {} days", 30) if days else say("Today")
        return f"{name}: {money(total, cost.get('currencyCode') or 'USD')} · {short(tokens)} {say('tokens')}"

    def chart(self, cost, tone, **more):
        daily = {each["date"]: each.get("totalCost") or 0 for each in cost.get("daily") or []}
        days = [dt.date.today() - dt.timedelta(days=ago) for ago in range(29, -1, -1)]
        return {"kind": "chart", "style": "bars", "values": [round(daily.get(each.isoformat(), 0), 4) for each in days],
                "tone": tone, **more}

    def cost_part(self, provider):
        cost = self.costs.get(provider)
        if not cost or not self.is_on("cost"):
            return None
        arrow = {"kind": "symbol", "name": "chevron.down" if self.shows_chart else "chevron.forward", "size": 10,
                 "tone": "muted"}
        models = sorted((each for day in lately(cost, 30) for each in day.get("modelBreakdowns") or []),
                        key=lambda each: -(each.get("cost") or 0))
        return column(
            row(words(say("Cost"), weight="medium"), {"kind": "spacer"}, arrow, width=WIDTH),
            words(self.spent(cost), 11),
            words(self.spent(cost, True), 11),
            self.chart(cost, PROVIDERS[provider]["color"], width=WIDTH, height=76) if self.shows_chart else None,
            note(models[0]["modelName"]) if self.shows_chart and models else None,
            spacing=4, press="chart",
        )

    def spend(self):
        """Usage & Spend, which in the Mac is in the settings: what all of them cost, by day, by source and by model."""
        costs = {each: cost for each, cost in self.costs.items() if each in PROVIDERS and cost.get("daily")}
        if self.source not in costs:
            self.source = None
        seen = {each: lately(cost, self.days) for each, cost in costs.items()}
        picked = [self.source] if self.source else list(costs)
        by_day, by_model, tokens = {}, {}, {}
        for each in picked:
            for day in seen[each]:
                by_day[day["date"]] = by_day.get(day["date"], 0) + (day.get("totalCost") or 0)
                for model in day.get("modelBreakdowns") or []:
                    by_model[model["modelName"]] = by_model.get(model["modelName"], 0) + (model.get("cost") or 0)
            for day in costs[each]["daily"]:
                tokens[day["date"]] = tokens.get(day["date"], 0) + (day.get("totalTokens") or 0)
        days = [(dt.date.today() - dt.timedelta(days=ago)).isoformat() for ago in range(self.days - 1, -1, -1)]
        total = sum(by_day.values())
        sums = {each: sum(day.get("totalCost") or 0 for day in seen[each]) for each in costs}
        code = next((cost.get("currencyCode") for cost in costs.values() if cost.get("currencyCode")), "USD")
        tone = PROVIDERS[self.source]["color"] if self.source else "accent"

        def share(value, whole, color):
            return {"kind": "bar", "value": value / whole if whole else 0, "tone": color, "width": WIDTH, "height": 4}

        def source(name):
            is_seen = self.source in (None, name)
            color, text = (PROVIDERS[name]["color"], "default") if is_seen else ("muted", "muted")
            return column(
                row(icon(name, 14, color), words(PROVIDERS[name]["name"], 12, tone=text), {"kind": "spacer"},
                    words(money(sums[name], code), 12, tone=text), width=WIDTH),
                share(sums[name], sum(sums.values()), color), spacing=4, press="source", pressValue=name)

        if not costs:
            return [words(say("Usage & Spend"), weight="semibold"), note(say("No usage yet"), width=WIDTH)]
        models = sorted(by_model.items(), key=lambda each: -each[1])[:5]
        return [
            column(note(f"{say('Estimated spend')} · {say('Last {} days', self.days)}"), words(money(total, code), 24, weight="semibold"),
                   {"kind": "chart", "style": "bars", "values": [round(by_day.get(each, 0), 4) for each in days], "tone": tone,
                    "width": WIDTH, "height": 90}, spacing=4),
            column(words(say("Sources"), 12, weight="semibold"),
                   *[source(each) for each in sorted(sums, key=lambda each: -sums[each])], spacing=8),
            column(words(say("Models"), 12, weight="semibold"),
                   *[ends(words(name, 11), last=note(money(value, code))) for name, value in models], spacing=5) if models else None,
            column(ends(words(say("Token activity"), 12, weight="semibold"),
                        last=note(f"{short(sum(tokens.values()))} {say('in the last year')}")),
                   {"kind": "image", "svg": activity_map(tokens), "tone": tone, "width": WIDTH, "height": 37}, spacing=6),
        ]

    def tabs(self):
        all_tabs = ["overview", *self.enabled]
        now = self.shown() or "overview"
        wide = min(TABS, len(all_tabs))
        side = (WIDTH + 8 - 4 * (wide - 1)) / wide

        def tab(name):
            is_now = name == now
            tone = "#FFFFFF" if is_now else "muted"
            picture = ({"kind": "symbol", "name": "square.grid.2x2", "size": 14, "height": 16, "tone": tone}
                       if name == "overview" else icon(name, 16, tone))
            under = None
            if self.settings.get("switcher") == "progress" and not is_now:
                left = remaining(self.entries.get(name), "secondary")
                left = remaining(self.entries.get(name), "primary") if left is None else left
                under = ({"kind": "spacer", "height": 3} if left is None or name == "overview"
                         else self.bar(name, 100 - left, width=side - 14, height=3, marked=False))
            title = say("Overview") if name == "overview" else PROVIDERS[name]["name"]
            return column(
                picture, words(title, 10.5, tone=tone, align="center", width=side - 8),
                under or ({"kind": "spacer", "height": 3} if self.settings.get("switcher") == "progress" else None),
                spacing=3, align="center", press="tab", pressValue=name, padding=4, radius=7, accessibility=title,
                **({"background": "accent"} if is_now else {}))

        rows = [all_tabs[at:at + wide] for at in range(0, len(all_tabs), wide)]
        return column(*[row(*[tab(each) for each in line], spacing=4) for line in rows], spacing=4, align="center")

    def summary(self, provider):
        """One of the overview."""
        entry = self.entries.get(provider, {})
        error = (entry.get("error") or {}).get("message")
        lines = [column(
            ends(note(say(label)), note(self.fraction(window["usedPercent"])[1], tone="default"),
                 last=note(self.reset(window))),
            self.bar(provider, window["usedPercent"], pace), spacing=4)
            for _, label, window, pace in windows(entry)[:2]]
        plan = ((entry.get("usage") or {}).get("loginMethod")) or ""
        return column(
            row(icon(provider, 15), words(PROVIDERS[provider]["name"], weight="semibold"), {"kind": "spacer"},
                note(plan[:1].upper() + plan[1:]), width=WIDTH),
            *lines, note(error, lines=2, tone="red", width=WIDTH) if error else None,
            spacing=7, press="tab", pressValue=provider)

    def menu(self):
        def view(name, *parts, top=6, bottom=6):
            room = [{"kind": "spacer", "height": top}, *parts, {"kind": "spacer", "height": bottom}]
            return {"id": name, "rows": [{"kind": "view", "id": name, "content": column(*room, spacing=0)}]}

        last = [
            {"kind": "choice", "id": "settings", "title": "CodexBar Settings…", "shellAction": "plugin-settings"},
            {"kind": "choice", "id": "about", "title": "About CodexBar"},
            {"kind": "choice", "id": "quit", "title": "Quit", "shellAction": "disable-plugin"},
        ]
        if not engine():
            return [
                {"id": "missing", "rows": [
                    {"kind": "title", "id": "name", "title": "CodexBar"},
                    {"kind": "note", "id": "why", "title":
                        "It asks the official engine of CodexBar for Linux, which is not on this computer yet. "
                        "It is a download of 58 MB."},
                    *([{"kind": "note", "id": "problem", "title": self.problem, "tint": "red"}] if self.problem else []),
                    {"kind": "button", "id": "install", "closesMenu": False, "enabled": not self.installing,
                     "title": "Installing…" if self.installing else "Install the Engine"}]},
                {"id": "last", "rows": last}]
        if not self.enabled:
            return [view("empty", note(say("No providers are on. Choose them in Settings."), lines=3, width=WIDTH)),
                    {"id": "last", "rows": last}]
        if self.tab == "spend":
            return [
                {"id": "spend-top", "rows": [
                    {"kind": "choice", "id": "overview", "icon": "chevron.backward", "title": "Usage & Spend",
                     "closesMenu": False},
                    {"kind": "segmented", "id": "days", "options": [say("{} days", each) for each in RANGES],
                     "selected": RANGES.index(self.days)}]},
                *[view(f"spend-{index}", part) for index, part in enumerate(self.spend()) if part],
                {"id": "last", "rows": [
                    {"kind": "choice", "id": "refresh", "title": "Refresh", "closesMenu": False, "enabled": not self.busy}]}]
        sections = []
        if len(self.enabled) > 1:
            sections.append(view("tabs", self.tabs(), top=2, bottom=4))
        provider = self.shown()
        actions = []
        if not provider:
            sections += [view(f"overview-{each}", self.summary(each)) for each in self.enabled]
        else:
            entry = self.entries.get(provider, {})
            sections.append(view("head", self.head(provider, entry)))
            metrics = [self.metric(provider, label, window, pace) for _, label, window, pace in windows(entry)]
            if metrics:
                sections.append(view("metrics", column(*metrics, spacing=12), top=8))
            sections += [view(f"extra-{index}", part) for index, part in enumerate(self.extras(provider, entry))]
            cost = self.cost_part(provider)
            if cost:
                sections.append(view("cost", cost))
            has_account = bool((entry.get("usage") or {}).get("accountEmail"))
            if provider in SIGN_IN or provider == "copilot":
                actions.append({"kind": "choice", "id": "account", "icon": "person.crop.circle.badge.plus",
                                "title": "Switch Account…" if has_account else "Add Account…"})
            if PROVIDERS[provider]["dashboard"]:
                actions.append({"kind": "choice", "id": "dashboard", "icon": "globe", "title": "Usage Dashboard"})
            if PROVIDERS[provider]["status"]:
                actions.append({"kind": "choice", "id": "status", "icon": "waveform", "title": "Status Page"})
        if self.costs and self.is_on("cost"):
            actions.insert(0, {"kind": "choice", "id": "spend", "icon": "chart.bar.fill", "title": "Usage & Spend",
                               "closesMenu": False})
        if actions:
            sections.append({"id": "actions", "rows": actions})
        sections.append({"id": "last", "rows": [
            {"kind": "choice", "id": "refresh", "title": "Refresh", "closesMenu": False, "enabled": not self.busy}, *last]})
        return sections

    def segments(self):
        if not self.enabled or not engine():
            return [{"kind": "image", "svg": meter_icon(None, None, stale=True)}]
        provider = self.shown()
        if not provider or self.is_on("most-used"):
            provider = min(self.enabled, key=lambda each: least(self.entries.get(each, {})))
        parts = []
        for each in [provider] if self.is_on("merge") else self.enabled:
            entry = self.entries.get(each, {})
            tone = PROVIDERS[each]["color"] if self.is_on("color") else "default"
            primary, weekly = remaining(entry, "primary"), remaining(entry, "secondary")
            style = self.settings.get("bar-style")
            if style == "percent":
                left = primary if primary is not None else weekly
                art = (HERE / f"icons/{PROVIDERS[each]['icon']}.svg").read_text()
                parts.append({"kind": "image", "svg": art, "size": 15, "tone": tone})
                if left is not None:
                    shown = 100 - left if self.settings.get("fill") == "used" else left
                    parts.append({"kind": "text", "value": f"{round(shown)}%", "tone": tone})
                continue
            parts.append({"kind": "image", "tone": tone, "svg": meter_icon(
                primary, weekly, () if style == "bars" else PROVIDERS[each]["look"], PROVIDERS[each]["reserves"],
                (entry.get("credits") or {}).get("remaining"), not entry.get("usage"),
                (entry.get("status") or {}).get("indicator"))})
        return parts

    def widgets(self):
        provider = self.shown() or (self.enabled[0] if self.enabled else None)
        if not provider or not engine():
            return {}
        entry = self.entries.get(provider, {})
        top = row(icon(provider, 16), words(PROVIDERS[provider]["name"], weight="semibold"), {"kind": "spacer"})

        def lines(width, full):
            return [column(
                row(note(say(label)), {"kind": "spacer"}, note(self.fraction(window["usedPercent"])[1], tone="default")),
                self.bar(provider, window["usedPercent"], width=width, marked=False),
                note(self.reset(window)) if full else None, spacing=4) for _, label, window, _ in windows(entry)[:2]]

        small = column(top, {"kind": "spacer"}, *lines(128, False), spacing=10)
        cost = self.costs.get(provider)
        side = column(words(say("Cost"), weight="semibold"), self.chart(cost, PROVIDERS[provider]["color"], grow=True),
                      note(self.spent(cost).split(" · ")[0]), width=136) if cost and self.is_on("cost") else None
        medium = row(column(top, {"kind": "spacer"}, *lines(144 if side else 308, True), spacing=8), side, spacing=28,
                     align="fill")
        return {"usage": {"small": small, "medium": medium}}

    def said(self):
        """Of the providers, which are kept by the engine and not by the shell."""
        self.told.update(each for each in self.enabled)
        self.told.update(each for each, source in self.sources.items() if source != "auto" and each in PROVIDERS)
        values = {}
        for each in sorted(self.told):
            values[each] = "on" if each in self.enabled else "off"
            values[f"{each}.source"] = self.sources.get(each, "auto")
        return values

    def update(self):
        now = {"visible": True, "accessibility": "CodexBar", "segments": self.segments(), "menu": self.menu(),
               "widgets": self.widgets()}
        if self.config_seen is not None and self.sources:
            now["settings"] = self.said()
        line = json.dumps(now, ensure_ascii=False, separators=(",", ":"))
        if line != self.last:
            self.last = line
            print(line, flush=True)

    def run(self):
        def read():
            for line in sys.stdin:
                try:
                    self.events.put(("line", json.loads(line)))
                except ValueError:
                    pass
            self.events.put(None)

        for each in (read, self.worker):
            threading.Thread(target=each, daemon=True).start()
        self.update()
        while True:
            try:
                event = self.events.get(timeout=3)
            except queue.Empty:
                event = ()
            if event is None:
                return
            if event:
                self.hear(event)
            self.tick()
            self.update()


# ---- Around it

def config_stamp():
    try:
        kept = CONFIG.stat()
        return (kept.st_mtime_ns, kept.st_size)
    except OSError:
        return (0, 0)


def launch(*command):
    subprocess.Popen(command, stdin=subprocess.DEVNULL, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL,
                     start_new_session=True)


def open_site(address):
    if address:
        launch("xdg-open", address)


def tell(provider, title, body):
    if shutil.which("notify-send"):
        launch("notify-send", "--app-name=CodexBar", f"--icon={HERE / 'icon.svg'}", title, body)


def sign_in(provider):
    command = f"'{engine()}' config login --provider copilot" if provider == "copilot" else SIGN_IN[provider]
    for each in (os.environ.get("TERMINAL"), "xdg-terminal-exec", "kitty", "ghostty", "alacritty", "foot", "konsole"):
        if each and shutil.which(each):
            launch(each, *([] if each == "xdg-terminal-exec" else ["-e"]), "sh", "-c", command)
            return


def set_up(name, text):
    """A button or a secret of the settings. What it prints is for the user."""
    provider, _, what = name.partition(".")
    text = text.strip()
    if name == "engine":
        install()
        return "The engine is ready"
    if provider not in PROVIDERS:
        raise RuntimeError("Unknown setting")
    if what == "site":
        open_site(PROVIDERS[provider]["dashboard"])
        return ""
    if not engine():
        raise RuntimeError("Install the engine first")
    if what == "clear":
        done = ask("config", "clear-credential", "--provider", provider, "--json")
    elif what in ("key", "cookie") and text:
        done = ask("config", "set-api-key" if what == "key" else "set-cookie", "--provider", provider, "--stdin",
                   "--json", text=text)
    else:
        raise RuntimeError("Write it first")
    if done.returncode:
        raise RuntimeError("CodexBar did not take it")
    return "Removed" if what == "clear" else "Saved"


def main():
    if len(sys.argv) == 3 and sys.argv[1] == "--setting":
        try:
            print(set_up(sys.argv[2], sys.stdin.read()))
        except (OSError, RuntimeError, subprocess.SubprocessError) as error:
            print(error)
            return 1
        return 0
    Plugin().run()
    return 0


if __name__ == "__main__":
    sys.exit(main())
