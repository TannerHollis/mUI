#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Measures what the runtime costs on a Cortex-M0+, and writes the tables of
docs/RUNTIME_SIZE_BREAKDOWN.md.

One command does all of it:

  python rt/tools/size_breakdown.py --gcc-prefix PATH/arm-none-eabi- --out DIR

The prefix may come from MUI_ARM_GCC_PREFIX. The tool builds `tests/arm_sc`
(the scripted firmware of the size tests) four times, and `tests/arm_all`
(every tag registered) once for each switch turned off alone. It writes
`DIR/breakdown.md`. Every build uses `-Os`, `-ffunction-sections`,
`-fdata-sections`, and `--gc-sections`. Nothing is estimated.
"""
import argparse, collections, concurrent.futures as cf, glob, os, re, subprocess, sys, tempfile

ROOT = os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", ".."))
LEAN = ["MUI_SC_ASSETS", "MUI_RT_PROPS_EXTRA", "MUI_RT_WATCH", "MUI_RT_THEME", "MUI_CFG_PANEL_NONE",
        "MUI_CFG_TOUCH_THROUGH", "MUI_CFG_CLICK_UP", "MUI_CFG_SLIDE_OFF"]


def sources(engine=True):
    files = sorted(glob.glob(ROOT + "/src/*.c") + glob.glob(ROOT + "/src/widgets/*.c") + glob.glob(ROOT + "/rt/src/*.c"))
    files = [f for f in files if not f.endswith(("mui_rt_target_tables.c", "mui_rt_schema.c", "mui_rt_lang.c", "mui_xml.c"))]
    if engine:
        files += [ROOT + "/rt/sc/mui_rt_sc.c", ROOT + "/rt/sc/mui_sc_vm.c"]
    return files


def gcc_flags(defs, extra=()):
    return (["-mcpu=cortex-m0plus", "-mthumb", "-Os", "-std=gnu11", "-ffunction-sections", "-fdata-sections", "-w",
             "-I" + ROOT + "/include", "-I" + ROOT + "/rt/include", "-I" + ROOT + "/rt/sc", "-DMUI_CFG_STDLIB_ALLOC=0",
             "-DMUI_RT_MEM_PROFILE=MUI_RT_MEM_CONSTRAINED"] +
            ["-D%s=%s" % (k, v) for k, v in defs.items()] + list(extra))


def build(work, name, firmware, defs, prefix, engine=True, replace=None):
    """Builds one firmware. Returns (flash, ram, text, map path, elf path) or an error string."""
    d = os.path.join(work, name)
    os.makedirs(d, exist_ok=True)
    flags = gcc_flags(defs)
    objs = []
    for src in sources(engine) + [ROOT + "/" + firmware]:
        if replace and os.path.basename(src) in replace:
            src = replace[os.path.basename(src)]
        obj = os.path.join(d, os.path.basename(src) + ".o")
        p = subprocess.run([prefix + "gcc"] + flags + ["-c", src, "-o", obj], capture_output=True, text=True)
        if p.returncode:
            return "compile %s: %s" % (os.path.basename(src), (p.stderr.strip().splitlines() or ["?"])[0][:120])
        objs.append(obj)
    elf, mp = os.path.join(d, "fw.elf"), os.path.join(d, "fw.map")
    p = subprocess.run([prefix + "gcc", "-mcpu=cortex-m0plus", "-mthumb", "-Os", "-Wl,--gc-sections", "--specs=nosys.specs",
                        "--specs=nano.specs", "-Wl,-Map=" + mp] + objs + ["-lm", "-o", elf], capture_output=True, text=True)
    if p.returncode:
        undefined = re.findall(r"undefined reference to `(\w+)'", p.stderr)
        return "link: " + (undefined[0] if undefined else p.stderr.strip()[:100])
    size = subprocess.run([prefix + "size", elf], capture_output=True, text=True).stdout.splitlines()[1].split()
    text, data, bss = (int(v) for v in size[:3])
    # The features' static blocks (`g_mui_screen` and the others) and the
    # firmware's heap (`g_mui_pool`) are the memory that the library takes: the
    # implementer sizes them, so the RAM and the bss leave them out.
    out = subprocess.run([prefix + "nm", "-S", elf], capture_output=True, text=True).stdout
    pool = sum(int(m.group(1), 16) for m in re.finditer(r"^[0-9a-f]+ ([0-9a-f]+) [bBdD] g_mui_(?:pool|work|screen|image|display|storage|script)$", out, re.M))
    return dict(flash=text + data, ram=data + bss - pool, text=text, data=data, bss=bss - pool, pool=pool, map=mp, elf=elf)


MERGED = "strings of all files, merged"


def parse_map(path):
    """Bytes of each input file, split into code, constants, data, and bss.

    The linker merges equal strings of all files, so the map gives no true size
    for one file's strings. This puts them in one row: the size of the output
    `.rodata` less the other constants in it."""
    text = open(path, errors="ignore").read()
    text = text[text.index("Linker script and memory map"):]
    per = collections.defaultdict(lambda: collections.Counter())
    section = None
    rodata_out, other_const = 0, 0
    for line in text.splitlines():
        m = re.match(r"^\.rodata\s+0x[0-9a-f]+\s+(0x[0-9a-f]+)", line)
        if m:
            rodata_out = int(m[1], 16)
            continue
        m = re.match(r"^ (\.[\w.$]+)\s*$", line)
        if m:
            section = m[1]
            continue
        m = re.match(r"^ (\.[\w.$]+)\s+(0x[0-9a-f]+)\s+(0x[0-9a-f]+)\s+(\S+)", line)
        if m:
            name, addr, size, obj = m[1], int(m[2], 16), int(m[3], 16), m[4]
        else:
            m = re.match(r"^\s+(0x[0-9a-f]+)\s+(0x[0-9a-f]+)\s+(\S+)", line)
            if not (m and section):
                continue
            name, addr, size, obj = section, int(m[1], 16), int(m[2], 16), m[3]
            section = None
        if not size:
            continue
        if ".str1." in name or name.endswith(".str1"):
            continue                                    # counted at the end
        if name.startswith(".rodata"):
            other_const += size
        obj = obj.replace("\\", "/")
        obj = obj.split("/")[-1]
        obj = re.sub(r"\.c\.o$|\.o$", "", obj) if "(" not in obj else obj
        kind = ("code" if name.startswith((".text", ".init", ".fini")) else "const" if name.startswith((".rodata", ".ARM.exidx", ".eh_frame"))
                else "data" if name.startswith(".data") else "bss" if name.startswith((".bss", "COMMON")) else None)
        if kind:
            per[obj][kind] += size
    per[MERGED]["const"] = rodata_out - other_const
    return per


def symbols(elf, prefix, limit=40):
    out = subprocess.run([prefix + "nm", "-S", "--size-sort", "-C", elf], capture_output=True, text=True).stdout
    rows = []
    for line in out.splitlines():
        p = line.split(None, 3)
        if len(p) == 4 and p[2] in "tTrRdDbB" and p[3] not in ("g_mui_pool", "g_mui_work", "g_mui_screen", "g_mui_image", "g_mui_display", "g_mui_storage", "g_mui_script"):     # the firmware's buffers aren't the library's
            rows.append((int(p[1], 16), p[3], p[2]))
    rows.sort(reverse=True)
    return rows[:limit], rows


def layer(obj):
    if obj == MERGED:
        return "strings"
    if obj.startswith(("libgcc", "libc", "libm", "crt", "libnosys")):
        return "libraries"
    if obj in ("mui_sc_vm", "mui_rt_sc"):
        return "muis"
    if obj in ("mui_rt", "mui_rt_bundle", "mui_rt_assets", "mui_rt_nav", "mui_rt_props", "mui_rt_tags", "mui_rt_widgets",
               "mui_rt_script", "mui_rt_target", "mui_rt_mem"):
        return "runtime"
    if obj == "main":
        return "firmware"
    return "core"


def booleans():
    """Every switch that is 1 by default, found in the config headers: a define
    under its own `#ifndef`, so that a constant such as `MUI_RT_PLACE_GRID` isn't one."""
    seen = []
    for header in ("/include/mui/mui_config.h", "/rt/include/mui/mui_rt.h", "/rt/sc/mui_sc.h"):
        for m in re.finditer(r"^#ifndef (MUI_(?:CFG|USE|RT|SC)_[A-Z0-9_]+)\s*\n#define \1 1\b", open(ROOT + header).read(), re.M):
            # every build uses the pool, with `MUI_CFG_STDLIB_ALLOC` at 0
            if m[1] not in seen and m[1] != "MUI_CFG_STDLIB_ALLOC" and not re.search(r"_(MAX|DEPTH|STACK|SIZE|MS|ID|TEXT|PERSIST|FIXED_[WH])$", m[1]):
                seen.append(m[1])
    return seen


def requires():
    """What each switch needs, from the tables of the runtime."""
    text = open(ROOT + "/rt/src/mui_rt_target_tables.c", encoding="utf-8").read()
    need = {}
    for m in re.finditer(r'^\s*\{ "(MUI_\w+)", "\w+", "([^"]*)",', text, re.M):
        need[m[1]] = m[2]
    for m in re.finditer(r'^\s*\{ "[\w]+", "mui_rt_tag_\w+", "(MUI_\w+)", "([^"]*)", \d+(?:, \w+)* \},', text, re.M):
        if m[2]:
            need[m[1]] = m[2]
    return need


def close(off, need):
    off = set(off)
    while True:
        more = {m for m, r in need.items() if r and r in off} - off
        if not more:
            return off
        off |= more


SIZEOF = [  # (what, file or None for the public headers, expression)
    ("An element (`struct mui_obj`)", None, "struct mui_obj"),
    ("`label`", "src/widgets/label.c", "label_t"), ("`panel`", "src/widgets/panel.c", "panel_t"),
    ("`checkbox`", "src/widgets/checkbox.c", "checkbox_t"), ("`image`", "src/widgets/image.c", "image_t"),
    ("`textfield`", "src/widgets/textfield.c", "field_t"), ("`listbox`", "src/widgets/listbox.c", "list_t"),
    ("`textarea`", "src/widgets/textarea.c", "area_t"), ("`chart`", "src/widgets/chart.c", "chart_t"),
    ("`flex` row or column", "src/widgets/flex.c", "flex_t"), ("`grid`", "src/widgets/grid.c", "grid_t"),
    ("A loaded screen (`struct mui_rt_doc`)", "rt/src/mui_rt.c", "struct mui_rt_doc"),
    ("An element with an `id`, on top of the element", "rt/src/mui_rt.c", "id_blk_t"),
    ("An element with handlers, on top of the element", "rt/src/mui_rt.c", "handler_blk_t"),
    ("A style record (`bg`, `color`, ...)", "rt/src/mui_rt.c", "style_blk_t"),
    ("A timer", "rt/src/mui_rt_script.c", "timer_t_"), ("An animation slot", "src/mui_anim.c", "slot_t"),
    ("The VM (`struct mui_sc_vm`)", "rt/sc/mui_sc_vm.c", "struct mui_sc_vm"),
]

TEXTS = [  # (what, file, regex of a function, its replacement)
    ("The status texts of the VM (`mui_sc_status_text()`)", "mui_sc_vm.c", r"const char \*mui_sc_status_text\(mui_sc_status_t status\)\n\{.*?\n\}\n",
     "const char *mui_sc_status_text(mui_sc_status_t status) { (void)status; return \"\"; }\n"),
    ("The error texts of the loader (`mui_rt_error_text()`)", "mui_rt.c", r"const char \*mui_rt_error_text\(const mui_rt_error_t \*e\)\n\{.*?\n\}\n",
     "const char *mui_rt_error_text(const mui_rt_error_t *e) { (void)e; return \"\"; }\n"),
    ("The names of the switches in a load error (`mui_rt_need_name()`)", "mui_rt_target.c", r"const char \*mui_rt_need_name\(unsigned bit\)\n\{.*?\n\}\n",
     "const char *mui_rt_need_name(unsigned bit) { (void)bit; return \"\"; }\n"),
    ("The log text of the engine (`report()` and the start check)", "mui_rt_sc.c", r"mui_rt_log\(text\)", "(void)(text)"),
]


def probe(work, prefix):
    """The size of each structure, from a build of the C that holds it."""
    sizes = {}
    for i, (what, file, expr) in enumerate(SIZEOF):
        c = os.path.join(work, "probe%d.c" % i)
        inc = '#include "mui/mui.h"\n' if file is None else '#include "%s/%s"\n' % (ROOT, file)
        open(c, "w").write(inc + "char probe_size[sizeof(%s)];\n" % expr)
        obj = c[:-1] + "o"
        p = subprocess.run([prefix + "gcc"] + gcc_flags({}) + ["-c", c, "-o", obj], capture_output=True, text=True)
        if p.returncode:
            sizes[what] = "?"
            continue
        out = subprocess.run([prefix + "nm", "-S", obj], capture_output=True, text=True).stdout
        m = re.search(r"([0-9a-f]+) [bBCdD] probe_size", out)
        sizes[what] = int(m[1], 16) if m else "?"
    return sizes


def text_experiments(work, prefix, base_flash):
    """What the texts cost: each is a function or a call that the build replaces by an empty one."""
    rows, copies = [], {}
    for what, name, rx, repl in TEXTS:
        path = [f for f in sources() if os.path.basename(f) == name][0]
        src = open(path, encoding="utf-8", errors="ignore").read().replace("\r\n", "\n")
        new, count = re.subn(rx, repl, src, flags=re.S)
        if not count:
            rows.append((what, "not found", ""))
            continue
        copy = os.path.join(work, "x_" + name)
        open(copy, "w", encoding="utf-8").write(new.replace("#include \"", "#include \"", 1))
        copies[name] = copy
        r = build(work, "x_" + re.sub(r"\W", "_", name), "tests/arm_sc/main.c", {}, prefix, replace={name: copy})
        rows.append((what, n(base_flash - r["flash"]) if isinstance(r, dict) else r, ""))
    r = build(work, "x_all", "tests/arm_sc/main.c", {}, prefix, replace=copies)
    rows.append(("All four together", n(base_flash - r["flash"]) if isinstance(r, dict) else r, ""))
    return rows


def table(head, rows):
    out = ["| " + " | ".join(head) + " |", "| " + " | ".join("---" for _ in head) + " |"]
    out += ["| " + " | ".join(str(c) for c in r) + " |" for r in rows]
    return "\n".join(out)


def n(v):
    return "{:,}".format(v)


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--gcc-prefix", default=os.environ.get("MUI_ARM_GCC_PREFIX"))
    ap.add_argument("--out", required=True)
    ap.add_argument("--jobs", type=int, default=os.cpu_count() or 4)
    args = ap.parse_args()
    if not args.gcc_prefix:
        sys.exit("give --gcc-prefix, or set MUI_ARM_GCC_PREFIX")
    os.makedirs(args.out, exist_ok=True)
    work = tempfile.mkdtemp(prefix="mui_breakdown_")
    P = args.gcc_prefix
    lean = {k: 0 for k in LEAN}
    nofloat = {"MUI_SC_FLOAT": 0}
    totals = {"full": {}, "lean": lean, "full, no float": nofloat, "lean, no float": {**lean, **nofloat}}
    md = []
    with cf.ThreadPoolExecutor(args.jobs) as ex:
        built = dict(zip(totals, ex.map(lambda kv: build(work, "t_" + re.sub(r"\W", "_", kv[0]), "tests/arm_sc/main.c", kv[1], P),
                                        totals.items())))
        bools = booleans()
        need = requires()
        jobs = {"base": set()}
        for m in bools:
            jobs[m] = close({m}, need)
        singles = dict(zip(jobs, ex.map(lambda kv: build(work, "s_" + kv[0], "tests/arm_all/main.c",
                                                         {k: 0 for k in kv[1]}, P), jobs.items())))
        noeng = dict(zip(jobs, ex.map(lambda kv: build(work, "n_" + kv[0], "tests/arm_all/main.c",
                                                       {**{k: 0 for k in kv[1]}, "MUI_ARM_ENGINE": 0}, P, engine=False), jobs.items())))
    for name, r in built.items():
        if isinstance(r, str):
            sys.exit("%s: %s" % (name, r))
    md.append("## Totals\n\n" + table(["Build", "Flash (B)", "RAM (B)", "Code and constants", "Data", "Bss"],
              [(k, n(v["flash"]), n(v["ram"]), n(v["text"]), n(v["data"]), n(v["bss"])) for k, v in built.items()]))
    full = built["full"]
    per = parse_map(full["map"])
    per["main"]["bss"] -= full["pool"]          # the pool isn't static RAM of the library
    by_layer = collections.defaultdict(lambda: collections.Counter())
    for obj, kinds in per.items():
        for k, v in kinds.items():
            by_layer[layer(obj)][k] += v
    md.append("## By layer (full build)\n\n" + table(["Layer", "Code", "Constants", "Data", "Bss", "Flash"],
              [(l, n(c["code"]), n(c["const"]), n(c["data"]), n(c["bss"]), n(c["code"] + c["const"] + c["data"]))
               for l, c in sorted(by_layer.items(), key=lambda kv: -(kv[1]["code"] + kv[1]["const"]))]))
    rows = []
    for obj, c in sorted(per.items(), key=lambda kv: -(kv[1]["code"] + kv[1]["const"] + kv[1]["data"])):
        rows.append((obj, layer(obj), n(c["code"]), n(c["const"]), n(c["data"]), n(c["bss"]), n(c["code"] + c["const"] + c["data"])))
    md.append("## By source file (full build)\n\n" + table(["File", "Layer", "Code", "Constants", "Data", "Bss", "Flash"], rows))
    top, allsyms = symbols(full["elf"], P)
    md.append("## Top 40 symbols (full build)\n\n" + table(["Symbol", "Bytes", "Kind"],
              [(s, n(b), {"t": "code", "T": "code", "r": "const", "R": "const", "d": "data", "D": "data", "b": "bss", "B": "bss"}[k])
               for b, s, k in top]))
    ram = [(s, n(b)) for b, s, k in allsyms if k in "dDbB"][:25]
    md.append("## Static RAM symbols (full build)\n\n" + table(["Symbol", "Bytes"], ram))
    base, base_ne = singles["base"], noeng["base"]
    rows = []
    for m in bools:
        a, b = singles[m], noeng[m]
        if isinstance(a, dict):
            f, r, how = base["flash"] - a["flash"], base["ram"] - a["ram"], ""
        elif isinstance(b, dict):
            f, r, how = base_ne["flash"] - b["flash"], base_ne["ram"] - b["ram"], "without the engine"
        else:
            rows.append((m, "", "", "", "does not build: " + a))
            continue
        off = sorted(close({m}, need) - {m})
        rows.append((m, n(f), n(r), ", ".join(off), how))
    rows.sort(key=lambda r: -int(r[1].replace(",", "") or 0))
    md.append("## Switches, one at a time\n\nThe firmware is `tests/arm_all` (every tag registered, with the engine; %s B of "
              "flash, %s B of RAM). Flash and RAM are what turning the switch off saves. \"Also off\" lists the switches "
              "that need it.\n\n" % (n(base["flash"]), n(base["ram"])) +
              table(["Switch", "Flash saved", "RAM saved", "Also off", "Note"], rows))
    md.append("## Sizes of structures (bytes, Cortex-M0+)\n\n" + table(["Structure", "Bytes"],
              [(k, v) for k, v in probe(work, P).items()]))
    md.append("## Text that a switch could remove (full build, flash saved)\n\n" + table(["Text", "Flash saved", ""],
              text_experiments(work, P, built["full"]["flash"])))
    open(os.path.join(args.out, "breakdown.md"), "w", encoding="utf-8").write("\n\n".join(md) + "\n")
    print("wrote", os.path.join(args.out, "breakdown.md"))
    return 0


if __name__ == "__main__":
    sys.exit(main())
