#!/usr/bin/python3
"""compositor.py: the sockets of a compositor that is not real, for the tests: of aqua-tide in AQUA_SOCKET_PATH, or of
Hyprland in the folder of HYPRLAND_INSTANCE_SIGNATURE. It tells of some windows, does what it is asked with them, and
writes it to the standard output."""
import json
import os
import re
import socketserver
import threading

windows = {number: {"class": name, "title": 'A "title" of [{many', "zoomed": False, "full": False, "minimized": False}
           for number, name in ((7, "kitty"), (8, "org.example.Notes"), (9, "kitty"))}
focused = 7
# The workspaces, with the screen of each, and the one in use.
places, place = {1: "HEADLESS-1", 2: "HEADLESS-1", 3: "HEADLESS-2"}, 1
listeners, lock = [], threading.Lock()
hyprland = "HYPRLAND_INSTANCE_SIGNATURE" in os.environ


def describe(number):
    window = windows[number]
    if hyprland:
        return {"address": f"0x{number:x}", "mapped": True, "workspace": {"id": 1, "name": "1"}, "class": window["class"],
                "title": window["title"], "fullscreen": 2 if window["full"] else int(window["zoomed"])}
    return {"id": number, "app-id": window["class"], "title": window["title"], "maximized": window["zoomed"],
            "fullscreened": window["full"], "minimized": window["minimized"]}


def tell(line):
    for listener in listeners:
        listener.write(line.encode() + b"\n")
        listener.flush()


def event(name, data):
    tell(json.dumps({"event": name, "data": data}))


def do(action, number):
    """What both can do, and what each tells of it."""
    global focused
    window = windows[number]
    if action in ("zoomed", "full"):
        window[action] = not window[action]
        tell(f"fullscreen>>{int(window[action])}") if hyprland else event("window-changed", describe(number))
        return
    if action == "focus":
        focused = number
        tell(f"activewindowv2>>{number:x}") if hyprland else event("focused-window-changed", {"id": number})
        return
    if action == "close":
        del windows[number]
        tell(f"closewindow>>{number:x}") if hyprland else event("window-closed", {"id": number})
    elif action == "minimize":
        window["minimized"] = True
        event("window-changed", describe(number))
    focused = next((each for each, other in windows.items() if each != number and not other["minimized"]), None)
    if hyprland:
        tell(f"activewindow>>{windows[focused]['class']},A title" if focused else "activewindow>>,")
        tell(f"activewindowv2>>{focused:x}" if focused else "activewindowv2>>")
    else:
        event("focused-window-changed", {"id": focused})


class AquaTide(socketserver.StreamRequestHandler):
    def handle(self):
        for line in self.rfile:
            request = json.loads(line)
            print(json.dumps(request), flush=True)
            with lock:
                if request == "subscribe":
                    listeners.append(self.wfile)
                    event("windows", {each: describe(each) for each in windows})
                    event("focused-window-changed", {"id": focused})
                    continue
                if "action-on" in request:
                    asked = request["action-on"]
                    do({"maximize-window-to-edges": "zoomed", "fullscreen-window": "full"}[asked["action"]],
                       asked["window"])
                elif isinstance(request["action"], dict):
                    (action, arguments), = request["action"].items()
                    do({"close-window": "close", "minimize-window": "minimize", "focus-window": "focus"}[action], arguments["window-id"])
            self.wfile.write(b'"noop"\n')


class HyprlandEvents(socketserver.StreamRequestHandler):
    def handle(self):
        listeners.append(self.wfile)
        self.rfile.read()


class HyprlandRequests(socketserver.BaseRequestHandler):
    def handle(self):
        global place
        request = self.request.recv(8192).decode()
        with lock:
            answer = "unknown request"
            if request == "j/clients":
                answer = json.dumps([describe(each) for each in windows], indent=4)
            elif request == "j/activewindow":
                answer = json.dumps(describe(focused) if focused else {})
            elif request == "j/workspaces":
                answer = json.dumps([{"id": each, "name": str(each), "monitor": screen}
                                     for each, screen in places.items()])
            elif request == "j/activeworkspace":
                answer = json.dumps({"id": place, "name": str(place), "monitor": places[place]})
            elif request == "j/monitors":
                answer = json.dumps([{"name": screen, "activeWorkspace": {"id": place if places[place] == screen else each}}
                                     for screen, each in (("HEADLESS-1", 1), ("HEADLESS-2", 3))])
            elif asked := re.fullmatch(r"dispatch hl\.dsp\.focus\(\{ workspace = (\d) \}\)", request):
                place = int(asked[1])
                tell(f"focusedmonv2>>{places[place]},{place}")
                answer = "ok"
            elif asked := re.fullmatch(r'dispatch hl\.dsp\.window\.(close|fullscreen)\(\{ window = "address:0x(\w+)"'
                                       r'(?:, mode = "(maximized|fullscreen)", action = "toggle")? \}\)', request):
                print(request, flush=True)
                do({None: "close", "maximized": "zoomed", "fullscreen": "full"}[asked[3]], int(asked[2], 16))
                answer = "ok"
            elif asked := re.fullmatch(r'dispatch hl\.dsp\.focus\(\{ window = "address:0x(\w+)" \}\)', request):
                print(request, flush=True)
                do("focus", int(asked[1], 16))
                answer = "ok"
            else:
                print("unknown:", request, flush=True)
        self.request.sendall(answer.encode())


Server = socketserver.ThreadingUnixStreamServer
Server.daemon_threads = True
if hyprland:
    folder = f"{os.environ['XDG_RUNTIME_DIR']}/hypr/{os.environ['HYPRLAND_INSTANCE_SIGNATURE']}"
    os.makedirs(folder)
    threading.Thread(target=Server(f"{folder}/.socket.sock", HyprlandRequests).serve_forever, daemon=True).start()
    Server(f"{folder}/.socket2.sock", HyprlandEvents).serve_forever()
else:
    Server(os.environ["AQUA_SOCKET_PATH"], AquaTide).serve_forever()
