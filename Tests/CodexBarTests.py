#!/usr/bin/env python3
"""What the CodexBar plugin makes of the answers of its engine."""

import datetime as dt
import importlib.util
import json
import pathlib
import sys
import tempfile
import os

sys.dont_write_bytecode = True
os.environ["CODEXBAR_CONFIG"] = str(pathlib.Path(tempfile.gettempdir()) / "no-such-codexbar.json")
os.environ["CODEXBAR_CLI"] = "/bin/true"
file = pathlib.Path(__file__).parent.parent / "Plugins/CodexBar/codexbar.py"
spec = importlib.util.spec_from_file_location("codexbar", file)
bar = importlib.util.module_from_spec(spec)
spec.loader.exec_module(bar)

assert [bar.span(each) for each in (5, 3600, 9720, 90000, 172800)] == ["1m", "1h", "2h 42m", "1d 1h", "2d"]
assert [bar.short(each) for each in (12, 6_100_000, 114e6)] == ["12", "6.1M", "114M"]


def answer(used, weekly, **more):
    later = (dt.datetime.now(dt.timezone.utc) + dt.timedelta(hours=2)).isoformat()
    return {"provider": "codex", "usage": {
        "primary": {"usedPercent": used, "resetsAt": later}, "secondary": weekly and {"usedPercent": weekly}}, **more}


told = []
bar.tell = lambda provider, title, body: told.append(title)
plugin = bar.Plugin()
plugin.enabled = ["codex", "claude"]
plugin.hear(("usage", [answer(40, 70), {"provider": "claude", "error": {"message": "Not signed in"}}]))
assert not told, "nothing is told of what it sees first"
plugin.hear(("usage", [answer(85, 71)]))
plugin.hear(("usage", [answer(100, 72)]))
plugin.hear(("usage", [answer(0, 73)]))
assert told == ["Codex · Session: 15% left", "Codex session is used up", "Codex session is back"], told
# An engine that says nothing does not take away what was known.
plugin.hear(("usage", None))
assert plugin.entries["codex"]["usage"]["primary"]["usedPercent"] == 0

plugin.act("tab", "codex")
written = json.dumps(plugin.menu())
assert "Weekly" in written and "27% left" in written and len(written) < 256_000
plugin.choose("fill", "used")
assert "73% used" in json.dumps(plugin.menu())
plugin.entries["codex"]["usage"]["accountEmail"] = "someone@example.com"
assert "someone@" in json.dumps(plugin.menu())
plugin.choose("hide-info", "on")
assert "someone@" not in json.dumps(plugin.menu())

# A window of a single model is in the language of the user.
extra = {"usage": {"extraRateWindows": [{"id": "one", "title": "Fable only", "window": {"usedPercent": 0}}]}}
assert bar.windows(extra)[0][1] == "Fable only"
bar.IS_SPANISH = True
assert bar.windows(extra)[0][1] == "Solo Fable"
bar.IS_SPANISH = False

# Every provider has what it is drawn with, and a page.
manifest = json.loads((file.parent / "plugin.json").read_text())
pages = {each["id"] for each in manifest["settings"] if each["kind"] == "page"}
for name, about in bar.PROVIDERS.items():
    assert (file.parent / f"icons/{about['icon']}.svg").exists() and f"{name}.page" in pages, name
    bar.meter_icon(50, 20, about["look"], about["reserves"], issue="major")

# Usage & Spend: its own page, by days, by source, and with the map of a year.
day = lambda ago: (dt.date.today() - dt.timedelta(days=ago)).isoformat()
plugin.hear(("cost", [
    {"provider": "codex", "currencyCode": "USD", "daily": [{"date": day(0), "totalCost": 2, "totalTokens": 10}, {"date": day(40), "totalCost": 8}]},
    {"provider": "claude", "currencyCode": "USD", "daily": [{"date": day(6), "totalCost": 3, "totalTokens": 20}]}]))
plugin.act("spend", None)
page = lambda: json.dumps(plugin.menu())
assert [each["id"] for each in plugin.menu()][0] == "spend-top" and "$5.00" in page() and "$13.00" not in page()
plugin.act("days", "90 days")
assert "$13.00" in page()
assert plugin.menu()[0]["rows"][1]["selected"] == 2
plugin.act("source", "claude")
assert plugin.spend()[0]["children"][1]["value"] == "$3.00"
assert bar.activity_map({}).count("<rect") == (dt.date.today().weekday() + 1) % 7 + 52 * 7 + 1
plugin.act("overview", None)
assert plugin.menu()[0]["id"] != "spend-top"
