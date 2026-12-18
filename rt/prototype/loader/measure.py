#!/usr/bin/env python3
"""Measures the loader study on a Cortex-M0+ at -Os. See docs/LOADER_STUDY.md.

  python rt/prototype/loader/measure.py --gcc-prefix PATH/arm-none-eabi-

The prefix may come from MUI_ARM_GCC_PREFIX. Each build links firmware.c with
the core library, and with today's runtime or the prototype, with
--gc-sections. Prints a Markdown table of flash and RAM.
"""
import argparse, concurrent.futures as cf, glob, os, subprocess, sys, tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.normpath(os.path.join(HERE, "..", "..", ".."))
# what today's runtime has that this firmware does not use
NO_SCRIPTS = {"MUI_RT_PAGES": 0, "MUI_RT_SCRIPTS": 0, "MUI_RT_TIMERS": 0, "MUI_RT_WATCH": 0}


def core():
    return sorted(glob.glob(ROOT + "/src/*.c") + glob.glob(ROOT + "/src/widgets/*.c"))


def runtime():
    skip = ("mui_rt_target_tables.c", "mui_rt_schema.c", "mui_rt_lang.c", "mui_xml.c")
    return [f for f in sorted(glob.glob(ROOT + "/rt/src/*.c")) if not f.endswith(skip)]


def build(prefix, work, name, files, defs):
    d = os.path.join(work, name)
    os.makedirs(d, exist_ok=True)
    flags = ["-mcpu=cortex-m0plus", "-mthumb", "-Os", "-std=gnu11", "-ffunction-sections", "-fdata-sections", "-w",
             "-I" + ROOT + "/include", "-I" + ROOT + "/rt/include", "-I" + HERE, "-I" + work]
    flags += ["-D%s=%s" % kv for kv in defs.items()]
    objs = []
    for i, src in enumerate(files):
        obj = os.path.join(d, "%d.o" % i)
        p = subprocess.run([prefix + "gcc"] + flags + ["-c", src, "-o", obj], capture_output=True, text=True)
        if p.returncode:
            sys.exit("%s: %s\n%s" % (name, src, p.stderr))
        objs.append(obj)
    elf = os.path.join(d, "fw.elf")
    p = subprocess.run([prefix + "gcc", "-mcpu=cortex-m0plus", "-mthumb", "-Os", "-Wl,--gc-sections", "--specs=nosys.specs",
                        "--specs=nano.specs"] + objs + ["-lm", "-o", elf], capture_output=True, text=True)
    if p.returncode:
        sys.exit("%s: link\n%s" % (name, p.stderr))
    text, data, bss = (int(v) for v in subprocess.run([prefix + "size", elf], capture_output=True, text=True).stdout.splitlines()[1].split()[:3])
    return name, text + data, data + bss


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--gcc-prefix", default=os.environ.get("MUI_ARM_GCC_PREFIX"))
    args = ap.parse_args()
    if not args.gcc_prefix:
        sys.exit("give --gcc-prefix, or set MUI_ARM_GCC_PREFIX")
    work = tempfile.mkdtemp(prefix="mui_loader_study_")
    print("work:", work, file=sys.stderr)
    subprocess.run([sys.executable, "-B", "-I", os.path.join(HERE, "screens.py"), work], check=True)
    fw, proto = os.path.join(HERE, "firmware.c"), os.path.join(HERE, "proto_loader.c")
    no_box = {"MUI_USE_FLEX": 0, "MUI_USE_GRID": 0}
    lean = {"MUI_RT_CLASSES": 0, "MUI_RT_THEME": 0, "MUI_RT_PERCENT": 0, "MUI_RT_PROPS_EXTRA": 0}
    jobs = [
        ("floor: direct C calls, no loader", core() + [fw], {"LOADER": 0}),
        ("today: mui_rt_load_screen()", core() + runtime() + [fw], {"LOADER": 1, **NO_SCRIPTS}),
        ("today, without flex and grid", core() + runtime() + [fw], {"LOADER": 1, **NO_SCRIPTS, **no_box}),
        ("today, also without classes, theme, percent, props", core() + runtime() + [fw], {"LOADER": 1, **NO_SCRIPTS, **no_box, **lean}),
        ("prototype, format 1 (records)", core() + [proto, fw], {"LOADER": 2, "PROTO_FORMAT": 1}),
        ("prototype, format 2 (operations)", core() + [proto, fw], {"LOADER": 2, "PROTO_FORMAT": 2}),
        ("prototype, format 2, without theme", core() + [proto, fw], {"LOADER": 2, "PROTO_FORMAT": 2, "MUI_RT_THEME": 0}),
    ]
    with cf.ThreadPoolExecutor(len(jobs)) as ex:
        rows = list(ex.map(lambda j: build(args.gcc_prefix, work, "b%d" % jobs.index(j), j[1], j[2]), jobs))
    floor = rows[0][1]
    print("| Build | Flash (B) | RAM (B) | Loader flash over the floor (B) |")
    print("| --- | --- | --- | --- |")
    for (label, _, _), (_, flash, ram) in zip(jobs, rows):
        print("| %s | %s | %s | %s |" % (label, format(flash, ","), format(ram, ","), format(flash - floor, ",")))
    return 0


if __name__ == "__main__":
    sys.exit(main())
