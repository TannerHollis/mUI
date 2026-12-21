#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""The one table of the library's widgets and features, and what is made from it.

Each row has the feature's switch, what it needs, what it costs, and what it
does. This tool writes these files from the rows:

  include/mui/mui_features.h        the defaults, and what turns on what
  rt/src/mui_rt_tag_list.c          the runtime's tags, by number
  rt/tools/mui_rt_target_tables.c   the tags and the switches, between its markers
  docs/guide/11-choose-your-features.md   the tables of the guide, between its markers

To add a feature, add a row and run the tool. A test runs it with `--check`,
which fails if a file is out of date.

Usage:
  python tools/gen_features.py            write the files
  python tools/gen_features.py --check    change nothing, and fail if a file is stale
"""
import collections, os, re, sys

ROOT = os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))

# group: "widget", or the group of `mui_rt_target_switch_t`, or "video", which the target tables leave out
# needs: the switches that it can't work without, separated by spaces
# need, script: the bits of `mui_rt_target.h` that it allows, separated by spaces
# tags: the runtime's tags that make this widget
Feature = collections.namedtuple("Feature", "name group about needs need script tags engine default",
                                 defaults=("", "", "", "", 0, 1))
F = Feature

FEATURES = [
    F("LABEL", "widget", "Text", "", tags="label"),
    F("BUTTON", "widget", "A button", "", tags="button"),
    F("IMAGE", "widget", "An image", "", tags="image"),
    F("PANEL", "widget", "A box that holds other widgets", "", tags="panel"),
    F("SEPARATOR", "widget", "A line between widgets", "", tags="separator"),
    F("PROGRESS", "widget", "A progress bar", "", tags="progress"),
    F("SLIDER", "widget", "A slider", "", tags="slider"),
    F("TOGGLE", "widget", "An on/off switch", "", tags="toggle"),
    F("CHECKBOX", "widget", "A check box", "", tags="checkbox"),
    F("RADIO", "widget", "A radio button", "", tags="radio"),
    F("TEXTFIELD", "widget", "One line of text that the user edits", "", tags="textfield"),
    F("TEXTAREA", "widget", "Several lines of text that the user edits", "", tags="textarea"),
    F("KEYBOARD", "widget", "An on-screen keyboard", "", tags="keyboard"),
    F("LISTBOX", "widget", "A list that scrolls", "", tags="listbox"),
    F("COMBOBOX", "widget", "A list that drops down", "LISTBOX", tags="combobox"),
    F("ROLLER", "widget", "A wheel of choices", "", tags="roller"),
    F("SCROLLVIEW", "widget", "A view that scrolls its content", "", tags="scrollview"),
    F("SCROLLBAR", "widget", "A scroll bar", "", tags="scrollbar"),
    F("GRID", "widget", "Rows and columns of widgets", "", need="GRID_ITEM", tags="grid"),
    F("FLEX", "widget", "A row or a column that places its widgets", "", need="FLEX_ITEM", tags="row column"),
    F("TABVIEW", "widget", "Pages with tabs", "PANEL", tags="tabview tab"),
    F("DIALOG", "widget", "A message with buttons", "LABEL BUTTON", tags="dialog"),
    F("TOOLTIP", "widget", "A hint next to a widget", "", tags="tooltip"),
    F("ARC", "widget", "A round gauge or dial", "", tags="arc"),
    F("SPINNER", "widget", "A turning busy mark", "", tags="spinner"),
    F("CHART", "widget", "A chart of lines or bars", "", tags="chart"),

    F("STYLES", "display", "A style for each object, borders, gradients, text spacing, `class`, and themes", "",
      need="STYLE BORDER THEME"),
    F("SHADOW", "display", "Soft shadows: `shadow`", "STYLES", need="SHADOW"),
    F("OPACITY", "display", "Widgets that let what is behind them show: `opacity`", "", need="OPACITY"),
    F("AA", "display", "Smooth edges on rounded shapes and arcs", ""),
    F("ANIM", "display", "Animations, `animate()` in scripts, and fades between a widget's states", "",
      script="ANIM EASING"),
    F("FLICK", "display", "Lists and views that keep moving after a flick, and bounce at their ends", ""),
    F("GESTURES", "display", "Long press and swipe", ""),
    F("MULTITOUCH", "display", "A second finger, and pinch", ""),
    F("TOUCH_EXTRAS", "display", "Touches that pass labels, clicks that reach the parents, and `touch=\"pass\"`", "",
      need="TOUCH"),
    F("IMG_FORMATS", "display", "32-bit, palette, and transparent images", "IMAGE"),
    F("IMG_RLE", "display", "Run-length compressed images", "IMAGE"),
    F("IMG_SCALE", "display", "Scaled images", "IMAGE"),
    F("IMG_NINE", "display", "Nine-slice and tiled images", "IMAGE"),
    F("FONT_CACHE", "display", "A cache for fonts in external storage", ""),
    F("SCAN", "video", "Whole lines on request, for VGA, DVI, and bare RGB panels", default=0),

    F("PAGES", "runtime", "Screens from a bundle, `goto`, `back`, and `mui_rt_navigate()`", "", need="PAGES", engine=1),
    F("SCRIPTS", "runtime", "Scripts: `<script>`", "PAGES", need="SCRIPTS", engine=1),
    F("TIMERS", "runtime", "`after()`, `every()`, `cancel()`", "SCRIPTS", script="TIMERS"),
    F("FLOAT", "script", "The `float` type", "SCRIPTS", script="FLOAT"),
    F("STRINGS", "script", "`print`, `format`, `parse_int()`, and the string functions", "SCRIPTS", script="STRINGS"),
    F("TEMPLATES", "script", "`template()`, copies of a template, and their parts", "SCRIPTS", script="TEMPLATES"),
    F("ASSETS", "script", "`asset()` and the functions that read one", "SCRIPTS", script="ASSETS"),
]

# The order of the tags in the target tables, which tools show
TAGS = ("mui label button image panel separator progress slider toggle checkbox radio textfield listbox combobox scrollbar tooltip "
        "grid textarea arc spinner roller chart dialog tabview tab keyboard scrollview row column").split()



def sizes():
    """The bytes of flash and RAM that each switch saves when it is off, with what needs it, on a
    Cortex-M0+. `rt/tools/size_matrix.py singles --save` measures them and writes this file."""
    rows = {}
    for line in read("tools/feature_sizes.txt").splitlines():
        if line and not line.startswith("#"):
            name, flash, ram = line.split()
            rows[name] = int(flash), int(ram)
    lost = [f.name for f in FEATURES if f.name not in rows and f.group != "video"]
    if lost:
        sys.exit("tools/feature_sizes.txt has no row for: " + " ".join(lost))
    return rows


HEADER = "/* SPDX-License-Identifier: Apache-2.0 */\n/* Made by tools/gen_features.py from its table: change the table, not this file. */\n"


def in_order():
    """The features, each after the ones that it needs."""
    done, out = set(), []
    while len(out) < len(FEATURES):
        ready = [f for f in FEATURES if f.name not in done and all(n in done for n in f.needs.split())]
        if not ready:
            sys.exit("the needs of these features go in a circle: " + " ".join(f.name for f in FEATURES if f.name not in done))
        done.update(f.name for f in ready)
        out += ready
    return out


def features_h():
    out = [HEADER + """/* What is in your build. Each switch is 1 for in and 0 for out. Put your choices in
 * your own header, and give its name in `MUI_CONFIG_FILE`:
 *
 *   #define MUI_USE_CHART 0         leave one out, and keep the rest
 *
 * or list what you want:
 *
 *   #define MUI_USE_ALL 0
 *   #define MUI_USE_LABEL 1
 *   #define MUI_USE_COMBOBOX 1      this also turns on the list box
 *
 * A switch that you set to 1 turns on what it needs. A switch that you don't set
 * is on, unless `MUI_USE_ALL` is 0 or it needs one that is off. */
#ifndef MUI_FEATURES_H
#define MUI_FEATURES_H

/* ------------------------------------------- what your choices turn on */
"""]
    order = in_order()
    for f in reversed(order):
        if not f.needs:
            continue
        out.append("\n#if defined MUI_USE_%s && MUI_USE_%s\n" % (f.name, f.name))
        for n in f.needs.split():
            out.append("#ifndef MUI_USE_%s\n#define MUI_USE_%s 1\n#elif !MUI_USE_%s\n"
                       "#error \"MUI_USE_%s needs MUI_USE_%s, which you set to 0\"\n#endif\n" % (n, n, n, f.name, n))
        out.append("#endif\n")
    out.append("\n/* ------------------------------------------------------- the rest */\n\n"
               "/* The value of each switch that you don't set */\n#ifndef MUI_USE_ALL\n#define MUI_USE_ALL 1\n#endif\n")
    for f in order:
        out.append("\n/* %s */\n#ifndef MUI_USE_%s\n" % (f.about + (". It is off unless you turn it on." if not f.default else ""), f.name))
        if not f.default:
            out.append("#define MUI_USE_%s 0\n" % f.name)
        elif not f.needs:
            out.append("#define MUI_USE_%s MUI_USE_ALL\n" % f.name)
        else:
            # Plain numbers, so that a tool or a test can read the value of a switch as text
            out.append("#if MUI_USE_ALL && %s\n#define MUI_USE_%s 1\n#else\n#define MUI_USE_%s 0\n#endif\n"
                       % (" && ".join("MUI_USE_" + n for n in f.needs.split()), f.name, f.name))
        out.append("#endif\n")
    out.append("\n#endif\n")
    return "".join(out)


def bits(prefix, names):
    return " | ".join(prefix + n for n in names.split()) or "0"


def text(s):
    return '"%s"' % s.replace("\\", "\\\\").replace('"', '\\"')


def needs(f):
    return text(" ".join("MUI_USE_" + n for n in f.needs.split()))


def target_rows():
    size = sizes()
    by_tag = {t: f for f in FEATURES for t in f.tags.split()}
    missing = [t for t in TAGS if t != "mui" and t not in by_tag] + [t for t in by_tag if t not in TAGS]
    if missing:
        sys.exit("TAGS and the rows disagree about: " + " ".join(missing))
    out = ["static const mui_rt_target_tag_t g_tags[] = {\n", '    { "mui", "mui_rt_tag_mui", "", "", 0, 0 },\n']
    for t in TAGS[1:]:
        f = by_tag[t]
        first = f.tags.split()[0] == t                      # the switch's cost counts once
        out.append('    { "%s", "mui_rt_tag_%s", "MUI_USE_%s", %s, %d, %s },\n'
                   % (t, t, f.name, needs(f), size[f.name][0] if first else 0, bits("MUI_RT_NEED_", f.need)))
    out.append("};\n\nstatic const mui_rt_target_switch_t g_switches[] = {\n")
    for f in FEATURES:
        if f.group in ("widget", "video"):
            continue
        out.append('    { "MUI_USE_%s", "%s", %s, %s, %d, %d, %d, %s, %s },\n'
                   % (f.name, f.group, needs(f), text(f.about), size[f.name][0], size[f.name][1], f.engine,
                      bits("MUI_RT_NEED_", f.need), bits("MUI_RT_SCRIPT_", f.script)))
    out.append("};\n")
    return "".join(out)


GROUPS = [("widget", "Widgets", "Widget", "Tags"), ("display", "Looks, touch, images, and fonts", "Feature", ""),
          ("runtime", "Runtime", "Feature", ""), ("script", "Script features, which need `SCRIPTS`", "Feature", "")]


def guide():
    """The tables of the guide: each widget and feature, its switch, what it needs, and its flash."""
    size, out = sizes(), []
    for group, title, first, tags in GROUPS:
        out.append("\n### %s\n\n| %s | Switch |%s Flash saved |\n| --- | --- |%s ---: |\n"
                   % (title, first, " %s in a screen |" % tags if tags else "", " --- |" if tags else ""))
        for f in FEATURES:
            if f.group == group:
                also = [n for n in f.needs.split() if group != "script"]
                about = f.about + (". Needs %s." % " and ".join("`%s`" % n for n in also) if also else "")
                tag = " %s |" % ", ".join("`<%s>`" % t for t in f.tags.split()) if tags else ""
                out.append("| %s | `MUI_USE_%s` |%s %s bytes |\n" % (about, f.name, tag, format(size[f.name][0], ",")))
    return "".join(out) + "\n"


def tag_list():
    """The tag of each number, so that every widget of a build has its tag with no call."""
    out = [HEADER + """/* The built-in tags. One whose widget is off is NULL. */
#include "mui_rt_internal.h"

const mui_rt_tag_t *const mui_rt_tags[MUI_RT_TAG_COUNT] = {
    [MUI_RT_TAG_MUI] = &mui_rt_tag_mui,
"""]
    for f in FEATURES:
        if f.tags:
            out.append("#if MUI_USE_%s\n" % f.name)
            out += ["    [MUI_RT_TAG_%s] = &mui_rt_tag_%s,\n" % (t.upper(), t) for t in f.tags.split()]
            out.append("#endif\n")
    return "".join(out) + "};\n"


BEGIN, END = "/* begin gen_features.py */\n", "/* end gen_features.py */\n"
GUIDE = "docs/guide/11-choose-your-features.md"
MD_BEGIN, MD_END = "<!-- begin gen_features.py -->\n", "<!-- end gen_features.py -->\n"


def read(path):
    with open(os.path.join(ROOT, path), encoding="utf-8", newline="") as f:
        return f.read()


def main():
    check = sys.argv[1:] == ["--check"]
    if sys.argv[1:] and not check:
        sys.exit(__doc__)
    tables = read("rt/tools/mui_rt_target_tables.c").replace("\r\n", "\n")
    chapter = read(GUIDE).replace("\r\n", "\n")
    c, d = chapter.index(MD_BEGIN) + len(MD_BEGIN), chapter.index(MD_END)
    a, b = tables.index(BEGIN) + len(BEGIN), tables.index(END)
    files = {"include/mui/mui_features.h": features_h(), "rt/src/mui_rt_tag_list.c": tag_list(),
             "rt/tools/mui_rt_target_tables.c": tables[:a] + target_rows() + tables[b:],
             GUIDE: chapter[:c] + guide() + chapter[d:]}
    stale = 0
    for name, flash, ram in re.findall(r'\{ "(Minimal|Standard|Full)",.*?, (\d+), (\d+) \}', tables, re.S):
        if not re.search(r"\| %s \|.*\| %s bytes \| %s bytes \|" % (name, format(int(flash), ","), format(int(ram), ",")), chapter):
            sys.exit("%s: the sizes of %s aren't %s and %s any more" % (GUIDE, name, flash, ram))
    for path, new in files.items():
        old = read(path) if os.path.exists(os.path.join(ROOT, path)) else ""
        if old.replace("\r\n", "\n") == new:
            continue
        stale += 1
        if check:
            print("%s is out of date: run tools/gen_features.py" % path)
            continue
        with open(os.path.join(ROOT, path), "w", encoding="utf-8", newline="") as f:
            f.write(new.replace("\n", "\r\n") if "\r\n" in old else new)
        print("wrote " + path)
    if check and stale:
        sys.exit(1)
    if check:
        print("the generated files match the table of %d features" % len(FEATURES))


if __name__ == "__main__":
    main()
