#!/usr/bin/env python3
# Draws the symbols of the windows that the kit has not, as plain shapes, and writes them beside it. In points
# of a symbol of 15, with its line of 1.45.
import json
import math
from pathlib import Path

POINTS = 15
LINE = 1.45
CURVE = 0.5523


def box(x, y, width, height, radius):
    r = min(radius, width / 2, height / 2)
    c = r * (1 - CURVE)
    right, foot = x + width, y + height
    straight_x = right - 2 * r > x + 1e-6 or (right - r) > (x + r) + 1e-6
    straight_y = (foot - r) > (y + r) + 1e-6
    parts = [f"M{x + r:.4f} {y:.4f}"]
    if straight_x:
        parts.append(f"L{right - r:.4f} {y:.4f}")
    parts.append(f"C{right - c:.4f} {y:.4f} {right:.4f} {y + c:.4f} {right:.4f} {y + r:.4f}")
    if straight_y:
        parts.append(f"L{right:.4f} {foot - r:.4f}")
    parts.append(f"C{right:.4f} {foot - c:.4f} {right - c:.4f} {foot:.4f} {right - r:.4f} {foot:.4f}")
    if straight_x:
        parts.append(f"L{x + r:.4f} {foot:.4f}")
    parts.append(f"C{x + c:.4f} {foot:.4f} {x:.4f} {foot - c:.4f} {x:.4f} {foot - r:.4f}")
    if straight_y:
        parts.append(f"L{x:.4f} {y + r:.4f}")
    parts.append(f"C{x:.4f} {y + c:.4f} {x + c:.4f} {y:.4f} {x + r:.4f} {y:.4f} Z")
    return " ".join(parts)


# Each is filled by itself, so that they can be one over another.
def frame(x, y, width, height, radius, line=LINE):
    inside = box(x + line, y + line, width - 2 * line, height - 2 * line, max(0.0, radius - line))
    return box(x, y, width, height, radius) + " " + inside


def slanted(x1, y1, x2, y2, line=LINE):
    length = ((x2 - x1) ** 2 + (y2 - y1) ** 2) ** 0.5
    ux, uy = (x2 - x1) / length * line / 2, (y2 - y1) / length * line / 2
    k = CURVE
    points = [
        (x1 - uy, y1 + ux), (x2 - uy, y2 + ux),
        (x2 - uy + ux * k, y2 + ux + uy * k), (x2 + ux - uy * k, y2 + uy + ux * k), (x2 + ux, y2 + uy),
        (x2 + ux + uy * k, y2 + uy - ux * k), (x2 + uy + ux * k, y2 - ux + uy * k), (x2 + uy, y2 - ux),
        (x1 + uy, y1 - ux),
        (x1 + uy - ux * k, y1 - ux - uy * k), (x1 - ux + uy * k, y1 - uy - ux * k), (x1 - ux, y1 - uy),
        (x1 - ux - uy * k, y1 - uy + ux * k), (x1 - uy - ux * k, y1 + ux - uy * k), (x1 - uy, y1 + ux),
    ]
    p = [f"{x} {y}" for x, y in points]
    return (
        f"M{p[0]} L{p[1]} C{p[2]} {p[3]} {p[4]} C{p[5]} {p[6]} {p[7]} "
        f"L{p[8]} C{p[9]} {p[10]} {p[11]} C{p[12]} {p[13]} {p[14]} Z"
    )


def bar(x, y, width, height=LINE):
    return box(x, y, width, height, min(width, height) / 2)


# A wave around a middle, as far up as down.
def wave(x, y, radius, half=36, line=1.15):
    steps = [math.radians(half * (step / 8 - 1)) for step in range(17)]
    at = lambda angle, r: f"{x + r * math.cos(angle):.4f} {y + r * math.sin(angle):.4f}"
    outer = [at(angle, radius + line / 2) for angle in steps]
    inner = [at(angle, radius - line / 2) for angle in reversed(steps)]
    return "M" + " L".join(outer + inner) + " Z"


# Of the header, which shows how loud it is: the waves that are not reached are faint.
def speaker(waves):
    body = "M1 3.9 L3.7 3.9 L7.2 0.9 C7.7 0.5 8.5 0.7 8.5 1.4 L8.5 12.4 C8.5 13.1 7.7 13.3 7.2 12.9 L3.7 9.9 L1 9.9 C0.4 9.9 0 9.5 0 8.9 L0 4.9 C0 4.3 0.4 3.9 1 3.9 Z"
    return (19, 13.8), [body] + [
        (wave(7.5, 6.9, 4.4 + 3.25 * at), 0 if at < waves else 2) for at in range(3)
    ]


# The battery of an energy mode, with its outline faint.
def power(inside):
    return (18.8, 9.2), [(frame(0, 0, 16.8, 9.2, 2.6, 1.1), 1), ("M17.6 3 C18.9 3.5 18.9 5.7 17.6 6.2 Z", 1)] + inside


# What looks for something, with what is in it.
def glass(inside):
    return [frame(0, 0, 14, 14, 7), slanted(12, 12, 16, 16, 1.9)] + inside


# A part with a number is as faint as its level says.
SYMBOLS = {
    "header.speaker.1": speaker(1),
    "header.speaker.2": speaker(2),
    "header.speaker.3": speaker(3),
    "header.power.automatic": power([box(2, 2, 12.8, 5.2, 1.2)]),
    "header.power.low": power([box(2, 2, 3, 5.2, 1)]),
    "header.power.high": power(
        [f"M{x} 2.4 L{x + 3.8} 4.6 L{x} 6.8 Z" for x in (2.8, 6.6, 10.4)]
    ),
    "header.lock": (
        (8.6, 12.4),
        [
            box(0, 5.4, 8.6, 7, 1.5),
            "M1.5 5.5 L1.5 2.9 C1.5 1.2 2.7 0 4.3 0 C5.9 0 7.1 1.2 7.1 2.9 L7.1 5.5 L5.9 5.5 L5.9 3 "
            "C5.9 1.9 5.3 1.2 4.3 1.2 C3.3 1.2 2.7 1.9 2.7 3 L2.7 5.5 Z",
        ],
    ),
    "header.play": ((14.2, 14.2), [frame(0, 0, 14.2, 14.2, 7.1, 1.2), "M5 4.4 C5 4 5.3 3.9 5.6 4.1 L9.8 6.7 C10.1 6.9 10.1 7.3 9.8 7.5 L5.6 10.1 C5.3 10.3 5 10.2 5 9.8 Z"]),
    "header.display": (
        (16.5, 14.2),
        [
            frame(0, 0, 16.5, 11.7, 1.7, 1.15), (box(1.15, 1.15, 14.2, 9.4, 0.6), 2),
            box(6, 11.5, 4.5, 2, 0), box(5.4, 13.1, 5.7, 1.1, 0.4),
        ],
    ),
    "view.icons": ((15.2, 15.2), [frame(x, y, 6.7, 6.7, 1.7) for x in (0, 8.5) for y in (0, 8.5)]),
    "view.list": (
        (16.6, 11.6),
        [box(0, y, 2.2, 2.2, 1.1) for y in (0, 4.7, 9.4)] + [bar(4.2, y + 0.4, 12.4) for y in (0, 4.7, 9.4)],
    ),
    "view.columns": (
        (19.4, 15.4), [frame(0, 0, 19.4, 15.4, 2.8)] + [box(x, 0.5, LINE, 14.4, 0) for x in (5.95, 12)]
    ),
    "view.gallery": (
        (18.8, 14.8), [frame(0, 0, 18.8, 10.6, 2.4)] + [box(0.2 + 4 * x, 12.3, 2.5, 2.5, 0.6) for x in range(5)]
    ),
    "view.group": (
        (18, 17.2),
        [bar(0, y, 18, 1.2) for y in (0, 9.5)]
        + [frame(x, y, 4.9, 4.9, 1.3, 1.2) for x in (0, 6.55, 13.1) for y in (2.8, 12.3)],
    ),
    # The same one, and what says that it has a menu.
    "view.group.menu": ((31.2, 17.2), []),
    # The ends of the slider of the glass: one that is seen through, and one that is not.
    "glass.clear": ((16, 12.6), [frame(0, 0, 12.6, 9.4, 1.9, 1.1), frame(3, 3.2, 13, 9.4, 4.7, 1.1)]),
    "glass.tinted": (
        (16, 12.6),
        [
            "M1.9 0 L10.7 0 C11.75 0 12.6 0.85 12.6 1.9 L12.6 2.3 L7.7 2.3 C4.6 2.3 2.1 4.8 2.1 7.9 L2.1 9.4 L1.9 9.4 "
            "C0.85 9.4 0 8.55 0 7.5 L0 1.9 C0 0.85 0.85 0 1.9 0 Z",
            box(3, 3.2, 13, 9.4, 4.7),
        ],
    ),
    "xmark.octagon": (
        (16.6, 16.6),
        [
            *(slanted(*side, 1.3) for side in zip(
                (5.1, 11.5, 15.9, 15.9, 11.5, 5.1, 0.7, 0.7), (0.7, 0.7, 5.1, 11.5, 15.9, 15.9, 11.5, 5.1),
                (11.5, 15.9, 15.9, 11.5, 5.1, 0.7, 0.7, 5.1), (0.7, 5.1, 11.5, 15.9, 15.9, 11.5, 5.1, 0.7),
            )),
            slanted(5.7, 5.7, 10.9, 10.9, 1.3), slanted(10.9, 5.7, 5.7, 10.9, 1.3),
        ],
    ),
    "ellipsis.circle.menu": (
        (29.6, 17),
        [
            frame(0, 0, 17, 17, 8.5), *(box(x, 7.45, 2.1, 2.1, 1.05) for x in (3.7, 7.45, 11.2)),
            slanted(23.1, 7.1, 26.1, 10.1), slanted(29.1, 7.1, 26.1, 10.1),
        ],
    ),
    "ellipsis.circle": (
        (17, 17),
        [frame(0, 0, 17, 17, 8.5, 1.2), *(box(x, 7.5, 2, 2, 1) for x in (3.9, 7.5, 11.1))],
    ),
    "calculator.keys": (
        (13.2, 17.2),
        [
            frame(0, 0, 13.2, 17.2, 2.6, 1.3), box(3, 3, 7.2, 2.7, 0.7),
            *(box(x, y, 1.8, 1.8, 0.9) for x in (3, 5.7, 8.4) for y in (7.2, 9.9, 12.6)),
        ],
    ),
    "minus.magnifyingglass": ((17, 17), glass([slanted(4.5, 7, 9.5, 7)])),
    "1.magnifyingglass": (
        (17, 17), glass([slanted(7.3, 4.3, 7.3, 9.8, 1.3), slanted(5.9, 5.3, 7.3, 4.3, 1.3)])
    ),
    "plus.magnifyingglass": ((17, 17), glass([slanted(4.5, 7, 9.5, 7), slanted(7, 4.5, 7, 9.5)])),
    "rotate.left": (
        (16.5, 17.6),
        [
            frame(0, 4.4, 13, 13.2, 2.6),
            # Over the corner, as it goes around it.
            slanted(8.4, 1.2, 12.2, 1.2), slanted(12.2, 1.2, 14.9, 3.4), slanted(14.9, 3.4, 15.4, 6.4),
            slanted(8.4, 1.2, 10.4, 0.7), slanted(8.4, 1.2, 9.6, 3.2),
        ],
    ),
    "pencil.tip.circle": (
        (17, 17),
        [
            frame(0, 0, 17, 17, 8.5),
            slanted(5.4, 12.2, 8.5, 4.4), slanted(8.5, 4.4, 11.6, 12.2), slanted(6.3, 10, 10.7, 10),
            box(7.7, 4.2, 1.6, 3, 0.8),
        ],
    ),
    "info.letter": (
        (8, 15),
        [box(2.7, 0, 2.6, 2.6, 1.3), bar(3.2, 5, 1.7, 9.4), bar(0.8, 5, 4.1, 1.5), bar(0, 13.5, 8, 1.5)],
    ),
    "sidebar.menu": (
        (32.8, 15.4),
        [
            frame(0, 0, 19.4, 15.4, 2.8), box(6.4, 0.5, LINE, 14.4, 0),
            *(bar(2.5, y, 2.6, 1) for y in (3.4, 5.9, 8.4)),
            slanted(26.3, 6.3, 29.3, 9.3), slanted(32.3, 6.3, 29.3, 9.3),
        ],
    ),
    "arrow.down.circle": (
        (16.6, 16.6),
        [
            frame(0, 0, 16.6, 16.6, 8.3),
            slanted(8.3, 4.6, 8.3, 11.8),
            slanted(5.3, 8.9, 8.3, 11.9),
            slanted(11.3, 8.9, 8.3, 11.9),
        ],
    ),
    "menubar.dock.rectangle": (
        (19, 15), [frame(0, 0, 19, 15, 2.8), box(0.7, 3.2, 17.6, 1.1, 0), box(3.6, 9.9, 11.8, 2.2, 0.5)]
    ),
    "awake.laptop.idle": (
        (18.0, 12.6),
        [
            frame(1.6, 0.4, 14.8, 10.2, 2.2, 1.35),
            box(0.0, 10.8, 18.0, 1.6, 0.8),
            bar(5.3, 5.2, 2.6, 1.25),
            bar(10.1, 5.2, 2.6, 1.25),
        ],
    ),
    "awake.laptop.active": (
        (18.0, 12.6),
        [
            box(1.6, 0.4, 14.8, 10.6, 2.2)
            + " "
            + box(5.4, 3.2, 2.2, 4.5, 1.1)
            + " "
            + box(10.4, 3.2, 2.2, 4.5, 1.1),
            box(0.0, 10.8, 18.0, 1.6, 0.8),
        ],
    ),
}


SYMBOLS["view.group.menu"][1].extend(
    SYMBOLS["view.group"][1] + [slanted(24.7, 7.2, 27.7, 10.2), slanted(30.7, 7.2, 27.7, 10.2)]
)


# The kit has the foot of a symbol at zero.
def scaled(path, factor, height):
    parts = []
    for part in split(path):
        numbers = [float(number) for number in part[1:].split()]
        placed = (height - number if index % 2 else number for index, number in enumerate(numbers))
        parts.append(part[0] + " ".join(f"{number * factor:.4f}" for number in placed))
    return " ".join(parts)


def split(path):
    part = ""
    for character in path:
        if character.isalpha() and part:
            yield part
            part = ""
        part += character
    yield part


for name, ((width, height), shapes) in SYMBOLS.items():
    variants = []
    for scale, size in (("small", 0.78), ("medium", 1.0), ("large", 1.27)):
        factor = size / POINTS
        content = [round(width * factor, 4), round(height * factor, 4)]
        variants.append(
            {
                "weight": "regular",
                "scale": scale,
                "contentSize": content,
                "alignmentRect": [0, 0, *content],
                # In the middle of a capital letter.
                "baselineOffset": round((content[1] - 0.705) / 2, 4),
                "layers": [
                    {"path": scaled(shape, factor, height), "operation": "fill", "fillRule": "evenOdd"}
                    | ({"level": level} if level else {})
                    for shape, level in (each if isinstance(each, tuple) else (each, 0) for each in shapes)
                ],
            }
        )
    drawing = {"name": name, "source": "Dewmorph", "variants": variants}
    Path(__file__).with_name(name + ".json").write_text(json.dumps(drawing, separators=(",", ":")) + "\n")
