#!/usr/bin/env python3
"""The screen of the loader study, written three ways: today's compiled screen
(MUV1), and the two formats of the prototype (MUV2, format 1 and 2). This is
the part of Studio that the prototype needs. See docs/LOADER_STUDY.md.

  python screens.py OUT_DIR      writes OUT_DIR/screen.h
"""
import os, struct, sys, zlib

# (tag, attributes, children). The text of a label or button is "text".
SCREEN = ("mui", {}, [
    ("panel", dict(x=0, y=0, w=128, h=64, bg=0x204060, radius=4, border=1, id="main"), [
        ("label", dict(x=2, y=2, id="title", color=0xFFFFFF, text="Settings"), []),
        ("button", dict(x=2, y=14, w=60, h=14, id="ok", onclick="on_ok", bg=0x00AA00, text="OK"), []),
        ("button", dict(x=66, y=14, id="cancel", onclick="on_cancel", hidden=True, text="Cancel"), []),
        ("panel", dict(x=2, y=32, w=120, h=28, bg=0x102030), [
            ("label", dict(x=2, y=2, id="status", text="Ready"), []),
            ("label", dict(x=2, y=14, disabled=True, text="Idle", align="center"), []),
        ]),
    ]),
])

TAGS = ["mui", "panel", "label", "button"]          # the number of each tag
ALIGN = {"left": 0, "center": 1, "right": 2}
THEME_TEXT = 0x1E242E           # the text color of the firmware's default theme
STYLE_KEYS = ("bg", "color", "radius", "border", "border-color", "shadow")


def muv1(tree):
    """Today's format: the parser's events as records, with a CRC."""
    recs = bytearray()

    def rec(kind, data):
        recs.extend(struct.pack("<BH", kind, len(data)) + data)

    def walk(node):
        tag, a, kids = node
        attrs = []
        for k, v in a.items():
            if k == "text":
                continue
            if isinstance(v, bool):
                v = "true"
            elif k in ("bg", "color"):
                v = "#%06x" % v
            attrs.append((k, str(v)))
        data = bytes([len(attrs)]) + tag.encode() + b"\0"
        for k, v in attrs:
            data += k.encode() + b"\0" + v.encode() + b"\0"
        rec(1, data)
        if "text" in a:
            rec(2, a["text"].encode())
        for k in kids:
            walk(k)
        rec(3, b"")

    walk(tree)
    return b"MUV1" + bytes([1, 0, 0, 0]) + struct.pack("<II", 16 + len(recs), zlib.crc32(recs)) + bytes(recs)


def parts(tag, a, inherited):
    """What Studio resolves for one element: arguments, rectangle, flags, style, id, handlers.
    `inherited` is the text color and border width that the element gets from its
    parent; Studio follows them down the tree, as the device does today."""
    args = b""
    if tag == "mui":
        args = bytes([255])                             # no theme
    elif tag == "panel":
        args = bytes([0])                               # bg is not "none"
    elif tag == "label":
        args = a["text"].encode() + b"\0" + bytes([ALIGN[a.get("align", "left")], 0])
    elif tag == "button":
        args = a["text"].encode() + b"\0"
    mask, rect = 0, b""
    for i, k in enumerate("xywh"):
        if k in a:
            mask |= 1 << i
            rect += struct.pack("<h", a[k])
    flags = (1 if a.get("hidden") else 0) | (2 if a.get("disabled") else 0)
    smask, style = 0, b""
    if "bg" in a and tag != "panel":
        smask |= 0x01; style += struct.pack("<I", a["bg"])
    if "bg" in a and tag == "panel":
        smask |= 0x02; style += struct.pack("<I", a["bg"])
    if "color" in a:
        smask |= 0x04; style += struct.pack("<I", a["color"])
        if tag == "button":
            smask |= 0x08; style += struct.pack("<I", a["color"])
    if "radius" in a:
        smask |= 0x10; style += bytes([a["radius"]])
    text = a.get("color", inherited["text"])
    border = a.get("border", inherited["border"])
    if any(k in a for k in STYLE_KEYS):
        # today the device sets the border color to the element's own text color when there is a border
        inherited = dict(text=text, border=border)
        smask |= 0x20; style += bytes([border]) + struct.pack("<I", a.get("border-color", text if border else 0))
    ident = a["id"].encode() + b"\0" if "id" in a else None
    hand = None
    if any(k in a for k in ("onclick", "onchange", "onsubmit")):
        hand = b"".join(a.get(k, "").encode() + b"\0" for k in ("onclick", "onchange", "onsubmit"))
    return args, mask, rect, flags, (bytes([smask]) + style if smask else None), ident, hand, inherited


def muv2(tree, form):
    out = bytearray()
    cur = [1]                                           # open elements, with the document's root

    def walk(node, level, inherited):
        tag, a, kids = node
        args, mask, rect, flags, style, ident, hand, inherited = parts(tag, a, inherited)
        if form == 1:
            full = b"".join(struct.pack("<h", a.get(k, 0)) for k in "xywh")
            f = flags | (4 if style else 0) | (8 if ident else 0) | (16 if hand else 0) | (mask << 8)
            body = bytes([TAGS.index(tag), cur[0] - (level + 1)]) + struct.pack("<H", f) + full + args
            body += (style or b"") + (ident or b"") + (hand or b"")
            out.extend(struct.pack("<H", 2 + len(body)) + body)
            cur[0] = level + 2
        else:
            def op(code, data):
                out.extend(bytes([code, len(data)]) + data)
            op(1, bytes([TAGS.index(tag)]) + args)
            if mask:
                op(2, bytes([mask]) + rect)
            if flags:
                op(3, bytes([flags]))
            if style:
                op(4, style)
            if ident:
                op(5, ident)
            if hand:
                op(6, hand)
        for k in kids:
            walk(k, level + 1, inherited)
        if form == 2:
            out.extend(bytes([7, 0]))

    walk(tree, 0, dict(text=THEME_TEXT, border=0))
    return b"MUV2" + bytes([form, 0, 0, 0]) + struct.pack("<II", 16 + len(out), 0) + bytes(out)


def c_array(name, data):
    rows = [", ".join(str(b) for b in data[i:i + 20]) for i in range(0, len(data), 20)]
    return "static const uint8_t %s[%d] = {\n    %s,\n};\n" % (name, len(data), ",\n    ".join(rows))


def main():
    out = sys.argv[1]
    os.makedirs(out, exist_ok=True)
    text = "/* Written by screens.py */\n#include <stdint.h>\n"
    text += c_array("k_muv1", muv1(SCREEN)) + c_array("k_muv2_1", muv2(SCREEN, 1)) + c_array("k_muv2_2", muv2(SCREEN, 2))
    open(os.path.join(out, "screen.h"), "w").write(text)
    for name, data in (("MUV1", muv1(SCREEN)), ("MUV2 format 1", muv2(SCREEN, 1)), ("MUV2 format 2", muv2(SCREEN, 2))):
        print("%-14s %4d bytes" % (name, len(data)))


if __name__ == "__main__":
    main()
