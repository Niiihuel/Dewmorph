#!/usr/bin/env python3
"""Takes the providers, their icons and their colors from the source of CodexBar, for another version of it.

    ./update.py PATH-TO-THE-SOURCE PATH-TO-THE-CODEXBAR-PROGRAM
"""

import json
import pathlib
import re
import shutil
import subprocess
import sys

HERE = pathlib.Path(__file__).resolve().parent


def switch(name, title, usual, detail=""):
    return {"kind": "switch", "id": name, "title": title, **({"detail": detail} if detail else {}), "default": usual}


def popup(name, title, usual, options, detail=""):
    return {"kind": "popup", "id": name, "title": title, **({"detail": detail} if detail else {}), "default": usual,
            "options": [{"value": value, "title": label} for value, label in options]}


GENERAL = [
    {"kind": "title", "id": "general", "title": "Refreshing"},
    popup("refresh", "Refresh interval", "5", [
        ("manual", "Manual"), ("1", "1 minute"), ("2", "2 minutes"), ("5", "5 minutes"), ("15", "15 minutes"),
        ("30", "30 minutes")]),
    switch("refresh-on-open", "Refresh when the menu opens", False),
    switch("status", "Check provider status", True, "Incidents of the providers are seen in the icon and in the menu."),
    {"kind": "title", "id": "menu-bar", "title": "Menu Bar"},
    popup("bar-style", "Menu bar style", "percent", [
        ("critters", "Critters"), ("bars", "Meter bars"), ("percent", "Icon & percent")]),
    switch("merge", "Merge icons", True, "A single icon, with the providers in its menu."),
    switch("most-used", "Show the provider closest to its limit", False),
    switch("color", "Color by provider", False),
    {"kind": "title", "id": "menu", "title": "Menu"},
    popup("switcher", "Switcher rows", "progress", [("icons", "Provider icons"), ("progress", "Weekly progress")]),
    popup("fill", "Usage bars fill", "remaining", [("remaining", "As remaining"), ("used", "As used")]),
    popup("resets", "Reset times", "countdown", [("countdown", "Countdown"), ("clock", "Clock time")]),
    switch("pace", "Show pace", True, "Whether you are ahead or behind, and when it would run out."),
    switch("markers", "Show quota warning markers", True),
    switch("credits", "Show credits and extra usage", True),
    switch("cost", "Cost summary", True, "Read from the logs of this computer, for today and the last 30 days."),
    switch("hide-info", "Hide personal information", False),
    {"kind": "title", "id": "notifications", "title": "Notifications"},
    switch("notify-quota", "Session used up and back", True),
    switch("notify-threshold", "Low quota", True),
    popup("thresholds", "Warn when there is left", "50,20", [
        ("50,20", "50% and 20%"), ("20", "20%"), ("20,10", "20% and 10%"), ("10", "10%")]),
    switch("notify-pace", "Running out before the reset", False),
    switch("notify-reset", "Limits that were reset", False),
]
SOURCES = {"auto": "Automatic", "api": "API", "web": "Web", "cli": "Command line", "oauth": "OAuth",
           "statusline": "Status line"}


def color(given):
    named = re.search(r"hex: 0x([0-9A-Fa-f]{6})", given)
    if named:
        return "#" + named[1].upper()
    # "204 / 255" or "0.49".
    parts = [each.split("/") for each in re.findall(r"(?:red|green|blue): *([0-9./ ]+)", given)[:3]]
    values = [float(each[0]) / (float(each[1]) if len(each) > 1 else 1) for each in parts]
    return "#%02X%02X%02X" % tuple(round(each * 255) for each in values)


def provider(name, title, files, pictures):
    """What the file that describes it says."""
    about = [(path, text) for path, text in files if re.search(rf"(?:\bid: |provider: |\()\.{name}\b", text)
             and re.search("iconResourceName|branding|Descriptor", text)]
    path, text = min(about, key=lambda each: (
        not each[0].name.endswith("Descriptor.swift"),
        not re.search(rf"iconResourceName|ProviderIcon-{name}", each[1]),
        name not in each[0].name.lower()))

    def word(key):
        found = re.search(rf'\b{key}: *"([^"]+)"', text)
        return found and found[1]

    icon = word("iconResourceName") or f"ProviderIcon-{name}"
    if not (pictures / f"{icon}.svg").exists():
        # Azure's is that of OpenAI.
        icon = "ProviderIcon-codex"
    look = re.search(r"iconDecorations: \[([^\]]*)\]", text)
    tint = re.search(r"\b(?:color|brandColor|tint): *(?:ProviderColor)?\.?(?:init)?\(([^)]*)\)", text)
    return {
        "name": title, "icon": icon.removeprefix("ProviderIcon-"), "color": color(tint[1]),
        "dashboard": word("dashboardURL"), "status": word("statusPageURL") or word("statusLinkURL"),
        "look": [each.strip(" .") for each in look[1].split(",")] if look else [],
        "reserves": "reservesMissingSecondaryIconLane: true" in text,
    }


def page(entry, known):
    name, ways = entry["provider"], entry["authentication"]
    rows = [switch(name, "Show in CodexBar", entry["defaultEnabled"])]
    if len(ways["sourceModes"]) > 2:
        order = [each for each in SOURCES if each in ways["sourceModes"]]
        rows.append(popup(f"{name}.source", "Usage source", "auto", [(each, SOURCES[each]) for each in order]))
    hint = next((each["hint"] for each in entry["setup"].get("routes") or [] if each.get("hint")), "")
    if ways.get("supportsConfigAPIKey"):
        rows.append({"kind": "secret", "id": f"{name}.key", "title": "API key", "detail": hint})
    if ways.get("supportsConfigCookieHeader"):
        rows.append({"kind": "secret", "id": f"{name}.cookie", "title": "Cookie header",
                     "detail": "From the page of the provider in a browser where you are signed in."})
    if len(rows) > 1 and rows[-1]["kind"] == "secret":
        rows.append({"kind": "button", "id": f"{name}.clear", "title": "Remove What Was Saved"})
    if known["dashboard"]:
        rows.append({"kind": "button", "id": f"{name}.site", "title": "Open Usage Dashboard"})
    return {"kind": "page", "id": f"{name}.page", "title": known["name"], "image": f"icons/{known['icon']}.svg",
            "settings": rows}


def main():
    source, program = map(pathlib.Path, sys.argv[1:3])
    listed = json.loads(subprocess.run(
        [program, "config", "providers", "--json"], capture_output=True, text=True, check=True).stdout)
    files = [(path, path.read_text()) for path in (source / "Sources/CodexBarCore").rglob("*.swift")]
    pictures = source / "Sources/CodexBar/Resources"
    known = {each["provider"]: provider(each["provider"], each["displayName"], files, pictures) for each in listed}
    shutil.rmtree(HERE / "icons", ignore_errors=True)
    (HERE / "icons").mkdir()
    for each in {each["icon"] for each in known.values()}:
        shutil.copy(pictures / f"ProviderIcon-{each}.svg", HERE / f"icons/{each}.svg")
    shutil.copy(source / "Integrations/Linux/icon.svg", HERE / "icon.svg")
    shutil.copy(source / "LICENSE", HERE / "LICENSE")
    (HERE / "providers.json").write_text(json.dumps(known, indent=1, ensure_ascii=False) + "\n")
    manifest = {
        "apiVersion": 1, "id": "codexbar", "name": "CodexBar",
        "description": "What is left of Codex, Claude and more than a hundred AI providers, and when it comes back",
        "version": "1.0.0", "author": "Peter Steinberger, for Dewmorph", "symbol": "chart.bar.fill", "color": "cyan",
        "icon": "icon.svg", "exec": "codexbar.py", "mode": "stream", "enabledByDefault": False,
        "widgets": [{"id": "usage", "name": "Usage", "description": "What is left of the session and of the week.",
                     "families": ["small", "medium"]}],
        "settings": [
            *GENERAL, {"kind": "title", "id": "engine-title", "title": "Engine"},
            {"kind": "button", "id": "engine", "title": "Install or Repair the Engine",
             "detail": "The official program of CodexBar for Linux, which reads your accounts."},
            {"kind": "title", "id": "providers", "title": "Providers"},
            *[page(each, known[each["provider"]]) for each in listed]],
    }
    (HERE / "plugin.json").write_text(json.dumps(manifest, indent=1, ensure_ascii=False) + "\n")


if __name__ == "__main__":
    main()
