# SPDX-License-Identifier: Apache-2.0
"""Runs the phone app's plain classes and the band app's real C code on this PC, then draws what the band would show (build/screens.png). Needs the NDK, a JDK, node and Pillow."""
import base64, glob, json, os, re, shutil, subprocess, sys, tempfile
from PIL import Image, ImageDraw, ImageFont
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__))); SIM = os.path.join(ROOT, "tools", "sim"); B = os.path.join(ROOT, "band"); T = os.path.join(tempfile.gettempdir(), "fit3-ask-test")
EXE = ".exe" if os.name == "nt" else ""
SDK = os.environ.get("ANDROID_HOME") or os.path.expandvars(r"%LOCALAPPDATA%\Android\Sdk"); NDK = sorted(glob.glob(os.path.join(SDK, "ndk", "*", "toolchains", "llvm", "prebuilt", "*", "bin")))[-1]
JDK = next(d for d in [os.environ.get("JAVA_HOME", "")] + glob.glob(r"C:\Program Files\Android\*\jbr") if os.path.exists(os.path.join(d, "bin", "javac" + EXE)))


def run(*a):
    r = subprocess.run(a, capture_output=True, text=True, encoding="utf-8", errors="replace"); print(r.stdout, end="")
    if r.returncode: sys.exit("%s failed\n%s" % (os.path.basename(a[0]), r.stderr[-3000:]))


shutil.rmtree(T, ignore_errors=True); [os.makedirs(os.path.join(T, d)) for d in ("cls", "data", "shots")]
ui = open(os.path.join(B, "ui.h")).read().replace("#define F(addr, ret, args) ((ret (*) args)(addr | 1))", "#define F(addr, ret, args) ((ret (*) args)sim_fn(addr))")
ui = re.sub(r"\(\*\(const void \*const \*\)\(0x2010b0e0 \+ 4 \* \(i\)\)\)", "((const void *)(u32)(i))", ui); assert "sim_fn" in ui and "0x2010b0e0" not in ui
open(os.path.join(T, "ui_sim.h"), "w").write(ui); open(os.path.join(T, "ask_sim.c"), "w").write(open(os.path.join(B, "ask.c")).read().replace('#include "ui.h"', ""))
run(os.path.join(NDK, "clang" + EXE), "--target=wasm32", "-O1", "-std=gnu11", "-ffreestanding", "-fno-builtin", "-nostdlib", "-nostdinc", "-isystem", glob.glob(os.path.join(NDK, "..", "lib", "clang", "*", "include"))[0], "-I", T, "-I", B, "-I", os.path.join(B, "include"),
    "-Wall", "-Wno-unused-function", "-fsanitize=undefined", "-fsanitize-trap=undefined", '-DASK_VERSION="%s"' % open(os.path.join(ROOT, "VERSION")).read().strip(), "-Wl,--no-entry", "-Wl,--initial-memory=%d" % (20 << 20), "-Wl,-z,stack-size=8192", "-Wl,--stack-first", os.path.join(SIM, "sim.c"), "-o", os.path.join(T, "sim.wasm"))
run(os.path.join(JDK, "bin", "javac" + EXE), "-encoding", "UTF-8", "-d", os.path.join(T, "cls"), *[os.path.join(ROOT, "phone", "src", "fit3", "ask", f + ".java") for f in ("Msg", "Talk", "BandFiles", "Ai", "Plain", "Json", "Models", "Work")], os.path.join(SIM, "PhoneTest.java"))
band = lambda part: run("node", os.path.join(SIM, "sim.mjs"), os.path.join(T, "sim.wasm"), os.path.join(T, "data"), os.path.join(T, "shots"), part)
HANDS = os.path.join(T, "hands.json")      # made once: tracing takes a while
if not os.path.exists(HANDS) or os.path.getmtime(HANDS) < os.path.getmtime(os.path.join(SIM, "hands.py")): subprocess.run([sys.executable, os.path.join(SIM, "hands.py"), HANDS], check=True)
side = {k: subprocess.Popen(["node", os.path.join(SIM, "sim.mjs"), os.path.join(T, "sim.wasm"), os.path.join(T, "data"), os.path.join(T, "shots"), *(("swipe", k) if k in ("rate", "fast") else ("fuzz", k[4:]) if k[:4] == "fuzz" else (k, HANDS) if k == "write" else (k,))], stdout=open(os.path.join(T, k + ".txt"), "w"), stderr=subprocess.STDOUT) for k in ("swipe", "rate", "fast", "write", "harm", "fuzz1", "fuzz2", "fuzz3")}      # need nothing from the others
band("ask"); run(os.path.join(JDK, "bin", "java" + EXE), "-cp", os.path.join(T, "cls"), "fit3.ask.PhoneTest", os.path.join(T, "data"), os.path.join(SIM, "models.json")); band("show")
failed = 0
for k, p in side.items():
    try: failed |= p.wait(timeout=90)
    except subprocess.TimeoutExpired: p.kill(); failed = 1; print(k + ": stuck")
    print(k + ": " + open(os.path.join(T, k + ".txt"), encoding="utf-8").read()[-2500:], end="")
if failed: sys.exit("typing failed")

SIZES = [86, 48, 44, 40, 36, 32, 30, 28, 24, 23, 20]      # ui.h ROBOTO_MEDIUM(i)
rgb = lambda c: ((c >> 11) * 255 // 31, (c >> 5 & 63) * 255 // 63, (c & 31) * 255 // 31)
def draw(name):
    im = Image.new("RGB", (256, 402)); d = ImageDraw.Draw(im)
    for e in json.load(open(os.path.join(T, "shots", name + ".json"))):
        x, y, w, h = e["x"], e["y"], e["w"], e["h"]
        if e["kind"] == 2: im.paste(Image.frombytes("RGB", (256, 402), base64.b64decode(e["px"]), "raw", "BGR;16"), (0, 0))
        elif e["kind"] == 0 and e["opa"]: d.rounded_rectangle((x, y, x + w - 1, y + h - 1), min(e["radius"], h // 2, w // 2), fill=rgb(e["color"]))
        elif e["kind"] == 1:
            f = ImageFont.truetype("segoeui.ttf", round(SIZES[e["font"]] * 0.92)) if e["font"] < 11 else ImageFont.load_default(); yy = y
            for para in e["text"].split("\n"):
                line = ""
                for word in para.split(" ") + [None]:
                    t = word if not line else line + " " + (word or "")
                    if word is None or d.textlength(t, font=f) > w:
                        d.text((x + (w - d.textlength(line, font=f)) / 2 if e["align"] == 2 else x, yy - 3), line, font=f, fill=rgb(e["tcolor"])); yy += round(SIZES[e["font"]] * 1.17); line = word or ""
                    else: line = t
    return im
names = ["home", "keys", "large", "small", "swipe", "swiped", "tapped", "write", "teach", "setup", "reset", "wait", "answer", "problem"]; sheet = Image.new("RGB", (len(names) * 276 + 20, 442), (70, 74, 78))
for i, n in enumerate(names): sheet.paste(draw(n), (20 + i * 276, 20))
sheet.save(os.path.join(ROOT, "build", "screens.png"))
