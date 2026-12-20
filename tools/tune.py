# SPDX-License-Identifier: Apache-2.0
"""Compares settings of band/swipe.h: each argument is a list like W_SHAPE=2,SW_STEPS=32. Uses the files test.py leaves in the temporary folder."""
import concurrent.futures as cf, glob, os, re, subprocess, sys, tempfile
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__))); T = os.path.join(tempfile.gettempdir(), "fit3-ask-test"); B = os.path.join(ROOT, "band")
NDK = sorted(glob.glob(os.path.join(os.environ.get("ANDROID_HOME") or os.path.expandvars(r"%LOCALAPPDATA%\Android\Sdk"), "ndk", "*", "toolchains", "llvm", "prebuilt", "*", "bin")))[-1]
open(os.path.join(T, "ask_sim.c"), "w").write(open(os.path.join(B, "ask.c")).read().replace('#include "ui.h"', ""))
def one(a):
    i, s = a; w = os.path.join(T, "tune%d.wasm" % i)
    subprocess.run([os.path.join(NDK, "clang"), "--target=wasm32", "-O2", "-std=gnu11", "-ffreestanding", "-fno-builtin", "-nostdlib", "-nostdinc", "-isystem", glob.glob(os.path.join(NDK, "..", "lib", "clang", "*", "include"))[0], "-I", T, "-I", B, "-I", os.path.join(B, "include"), "-w", '-DASK_VERSION="t"', *["-D" + x for x in s.split(",") if "=" in x],
        "-Wl,--no-entry", "-Wl,--initial-memory=%d" % (20 << 20), "-Wl,-z,stack-size=8192", "-Wl,--stack-first", os.path.join(ROOT, "tools", "sim", "sim.c"), "-o", w], check=True)
    r = subprocess.run(["node", os.path.join(ROOT, "tools", "sim", "sim.mjs"), w, T, T, "swipe", os.environ.get("HAND", "rate"), "400", "quiet"], capture_output=True, text=True, encoding="utf-8").stdout
    if os.environ.get("HAND"): print(s + "\n" + r)
    return s, re.findall(r"first (\d+)%, offered (\d+)%", r)
with cf.ThreadPoolExecutor(4) as p:
    for s, r in p.map(one, enumerate(sys.argv[1:])): print(s.ljust(44), " ".join(a + "/" + b for a, b in r), "sum", sum(int(a) * 2 + int(b) for a, b in r))
