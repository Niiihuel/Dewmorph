#!/usr/bin/python3
"""compositor.py: the socket of an aqua-tide that is not real, for the tests, in AQUA_SOCKET_PATH. It tells of some windows,
does what it is asked with them, and writes it to the standard output."""
import json
import os
import socketserver
import threading

windows = {number: {"id": number, "title": 'A "title" of {many', "app-id": application, "maximized": False,
                    "fullscreened": False, "minimized": False, "pid": 1}
           for number, application in ((7, "kitty"), (8, "org.example.Notes"), (9, "kitty"))}
focused = 7
listeners, lock = [], threading.Lock()


def tell(event, data):
    for listener in listeners:
        listener.write(json.dumps({"event": event, "data": data}).encode() + b"\n")
        listener.flush()


def leave(number):
    global focused
    focused = next((each for each, window in windows.items() if each != number and not window["minimized"]), None)
    tell("focused-window-changed", {"id": focused})


def do(request):
    if "action-on" in request:
        window = windows[request["action-on"]["window"]]
        key = {"maximize-window-to-edges": "maximized", "fullscreen-window": "fullscreened"}[request["action-on"]["action"]]
        window[key] = not window[key]
        tell("window-changed", window)
    elif isinstance(request["action"], dict):
        (action, arguments), = request["action"].items()
        number = arguments["window-id"]
        if action == "close-window":
            del windows[number]
            tell("window-closed", {"id": number})
        elif action == "minimize-window":
            windows[number]["minimized"] = True
            tell("window-changed", windows[number])
        else:
            raise KeyError(action)
        leave(number)


class Client(socketserver.StreamRequestHandler):
    def handle(self):
        for line in self.rfile:
            request = json.loads(line)
            print(json.dumps(request), flush=True)
            with lock:
                if request == "subscribe":
                    listeners.append(self.wfile)
                    tell("windows", windows)
                    tell("focused-window-changed", {"id": focused})
                    continue
                try:
                    do(request)
                    answer = "noop"
                except (KeyError, TypeError) as error:
                    answer = {"error": str(error)}
            self.wfile.write(json.dumps(answer, separators=(",", ":")).encode() + b"\n")


socketserver.ThreadingUnixStreamServer.daemon_threads = True
socketserver.ThreadingUnixStreamServer(os.environ["AQUA_SOCKET_PATH"], Client).serve_forever()
