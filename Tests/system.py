#!/usr/bin/python3
"""system.py: a battery, a Wi-Fi, a Bluetooth, a session, disks and televisions that are not real, for the tests. It says
that it is UPower, power-profiles-daemon, NetworkManager, BlueZ, logind, UDisks and Avahi in the bus of
DBUS_SYSTEM_BUS_ADDRESS, which must not be the computer's, does what it is asked, and writes it to the standard output. A
line of the standard input such as `battery 15` or `plugged 0` changes the battery, and `disk KINGSTON` plugs in a disk,
which is in use when it is named `Busy`. The password of its networks is `password`. Needs PyGObject."""
import os
import select
import sys

from gi.repository import Gio, GLib

address = os.environ.get("DBUS_SYSTEM_BUS_ADDRESS", "")
if not address or "/run/dbus/" in address:
    sys.exit("DBUS_SYSTEM_BUS_ADDRESS must be a bus of the tests")

NM, NM_PATH = "org.freedesktop.NetworkManager", "/org/freedesktop/NetworkManager"
UPOWER, PROFILES = "org.freedesktop.UPower", "org.freedesktop.UPower.PowerProfiles"
DISPLAY = "/org/freedesktop/UPower/devices/DisplayDevice"
BATTERY = "/org/freedesktop/UPower/devices/battery_BAT0"
UDISKS, UDISKS_PATH = "org.freedesktop.UDisks2", "/org/freedesktop/UDisks2"
LOGIND, LOGIND_PATH = "org.freedesktop.login1", "/org/freedesktop/login1"
WIFI, ADAPTER = f"{NM_PATH}/Devices/3", "/org/bluez/hci0"
CABLE = f"{NM_PATH}/Devices/9"
ADDRESSES = f"{NM_PATH}/IP4Config/1"
PROPERTIES = "org.freedesktop.DBus.Properties"
V = GLib.Variant

METHODS = {
    f"{UDISKS}.Filesystem": """<method name="Mount"><arg type="a{sv}" direction="in"/><arg type="s" direction="out"/></method>
<method name="Unmount"><arg type="a{sv}" direction="in"/></method>""",
    f"{UDISKS}.Drive": '<method name="PowerOff"><arg type="a{sv}" direction="in"/></method>',
    UPOWER: '<method name="EnumerateDevices"><arg type="ao" direction="out"/></method>',
    f"{UPOWER}.Device": '<method name="EnableChargeThreshold"><arg type="b" direction="in"/></method>',
    NM: """<method name="DeactivateConnection"><arg type="o" direction="in"/></method>
<method name="ActivateConnection"><arg type="o" direction="in"/><arg type="o" direction="in"/>
<arg type="o" direction="in"/><arg type="o" direction="out"/></method>
<method name="AddAndActivateConnection2"><arg type="a{sa{sv}}" direction="in"/><arg type="o" direction="in"/>
<arg type="o" direction="in"/><arg type="a{sv}" direction="in"/><arg type="o" direction="out"/>
<arg type="o" direction="out"/><arg type="a{sv}" direction="out"/></method>""",
    f"{NM}.Device": """<method name="Disconnect"/><method name="Reapply"><arg type="a{sa{sv}}" direction="in"/>
<arg type="t" direction="in"/><arg type="u" direction="in"/></method>""",
    f"{NM}.Device.Wireless": '<method name="RequestScan"><arg type="a{sv}" direction="in"/></method>',
    f"{NM}.Settings.Connection": """<method name="GetSecrets"><arg type="s" direction="in"/>
<arg type="a{sa{sv}}" direction="out"/></method><method name="GetSettings"><arg type="a{sa{sv}}" direction="out"/></method>
<method name="Update"><arg type="a{sa{sv}}" direction="in"/></method><method name="Delete"/><signal name="Updated"/>
<method name="Update2"><arg type="a{sa{sv}}" direction="in"/><arg type="u" direction="in"/>
<arg type="a{sv}" direction="in"/><arg type="a{sv}" direction="out"/></method>""",
    "org.bluez.Adapter1": '<method name="StartDiscovery"/><method name="StopDiscovery"/>'
                           '<method name="RemoveDevice"><arg type="o" direction="in"/></method>',
    "org.bluez.AgentManager1": """<method name="RegisterAgent"><arg type="o" direction="in"/>
<arg type="s" direction="in"/></method>""",
    "org.bluez.Device1": '<method name="Pair"/><method name="Connect"/><method name="Disconnect"/>',
    "org.freedesktop.Avahi.Server": """<method name="ServiceBrowserNew"><arg type="i" direction="in"/>
<arg type="i" direction="in"/><arg type="s" direction="in"/><arg type="s" direction="in"/><arg type="u" direction="in"/>
<arg type="o" direction="out"/></method><method name="ResolveService"><arg type="i" direction="in"/>
<arg type="i" direction="in"/><arg type="s" direction="in"/><arg type="s" direction="in"/><arg type="s" direction="in"/>
<arg type="i" direction="in"/><arg type="u" direction="in"/>""" + "".join(
        f'<arg type="{each}" direction="out"/>' for each in ("i", "i", "s", "s", "s", "s", "i", "s", "q", "aay", "u"))
        + "</method>",
    f"{LOGIND}.Manager": "".join(f'<method name="{name}"><arg type="b" direction="in"/></method>'
                                 for name in ("Suspend", "Hibernate", "Reboot", "PowerOff"))
    + '<method name="Inhibit">' + '<arg type="s" direction="in"/>' * 4 + '<arg type="h" direction="out"/></method>'
      '<signal name="PrepareForSleep"><arg type="b"/></signal>',
    f"{LOGIND}.Session": '<method name="Lock"/><method name="Terminate"/>'
                        '<method name="SetBrightness"><arg type="s" direction="in"/><arg type="s" direction="in"/>'
                        '<arg type="u" direction="in"/></method>',
}
# What is announced in the network, by type and name.
ANNOUNCED = {
    ("_airplay._tcp", "[LG] webOS TV"): ["features=0x7F8AD0,0x38BCF46"],
    ("_raop._tcp", "0412@Cocina"): ["ft=0x4A7FCA00,0xBC354BD0"],
    ("_googlecast._tcp", "Google-TV-027e5f"): ["fn=Televisor del living", "ca=264709"],
}
objects, settings, tokens = {}, {}, {}
agents = {}
delays = []
bus = Gio.DBusConnection.new_for_address_sync(
    address, Gio.DBusConnectionFlags.AUTHENTICATION_CLIENT | Gio.DBusConnectionFlags.MESSAGE_BUS_CONNECTION, None, None)


def manager(path):
    if path.startswith(UDISKS_PATH):
        return UDISKS_PATH
    return "/" if path.startswith("/org/bluez") else "/org/freedesktop" if path.startswith(NM_PATH) else None


def change(path, interface, **values):
    objects[path][interface].update(values)
    bus.emit_signal(None, path, PROPERTIES, "PropertiesChanged", V("(sa{sv}as)", (interface, values, [])))


def add(path, **interfaces):
    interfaces = {name.replace("_", "."): values for name, values in interfaces.items()}
    objects[path] = interfaces
    tokens[path] = []
    for interface, values in interfaces.items():
        properties = "".join(f'<property name="{key}" type="{value.get_type_string()}" access="readwrite"/>'
                             for key, value in values.items())
        xml = f'<node><interface name="{interface}">{METHODS.get(interface, "")}{properties}</interface></node>'
        tokens[path].append(bus.register_object(path, Gio.DBusNodeInfo.new_for_xml(xml).interfaces[0], call,
                                                lambda _b, _s, at, of, key: objects[at][of][key], write))
    if manager(path):
        bus.emit_signal(None, manager(path), "org.freedesktop.DBus.ObjectManager", "InterfacesAdded",
                        V("(oa{sa{sv}})", (path, interfaces)))


def remove(path):
    names = list(objects.pop(path))
    for token in tokens.pop(path):
        bus.unregister_object(token)
    bus.emit_signal(None, manager(path), "org.freedesktop.DBus.ObjectManager", "InterfacesRemoved",
                    V("(oas)", (path, names)))


def write(_bus, _sender, path, interface, key, value):
    print("set", key, value.unpack(), flush=True)
    change(path, interface, **{key: value})
    if key == "WirelessEnabled" and not value.get_boolean():
        leave()
    return True


def leave():
    change(WIFI, f"{NM}.Device", State=V("u", 30))
    change(WIFI, f"{NM}.Device.Wireless", ActiveAccessPoint=V("o", "/"))


def know(network, password, count=[0]):
    count[0] += 1
    path = f"{NM_PATH}/Settings/{count[0]}"
    wireless = {"ssid": V("ay", network.encode())}
    settings[path] = {"802-11-wireless": wireless, "ipv4": {"method": V("s", "auto")}}
    if password is not None:
        settings[path]["802-11-wireless-security"] = {"key-mgmt": V("s", "wpa-psk"), "psk": V("s", password)}
    add(path, **{f"{NM}.Settings.Connection": {"Unsaved": V("b", False)}})
    return path


def activate(setting, point, count=[0]):
    count[0] += 1
    path = f"{NM_PATH}/ActiveConnection/{count[0]}"
    add(path, **{f"{NM}.Connection.Active": {"State": V("u", 1), "Connection": V("o", setting)}})
    security = settings[setting].get("802-11-wireless-security")
    joins = not security or security["psk"].get_string() == "password"
    change(WIFI, f"{NM}.Device", State=V("u", 50), ActiveConnection=V("o", path))
    change(WIFI, f"{NM}.Device.Wireless", ActiveAccessPoint=V("o", point))

    def finish():
        change(path, f"{NM}.Connection.Active", State=V("u", 2 if joins else 4))
        if joins:
            change(WIFI, f"{NM}.Device", State=V("u", 100))
        else:
            leave()
            remove(path)
    GLib.timeout_add(700, finish)
    return path


def raise_tunnel(setting, count=[0]):
    count[0] += 1
    path = f"{NM_PATH}/ActiveConnection/tunnel{count[0]}"
    add(path, **{f"{NM}.Connection.Active": {"State": V("u", 1), "Connection": V("o", setting)}})
    secrets = settings[setting].get("vpn", {}).get("secrets")
    joins = "vpn" not in settings[setting] or (secrets and secrets.unpack().get("password") == "password")

    def finish():
        if joins:
            change(path, f"{NM}.Connection.Active", State=V("u", 2))
        else:
            remove(path)
    GLib.timeout_add(700, finish)
    return path


def pair(path, invocation):
    """As BlueZ does it: it asks who wants it whether it may."""
    def asked(_bus, result):
        try:
            bus.call_finish(result)
        except GLib.Error as error:
            invocation.return_dbus_error("org.bluez.Error.AuthenticationRejected", error.message)
            return
        change(path, "org.bluez.Device1", Paired=V("b", True))
        invocation.return_value(None)
    sender = invocation.get_sender()
    bus.call(sender, agents[sender], "org.bluez.Agent1", "RequestAuthorization", V("(o)", (path,)), None,
             Gio.DBusCallFlags.NONE, -1, None, asked)


def plug(name):
    drive, block = f"{UDISKS_PATH}/drives/{name}", f"{UDISKS_PATH}/block_devices/{name}"
    add(drive, **{f"{UDISKS}.Drive": {"ConnectionBus": V("s", "usb"), "Model": V("s", "DataTraveler 3.0"),
                                      "CanPowerOff": V("b", True)}})
    add(block, **{f"{UDISKS}.Block": {"Drive": V("o", drive), "IdLabel": V("s", name), "Size": V("t", 31_914_983_424)},
                  f"{UDISKS}.Filesystem": {"MountPoints": V("aay", [])}})


def sleep():
    """As logind does it: it tells, waits for who asked for a delay, sleeps for a second, and tells again."""
    def tell(is_going):
        objects[LOGIND_PATH][f"{LOGIND}.Manager"]["PreparingForSleep"] = V("b", is_going)
        bus.emit_signal(None, LOGIND_PATH, f"{LOGIND}.Manager", "PrepareForSleep", V("(b)", (is_going,)))

    def wait(count=[0]):
        count[0] += 1
        ready = select.select(delays, [], [], 0)[0]
        for each in ready:
            os.close(each)
            delays.remove(each)
        if delays and count[0] < 50:
            return True
        print("sleeps", "late" if delays else "in time", flush=True)
        GLib.timeout_add(1000, lambda: tell(False))
        return False
    tell(True)
    GLib.timeout_add(100, wait)


def call(_bus, _sender, path, interface, method, parameters, invocation):
    arguments = parameters.unpack()
    print(path.rsplit("/", 1)[-1], method, *arguments, flush=True)
    reply = None
    if method == "EnumerateDevices":
        reply = V("(ao)", ([BATTERY],))
    elif method == "EnableChargeThreshold":
        change(BATTERY, f"{UPOWER}.Device", ChargeThresholdEnabled=V("b", arguments[0]))
    elif method == "GetSettings":
        reply = V("(a{sa{sv}})", ({name: {key: value for key, value in setting.items() if key != "psk"}
                                   for name, setting in settings[path].items()},))
    elif method == "GetSecrets":
        reply = V("(a{sa{sv}})", ({"vpn": {"secrets": V("a{ss}", {"cert-pass": "kept"})}},))
    elif method == "ActivateConnection" and arguments[1] == CABLE:
        change(CABLE, f"{NM}.Device", State=V("u", 100))
        reply = V("(o)", ("/",))
    elif method == "ActivateConnection" and arguments[0] in settings and arguments[2] == "/":
        reply = V("(o)", (raise_tunnel(arguments[0]),))
    elif method == "DeactivateConnection":
        remove(arguments[0])
    elif method == "ActivateConnection":
        network = bytes(objects[arguments[2]][f"{NM}.AccessPoint"]["Ssid"].unpack())
        setting = arguments[0] if arguments[0] != "/" else next(
            each for each, value in settings.items()
            if "802-11-wireless" in value and bytes(value["802-11-wireless"]["ssid"].unpack()) == network)
        reply = V("(o)", (activate(setting, arguments[2]),))
    elif method == "AddAndActivateConnection2":
        network = bytes(objects[arguments[2]][f"{NM}.AccessPoint"]["Ssid"].unpack()).decode()
        security = arguments[0].get("802-11-wireless-security")
        setting = know(network, security.get("psk", "") if security else None)
        reply = V("(ooa{sv})", (setting, activate(setting, arguments[2]), {}))
    elif method == "Update" and "vpn" in arguments[0]:
        settings[path]["vpn"] = {key: V("s" if isinstance(value, str) else "a{ss}", value)
                                 for key, value in arguments[0]["vpn"].items()}
        bus.emit_signal(None, path, interface, "Updated", None)
    elif method == "Update":
        wanted = parameters.get_child_value(0)
        for index in range(wanted.n_children()):
            name = wanted.get_child_value(index).get_child_value(0).get_string()
            values = wanted.get_child_value(index).get_child_value(1)
            # As NetworkManager does it, the password that is not told stays.
            kept = {"psk": settings[path][name]["psk"]} if "psk" in settings[path].get(name, {}) else {}
            settings[path][name] = kept | {
                values.get_child_value(each).get_child_value(0).get_string():
                values.get_child_value(each).get_child_value(1).get_variant() for each in range(values.n_children())}
        bus.emit_signal(None, path, interface, "Updated", None)
    elif method == "Reapply":
        ip = settings[objects[objects[path][interface]["ActiveConnection"].get_string()][
            f"{NM}.Connection.Active"]["Connection"].get_string()]["ipv4"]
        is_manual = ip["method"].get_string() == "manual"
        change(ADDRESSES, f"{NM}.IP4Config", AddressData=ip["address-data"] if is_manual else GIVEN,
               Gateway=ip.get("gateway", V("s", "")) if is_manual else V("s", "192.168.1.1"))
    elif method == "Update2":
        reply = V("(a{sv})", ({},))
    elif method == "Delete":
        remove(path)
        del settings[path]
    elif method == "Disconnect" and path == CABLE:
        change(CABLE, f"{NM}.Device", State=V("u", 30))
    elif method == "Disconnect" and interface == f"{NM}.Device":
        leave()
    elif method == "RequestScan":
        def look():
            before = objects[WIFI][f"{NM}.Device.Wireless"]["LastScan"].get_int64()
            change(WIFI, f"{NM}.Device.Wireless", LastScan=V("x", before + 1))
        GLib.timeout_add(2500, look)
    elif method in ("StartDiscovery", "StopDiscovery"):
        def hear():
            for each in [each for each in objects if "/dev_" in each]:
                device = objects[each]["org.bluez.Device1"]
                if method == "StartDiscovery" and not device["Paired"].get_boolean():
                    change(each, "org.bluez.Device1", RSSI=V("n", -60))
                elif "RSSI" in device:
                    del device["RSSI"]
                    bus.emit_signal(None, each, PROPERTIES, "PropertiesChanged",
                                    V("(sa{sv}as)", ("org.bluez.Device1", {}, ["RSSI"])))
        GLib.timeout_add(600, hear)
    elif method == "RemoveDevice":
        remove(arguments[0])
    elif method == "RegisterAgent":
        agents[_sender] = arguments[0]
    elif method == "Mount":
        folder = f"/run/media/{path.rsplit('/', 1)[-1]}"
        change(path, interface, MountPoints=V("aay", [folder.encode() + b"\0"]))
        reply = V("(s)", (folder,))
    elif method == "Unmount":
        def finish():
            if path.endswith("Busy"):
                invocation.return_dbus_error(f"{UDISKS}.Error.DeviceBusy", "target is busy")
                return
            # It tells after it answers, as UDisks may.
            invocation.return_value(None)
            change(path, interface, MountPoints=V("aay", []))
        GLib.timeout_add(1500, finish)
        return
    elif method == "PowerOff":
        remove(path.replace("/drives/", "/block_devices/"))
        remove(path)
    elif method == "Suspend":
        sleep()
    elif method == "Inhibit":
        mine, theirs = os.pipe()
        delays.append(mine)
        files = Gio.UnixFDList.new_from_array([theirs])
        invocation.return_value_with_unix_fd_list(V("(h)", (0,)), files)
        return
    elif method == "Pair":
        pair(path, invocation)
        return
    elif method == "ServiceBrowserNew":
        # It tells before it answers, as Avahi may.
        for kind, name in ANNOUNCED:
            if kind == arguments[2]:
                for protocol in (0, 1):
                    bus.emit_signal(None, "/Client1/ServiceBrowser1", "org.freedesktop.Avahi.ServiceBrowser", "ItemNew",
                                    V("(iisssu)", (3, protocol, name, kind, "local", 0)))
        reply = V("(o)", ("/Client1/ServiceBrowser1",))
    elif method == "ResolveService":
        interface_, protocol, name, kind, domain = arguments[:5]
        texts = [text.encode() for text in ANNOUNCED[kind, name]]
        reply = V("(iissssisqaayu)", (interface_, protocol, name, kind, domain, "tv.local", 0, "192.168.1.50", 7000,
                                      texts, 0))
    elif method in ("Connect", "Disconnect"):
        def finish():
            if "Mouse" in objects[path][interface]["Alias"].get_string():
                invocation.return_dbus_error("org.bluez.Error.Failed", "br-connection-page-timeout")
                return
            change(path, interface, Connected=V("b", method == "Connect"))
            invocation.return_value(None)
        GLib.timeout_add(700, finish)
        return
    invocation.return_value(reply)


def listen(_channel, _condition):
    lines = os.read(0, 4096).decode().splitlines()
    for what, value in map(str.split, lines):
        if what == "battery":
            change(DISPLAY, f"{UPOWER}.Device", Percentage=V("d", float(value)))
        elif what == "plugged":
            change("/org/freedesktop/UPower", UPOWER, OnBattery=V("b", value == "0"))
            change(DISPLAY, f"{UPOWER}.Device", State=V("u", 2 if value == "0" else 1))
        elif what in ("connect", "disconnect"):
            # By its place in the list.
            change(f"{ADAPTER}/dev_{value}", "org.bluez.Device1", Connected=V("b", what == "connect"))
        elif what == "drain":
            change(f"{ADAPTER}/dev_0", "org.bluez.Battery1", Percentage=V("y", int(value)))
        elif what == "disk":
            plug(value)
    return bool(lines)


for path in ("/", "/org/freedesktop", UDISKS_PATH):
    xml = """<node><interface name="org.freedesktop.DBus.ObjectManager"><method name="GetManagedObjects">
<arg type="a{oa{sa{sv}}}" direction="out"/></method></interface></node>"""
    bus.register_object(path, Gio.DBusNodeInfo.new_for_xml(xml).interfaces[0],
                        lambda _b, _s, at, _i, _m, _p, invocation: invocation.return_value(V("(a{oa{sa{sv}}})", (
                            {each: value for each, value in objects.items() if manager(each) == at},))), None, None)
add("/org/freedesktop/UPower", **{UPOWER: {"OnBattery": V("b", True)}})
add(DISPLAY, **{f"{UPOWER}.Device": {
    "IsPresent": V("b", True), "Type": V("u", 2), "Percentage": V("d", 64), "State": V("u", 2),
    "TimeToEmpty": V("x", 15120), "TimeToFull": V("x", 4500)}})
add(BATTERY, **{f"{UPOWER}.Device": {
    "Type": V("u", 2), "PowerSupply": V("b", True), "Capacity": V("d", 86.9), "EnergyFull": V("d", 63.45),
    "EnergyFullDesign": V("d", 73), "ChargeCycles": V("i", 214), "EnergyRate": V("d", 9.27),
    "ChargeThresholdSupported": V("b", True), "ChargeThresholdEnabled": V("b", False),
    "ChargeEndThreshold": V("u", 80)}})
add("/org/freedesktop/UPower/PowerProfiles", **{PROFILES: {
    "ActiveProfile": V("s", "balanced"),
    "Profiles": V("aa{sv}", [{"Profile": V("s", name)} for name in ("power-saver", "balanced", "performance")])}})

MODELS = {"Auriculares": "bluetooth:v004Cp201Bd1000", "Control": "usb:v054Cp09CCd0100"}
points = []
for index, (network, strength, flags) in enumerate([
        ("Casa", 82, 0x100), ("Casa", 40, 0x100), ("Oficina", 58, 0x400), ("Café de la esquina", 71, 0),
        ("Vecino 5G", 44, 0x500), ("Empresa", 60, 0x200), ("Lejos", 12, 0x100), ("", 90, 0x100),
        # As in a building.
        *((f"Vecino {number}", 30, 0x100) for number in range(int(os.environ.get("NEIGHBORS", 0))))]):
    points.append(f"{NM_PATH}/AccessPoint/{index}")
    add(points[-1], **{f"{NM}.AccessPoint": {
        "Ssid": V("ay", network.encode()), "Strength": V("y", strength), "Flags": V("u", 1 if flags else 0),
        "WpaFlags": V("u", 0), "RsnFlags": V("u", flags), "Frequency": V("u", 2437 if strength < 50 else 5180)}})
home = know("Casa", "password")
know("Oficina", "old password")
add(NM_PATH, **{NM: {"WirelessEnabled": V("b", True)}})
GIVEN = V("aa{sv}", [{"address": V("s", "192.168.1.34"), "prefix": V("u", 24)}])
add(ADDRESSES, **{f"{NM}.IP4Config": {
    "AddressData": GIVEN, "Gateway": V("s", "192.168.1.1"),
    "NameserverData": V("aa{sv}", [{"address": V("s", "192.168.1.1")}])}})
add(f"{NM_PATH}/ActiveConnection/home", **{f"{NM}.Connection.Active": {"State": V("u", 2), "Connection": V("o", home)}})
add(WIFI, **{f"{NM}.Device": {"State": V("u", 100), "Ip4Config": V("o", ADDRESSES),
                              "ActiveConnection": V("o", f"{NM_PATH}/ActiveConnection/home")},
             f"{NM}.Device.Wireless": {"AccessPoints": V("ao", points), "ActiveAccessPoint": V("o", points[0]),
                                       "LastScan": V("x", 1)}})

WIRED = f"{NM_PATH}/Settings/wired"
settings[WIRED] = {"connection": {"type": V("s", "802-3-ethernet")}, "ipv4": {"method": V("s", "auto")}}
add(WIRED, **{f"{NM}.Settings.Connection": {"Unsaved": V("b", False)}})
add(f"{NM_PATH}/ActiveConnection/wired", **{f"{NM}.Connection.Active": {
    "State": V("u", 2), "Connection": V("o", WIRED)}})
add(CABLE, **{f"{NM}.Device": {"State": V("u", 100), "Ip4Config": V("o", ADDRESSES), "DeviceType": V("u", 1),
                               "ActiveConnection": V("o", f"{NM_PATH}/ActiveConnection/wired"),
                               "Interface": V("s", "enp3s0")},
              f"{NM}.Device.Wired": {"Speed": V("u", 1000)}})
for name, setting in (("Casa", {"connection": {"id": V("s", "Casa"), "type": V("s", "wireguard")}}),
                      ("Oficina", {"connection": {"id": V("s", "Oficina"), "type": V("s", "vpn")},
                                   "vpn": {"service-type": V("s", f"{NM}.openvpn"),
                                           "data": V("a{ss}", {"connection-type": "password-tls", "remote": "a"})}})):
    path = f"{NM_PATH}/Settings/vpn{name}"
    settings[path] = setting
    add(path, **{f"{NM}.Settings.Connection": {"Unsaved": V("b", False)}})

add("/org/bluez", org_bluez_AgentManager1={})
add(ADAPTER, org_bluez_Adapter1={"Powered": V("b", True), "PowerState": V("s", "on")})
for index, (alias, icon, connected, battery, paired) in enumerate([
        ("Auriculares", "audio-headset", True, 80, True), ("Mouse", "input-mouse", False, 0, True),
        ("Teclado", "input-keyboard", False, 45, True), ("Desconocido", "phone", False, 0, False),
        ("Parlante", "audio-card", False, 0, False), ("Control", "input-gaming", False, 55, True)]):
    device = {"Adapter": V("o", ADAPTER), "Alias": V("s", alias), "Name": V("s", alias), "Icon": V("s", icon),
              "Connected": V("b", connected), "Paired": V("b", paired), "Modalias": V("s", MODELS.get(alias, "")),
              "Address": V("s", f"38:18:4C:00:00:0{index}")}
    interfaces = {"org_bluez_Device1": device}
    if battery:
        interfaces["org_bluez_Battery1"] = {"Percentage": V("y", battery)}
    add(f"{ADAPTER}/dev_{index}", **interfaces)

add("/", org_freedesktop_Avahi_Server={})
add(LOGIND_PATH, **{f"{LOGIND}.Manager": {"PreparingForSleep": V("b", False)}})
add(f"{LOGIND_PATH}/session/auto", **{f"{LOGIND}.Session": {}})

for name in (UPOWER, PROFILES, NM, "org.bluez", LOGIND, UDISKS, "org.freedesktop.Avahi"):
    Gio.bus_own_name_on_connection(bus, name, Gio.BusNameOwnerFlags.NONE, None,
                                   lambda *_: sys.exit("A name is taken"))
GLib.io_add_watch(GLib.IOChannel.unix_new(0), GLib.IO_IN, listen)
GLib.MainLoop().run()
