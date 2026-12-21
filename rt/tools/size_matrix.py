#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
"""Builds the firmware of tests/arm_all with switches turned off, alone and together.

Each build compiles the library, the runtime, and the muis engine with
`-Wall -Wextra -Werror`, links `tests/arm_all/main.c` for a Cortex-M0+, and
reports the flash and RAM. A build that fails is a bug, unless the switch is one
that the muis engine needs and the build has the engine.

The switches, their dependencies, and the tags come from the tables in
`rt/src/mui_rt_target_tables.c`, so the tool never has a list of its own.

`singles --save` writes the sizes to `tools/feature_sizes.txt`, which
`tools/gen_features.py` puts in the tables.

Usage:
  python size_matrix.py --gcc-prefix PATH/arm-none-eabi- singles
  python size_matrix.py --gcc-prefix PATH/arm-none-eabi- singles --no-engine
  python size_matrix.py --gcc-prefix PATH/arm-none-eabi- random --count 20 --seed 1
  python size_matrix.py --gcc-prefix PATH/arm-none-eabi- all-off
  python size_matrix.py --gcc-prefix PATH/arm-none-eabi- presets --table
  python size_matrix.py --gcc-prefix PATH/arm-none-eabi- limits

The prefix may come from the environment variable MUI_ARM_GCC_PREFIX instead.
`presets` builds the presets of the tables, Minimal, Standard, and Full, each
with or without the engine as its row says. With `--table` it prints their rows
of `mui_rt_target_tables.c`, with the sizes, to paste in place of the old ones.
"""
import argparse, concurrent.futures as cf, glob, os, random, re, subprocess, sys, tempfile

ROOT = os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", ".."))


def read_tables():
    text = open(os.path.join(ROOT, "rt", "src", "mui_rt_target_tables.c"), encoding="utf-8").read()
    tags, switches = [], []
    for m in re.finditer(r'^\s*\{ "([^"]*)", "(mui_rt_tag_\w+)", "([^"]*)", "([^"]*)", (\d+)(?:, [\w |]+)* \},', text, re.M):
        tags.append(dict(name=m[1], symbol=m[2], macro=m[3], requires=m[4], flash=int(m[5])))
    for m in re.finditer(r'^\s*\{ "(MUI_\w+)", "(\w+)", "([^"]*)", "((?:[^"\\]|\\.)*)", (\d+), (-?\d+), (\d)(?:, [\w |]+)* \},', text, re.M):
        switches.append(dict(macro=m[1], group=m[2], requires=m[3], flash=int(m[5]), ram=int(m[6]), engine=m[7] == "1"))
    return tags, switches


def read_presets():
    """The presets of the tables: name, its two strings, the engine flag, and the rest of the row as written."""
    text = open(os.path.join(ROOT, "rt", "src", "mui_rt_target_tables.c"), encoding="utf-8").read()
    block = text[text.index("g_presets[] = {"):]
    block = block[:block.index("\n};")]
    presets = []
    for m in re.finditer(r'\{ "(\w+)", ("(?:[^"\\]|\\.)*"),\s*((?:"[^"]*"\s*)+), (\d), (\d+), (\d+) \},', block):
        off = "".join(re.findall(r'"([^"]*)"', m[3])).split()
        presets.append(dict(name=m[1], about=m[2], off=off, engine=m[4] == "1"))
    return presets


def preset_row(p, result):
    """A row of `g_presets`, in the layout of the file, with the measured sizes."""
    words, lines, line = list(p["off"]), [], ""
    for w in words:
        if len(line) + len(w) + 1 > 110:
            lines.append(line)
            line = ""
        line += w + " "
    if line:
        lines.append(line)
    if lines:
        lines[-1] = lines[-1][:-1]
    off = "\n      ".join('"%s"' % l for l in lines) or '""'
    head = '    { "%s", %s,\n      ' % (p["name"], p["about"]) if lines else '    { "%s", %s, ' % (p["name"], p["about"])
    return "%s%s, %d, %d, %d }," % (head, off, 1 if p["engine"] else 0, result[0], result[1])


def macros(tags, switches):
    """Every switch that a build can turn off, with the one that it needs."""
    seen = {}
    for t in tags:
        if t["macro"]:
            seen[t["macro"]] = dict(macro=t["macro"], requires=t["requires"], engine=False, flash=t["flash"], ram=0)
    for s in switches:
        seen[s["macro"]] = s
    return seen


def close_off(off, table):
    """Turns off what needs a switch that is off, until nothing more changes."""
    off = set(off)
    while True:
        more = {m for m, s in table.items() if off & set(s["requires"].split())} - off
        if not more:
            return off
        off |= more


core_warnings = set()


def build(args, name, defines, engine, extra=()):
    prefix = args.gcc_prefix
    work = os.path.join(args.work, name)
    os.makedirs(work, exist_ok=True)
    files = sorted(glob.glob(ROOT + "/src/*.c") + glob.glob(ROOT + "/src/widgets/*.c") + glob.glob(ROOT + "/rt/src/*.c"))
    if engine:
        files += [ROOT + "/rt/sc/mui_rt_sc.c", ROOT + "/rt/sc/mui_sc_vm.c"]
    files += [ROOT + "/tests/arm_all/main.c"]
    flags = ["-mcpu=cortex-m0plus", "-mthumb", "-Os", "-std=gnu11", "-ffunction-sections", "-fdata-sections",
             "-Wall", "-Wextra", "-Werror", "-I" + ROOT + "/include", "-I" + ROOT + "/rt/include", "-I" + ROOT + "/rt/sc",
             "-DMUI_ARM_ENGINE=%d" % (1 if engine else 0), "-DMUI_CFG_STDLIB_ALLOC=0",
             "-DMUI_RT_MEM_PROFILE=MUI_RT_MEM_CONSTRAINED", "-DMUI_RT_MEM_SCREEN_SIZE=8192"] + ["-D%s=0" % d for d in sorted(defines)] + list(extra)
    objs = []
    for i, src in enumerate(files):
        obj = os.path.join(work, "%d.o" % i)
        # The runtime and the tests build with -Werror. The library is another team's: its warnings are counted.
        strict = any(part in src.replace("\\", "/") for part in ("/rt/", "/tests/"))
        p = subprocess.run([prefix + "gcc"] + flags + ([] if strict else ["-Wno-error"]) + ["-c", src, "-o", obj],
                           capture_output=True, text=True)
        if not strict and p.returncode == 0 and "warning" in p.stderr:
            core_warnings.add(next(l for l in p.stderr.splitlines() if "warning" in l).strip()[:200])
        if p.returncode:
            line = next((l for l in p.stderr.splitlines() if "error" in l), p.stderr.strip()[:160])
            return name, None, "compile %s: %s" % (os.path.basename(src), line.strip()[:200])
        objs.append(obj)
    elf = os.path.join(work, "fw.elf")
    p = subprocess.run([prefix + "gcc", "-mcpu=cortex-m0plus", "-mthumb", "-Os", "-Wl,--gc-sections", "--specs=nosys.specs",
                        "--specs=nano.specs"] + objs + ["-lm", "-o", elf], capture_output=True, text=True)
    if p.returncode:
        undefined = re.findall(r"undefined reference to `(\w+)'", p.stderr)
        return name, None, "link: " + (undefined[0] if undefined else p.stderr.strip()[:160])
    size = subprocess.run([prefix + "size", elf], capture_output=True, text=True).stdout.splitlines()[1].split()
    text, data, bss = (int(v) for v in size[:3])
    return name, (text + data, data + bss - pool_size(prefix, elf)), ""


def pool_size(prefix, elf):
    """The bytes of the features' static blocks and the firmware's heap, which the RAM leaves out."""
    out = subprocess.run([prefix + "nm", "-S", elf], capture_output=True, text=True).stdout
    return sum(int(m.group(1), 16) for m in re.finditer(r"^[0-9a-f]+ ([0-9a-f]+) [bBdD] g_mui_(?:pool|work|screen|image|display|storage|script)$", out, re.M))


def presets(args, table):
    """Builds each preset, checks that its list is complete, and prints its size."""
    failed = 0
    rows = read_presets()
    for p in rows:
        missing = close_off(set(p["off"]), table) - set(p["off"])
        unknown = set(p["off"]) - set(table)
        if missing or unknown:
            print("%-10s its list lacks %s, or has unknown %s" % (p["name"], " ".join(sorted(missing)) or "-", " ".join(sorted(unknown)) or "-"))
            failed += 1
    with cf.ThreadPoolExecutor(max_workers=args.jobs) as ex:
        results = list(ex.map(lambda p: build(args, p["name"], set(p["off"]), p["engine"]), rows))
    for p, (name, result, error) in zip(rows, results):
        if not result:
            failed += 1
            print("%-10s FAIL  %s" % (name, error))
        elif args.table:
            print(preset_row(p, result))
        else:
            print("%-10s flash %6d  ram %5d  engine %s  off %d" % (name, result[0], result[1], "yes" if p["engine"] else "no", len(p["off"])))
    print("%d of %d builds failed" % (failed, len(rows)))
    return 1 if failed else 0


# A limit that only costs RAM with another switch on: the switch, in both builds
LIMIT_NEEDS = {}


def limits(args):
    """Builds the firmware with each limit whose cost is static 8 above its default, and checks its bytes for each unit."""
    text = open(os.path.join(ROOT, "rt", "src", "mui_rt_target_tables.c"), encoding="utf-8").read()
    rows = re.findall(r'^\s*\{ "(MUI_\w+)", "\w+", "[^"]*", (\d+), \w+, "[^"]*", MUI_RT_COST_STATIC, (\d+) \},', text, re.M)
    headers = "".join(open(os.path.join(ROOT, h), encoding="utf-8").read() for h in
                      ("include/mui/mui_config.h", "rt/include/mui/mui_rt.h", "rt/sc/mui_sc.h"))
    jobs, skipped = [], []
    for macro, value, each in rows:
        if "#ifndef " + macro not in headers:
            skipped.append((macro, "fixed in its header: part of the script image"))
            continue
        if macro.startswith("MUI_RT_MEM_"):
            skipped.append((macro, "a feature's block, which the size tools report apart"))
            continue
        need = LIMIT_NEEDS.get(macro, [])
        jobs.append((macro, int(each), need, ["-D%s=%d" % (macro, int(value) + 8)] + need))
    bases = {tuple(j[2]) for j in jobs}
    with cf.ThreadPoolExecutor(max_workers=args.jobs) as ex:
        base = dict(zip(bases, ex.map(lambda n: build(args, "base" + "".join(n).replace("-D", "_").replace("=", ""), set(), True,
                                                       list(n))[1], bases)))   # a folder for each
        results = list(ex.map(lambda j: build(args, j[0], set(), True, j[3]), jobs))
    wrong = 0
    for (macro, each, need, _), (_, result, error) in zip(jobs, results):
        if not result:
            wrong += 1
            print("%-26s FAIL  %s" % (macro, error))
            continue
        got = (result[1] - base[tuple(need)][1]) / 8.0
        ok = got == each
        wrong += not ok
        print("%-26s %6.1f B each, the table says %d%s" % (macro, got, each, "" if ok else "  <- wrong"))
    for macro, why in skipped:
        print("%-26s not measured: %s" % (macro, why))
    print("%d of %d limits differ from the table" % (wrong, len(jobs)))
    return 1 if wrong else 0


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("mode", choices=["singles", "random", "all-off", "presets", "limits"])
    ap.add_argument("--gcc-prefix", default=os.environ.get("MUI_ARM_GCC_PREFIX"))
    ap.add_argument("--no-engine", action="store_true", help="build without the muis engine")
    ap.add_argument("--count", type=int, default=20)
    ap.add_argument("--seed", type=int, default=1)
    ap.add_argument("--jobs", type=int, default=os.cpu_count() or 4)
    ap.add_argument("--save", action="store_true", help="with singles: write tools/feature_sizes.txt from builds with the engine")
    ap.add_argument("--table", action="store_true", help="print the costs as table rows")
    args = ap.parse_args()
    if not args.gcc_prefix:
        sys.exit("give --gcc-prefix, or set MUI_ARM_GCC_PREFIX")
    engine = not args.no_engine
    args.work = tempfile.mkdtemp(prefix="mui_matrix_")
    tags, switches = read_tables()
    table = macros(tags, switches)
    keep = {m for m, s in table.items() if engine and s["engine"]}     # the engine needs these
    jobs = {"base": set()}
    if args.mode == "presets":
        return presets(args, table)
    if args.mode == "limits":
        return limits(args)
    if args.mode == "singles":
        for m in table:
            if m not in keep:
                jobs[m] = close_off({m}, table) - keep
    elif args.mode == "all-off":
        jobs["all-off"] = close_off(set(table) - keep, table) - keep
    else:
        rng = random.Random(args.seed)
        names = sorted(set(table) - keep)
        for i in range(args.count):
            off = close_off({m for m in names if rng.random() < 0.5}, table) - keep
            jobs["random%d" % i] = off
    failed = 0
    with cf.ThreadPoolExecutor(max_workers=args.jobs) as ex:
        results = list(ex.map(lambda kv: build(args, kv[0], kv[1], engine), jobs.items()))
        if args.save:
            # Without what the engine needs, there is no engine either
            results += ex.map(lambda m: build(args, m, close_off({m}, table), False), sorted(keep))
            jobs.update({m: close_off({m}, table) for m in keep})
    base = next((r for n, r, e in results if n == "base" and r), None)
    for name, result, error in results:
        if not result:
            failed += 1
            print("%-24s FAIL  %s" % (name, error))
            print("%-24s       off: %s" % ("", " ".join(sorted(jobs[name]))))
            continue
        if base and name != "base":
            print("%-24s flash %6d (%+6d)  ram %5d (%+5d)" % (name, result[0], result[0] - base[0], result[1], result[1] - base[1]))
        else:
            print("%-24s flash %6d  ram %5d" % (name, result[0], result[1]))
        if args.mode == "random":
            print("%-24s       off: %s" % ("", " ".join(sorted(jobs[name])) or "-"))
    if args.save and not failed and args.mode == "singles" and engine:
        got = {name: result for name, result, _ in results}
        with open(os.path.join(ROOT, "tools", "feature_sizes.txt"), "w", encoding="utf-8", newline="\n") as f:
            f.write("# SPDX-License-Identifier: Apache-2.0\n"
                    "# What each switch saves when it is off, with what needs it: bytes of flash and of RAM on a\n"
                    "# Cortex-M0+, with GCC and -Os, from a firmware that has everything else. Made by\n"
                    "# rt/tools/size_matrix.py singles --save. Then run tools/gen_features.py.\n")
            for m in table:
                f.write("%s %d %d\n" % (m[len("MUI_USE_"):], base[0] - got[m][0], base[1] - got[m][1]))
    for w in sorted(core_warnings):
        print("library warning: " + w)
    print("%d of %d builds failed" % (failed, len(results)))
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())
