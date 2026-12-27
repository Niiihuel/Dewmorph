#!/usr/bin/python3
"""player.py <name> <picture> [title] [artist]: a player that is not real, for the tests. It says over MPRIS that it
plays two songs, does what it is asked, and writes each call to the standard output. Needs PyGObject."""
import sys
import time

from gi.repository import Gio, GLib

name, picture = sys.argv[1], sys.argv[2]
songs = [
    (sys.argv[3] if len(sys.argv) > 3 else "Weightless", sys.argv[4] if len(sys.argv) > 4 else "Marconi Union"),
    ("A song with a name that is far too long to fit in one line of the card", "Somebody Else"),
]
interface = "org.mpris.MediaPlayer2.Player"
xml = """<node>
<interface name="org.mpris.MediaPlayer2">
<property name="Identity" type="s" access="read"/><property name="DesktopEntry" type="s" access="read"/>
</interface>
<interface name="org.mpris.MediaPlayer2.Player">
<method name="Play"/><method name="Pause"/><method name="Next"/><method name="Previous"/>
<method name="Seek"><arg type="x" direction="in"/></method>
<method name="SetPosition"><arg type="o" direction="in"/><arg type="x" direction="in"/></method>
<signal name="Seeked"><arg type="x"/></signal>
<property name="PlaybackStatus" type="s" access="read"/><property name="Metadata" type="a{sv}" access="read"/>
<property name="Position" type="x" access="read"/><property name="Rate" type="d" access="read"/>
<property name="CanControl" type="b" access="read"/><property name="CanSeek" type="b" access="read"/>
<property name="CanGoNext" type="b" access="read"/><property name="CanGoPrevious" type="b" access="read"/>
</interface></node>"""
state = {"song": 0, "playing": True, "position": 78.0, "since": time.monotonic()}


def position():
    return state["position"] + (time.monotonic() - state["since"] if state["playing"] else 0)


def move(to):
    state["position"], state["since"] = to, time.monotonic()


def read(_bus, _sender, _path, _interface, key):
    title, artist = songs[state["song"]]
    return {
        "Identity": lambda: GLib.Variant("s", name),
        "DesktopEntry": lambda: GLib.Variant("s", name),
        "PlaybackStatus": lambda: GLib.Variant("s", "Playing" if state["playing"] else "Paused"),
        "Position": lambda: GLib.Variant("x", int(position() * 1e6)),
        "Rate": lambda: GLib.Variant("d", 1),
        "Metadata": lambda: GLib.Variant("a{sv}", {
            "mpris:trackid": GLib.Variant("o", f"/song/{state['song']}"),
            "mpris:length": GLib.Variant("x", 209_000_000),
            "mpris:artUrl": GLib.Variant("s", picture),
            "xesam:title": GLib.Variant("s", title),
            "xesam:artist": GLib.Variant("as", [artist]),
        }),
    }.get(key, lambda: GLib.Variant("b", True))()


def call(bus, _sender, path, _interface, method, parameters, invocation):
    print(name, method, *parameters.unpack(), flush=True)
    changed = {}
    if method in ("Play", "Pause"):
        move(position())
        state["playing"] = method == "Play"
        changed = ["PlaybackStatus"]
    elif method in ("Next", "Previous"):
        state["song"] = (state["song"] + 1) % len(songs)
        move(0)
        changed = ["Metadata"]
    else:
        move(parameters[1] / 1e6 if method == "SetPosition" else position() + parameters[0] / 1e6)
        bus.emit_signal(None, path, interface, "Seeked", GLib.Variant("(x)", (int(position() * 1e6),)))
    if changed:
        values = {key: read(None, None, None, None, key) for key in changed}
        bus.emit_signal(None, path, "org.freedesktop.DBus.Properties", "PropertiesChanged",
                        GLib.Variant("(sa{sv}as)", (interface, values, [])))
    invocation.return_value(None)


def acquired(bus, _name):
    for description in Gio.DBusNodeInfo.new_for_xml(xml).interfaces:
        bus.register_object("/org/mpris/MediaPlayer2", description, call, read, None)


Gio.bus_own_name(Gio.BusType.SESSION, f"org.mpris.MediaPlayer2.{name}", Gio.BusNameOwnerFlags.NONE, acquired, None,
                 lambda *_: sys.exit("The name is taken"))
GLib.MainLoop().run()
