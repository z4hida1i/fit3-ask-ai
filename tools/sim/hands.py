# SPDX-License-Identifier: Apache-2.0
"""Handwriting to test the Write page with: the letters of the handwriting fonts on this PC, thinned to lines. Only for testing on this PC; nothing of the fonts goes into the app.
hands.py OUT.json -> {font: {sign: [[[x, y], ...], ...]}}, 100 high"""
import json, math, os, sys
import numpy as np
from PIL import Image, ImageDraw, ImageFont
FONTS = {"Ink Free": "Inkfree.ttf", "Segoe Print": "segoepr.ttf", "Bradley Hand": "BRADHITC.TTF", "Comic Sans": "comic.ttf", "Lucida Hand": "LHANDW.TTF", "Maiandra": "MAIAN.TTF", "Tempus": "TEMPSITC.TTF", "Segoe Script": "segoesc.ttf"}


def thin(a):
    a = a.copy()
    while True:
        any_ = False
        for step in (0, 1):
            P = [np.roll(a, s, (0, 1)) for s in ((1, 0), (1, -1), (0, -1), (-1, -1), (-1, 0), (-1, 1), (0, 1), (1, 1))]      # clockwise from above
            n = sum(p.astype(int) for p in P); t = sum(((~P[i]) & P[(i + 1) % 8]).astype(int) for i in range(8))
            c = (~(P[0] & P[2] & P[4]) & ~(P[2] & P[4] & P[6])) if step == 0 else (~(P[0] & P[2] & P[6]) & ~(P[0] & P[4] & P[6]))
            k = a & (n >= 2) & (n <= 6) & (t == 1) & c
            if k.any(): a &= ~k; any_ = True
        if not any_: return a


def strokes(ch, font):
    im = Image.new("L", (260, 260)); ImageDraw.Draw(im).text((70, 40), ch, font=font, fill=255); a = thin(np.array(im) > 127); pts = {(x, y) for y, x in zip(*np.nonzero(a))}
    def near(p):
        r = [(p[0] + dx, p[1] + dy) for dx, dy in ((1, 0), (0, 1), (-1, 0), (0, -1))]; r = [q for q in r if q in pts]
        for dx, dy in ((1, 1), (-1, 1), (-1, -1), (1, -1)):
            q = (p[0] + dx, p[1] + dy)
            if q in pts and (p[0] + dx, p[1]) not in pts and (p[0], p[1] + dy) not in pts: r.append(q)
        return r
    N = {p: near(p) for p in pts}; node = {p for p in pts if len(N[p]) != 2}; used = set(); out = []
    def walk(p, q):
        l = [p, q]; used.add((p, q)); used.add((q, p))
        while l[-1] not in node:
            n = [r for r in N[l[-1]] if r != l[-2] and (l[-1], r) not in used]
            if not n: break
            used.add((l[-1], n[0])); used.add((n[0], l[-1])); l.append(n[0])
        return l
    for p in sorted(node):
        for q in N[p]:
            if (p, q) not in used: out.append(walk(p, q))
    for p in sorted(pts - node):
        if not any((p, q) in used for q in N[p]): out.append(walk(p, N[p][0]))
    ends = lambda l: sum(len(N[e]) == 1 for e in (l[0], l[-1])); out = [l for l in out if len(l) > 9 or (ends(l) == 2)] or out      # no stubs from thinning
    # strokes that run on straight through a crossing belong together
    def way(l, end): q = l if end else l[::-1]; b = q[-1]; a_ = q[max(0, len(q) - 12)]; d = math.hypot(b[0] - a_[0], b[1] - a_[1]) or 1; return (b[0] - a_[0]) / d, (b[1] - a_[1]) / d
    while True:
        best = None
        for i in range(len(out)):
            for j in range(i + 1, len(out)):
                for ei in (0, 1):
                    for ej in (0, 1):
                        p, q = out[i][-1 if ei else 0], out[j][-1 if ej else 0]
                        if math.hypot(p[0] - q[0], p[1] - q[1]) > 8: continue
                        u, v = way(out[i], ei), way(out[j], ej); s = -(u[0] * v[0] + u[1] * v[1])
                        if s > .5 and (best is None or s > best[0]): best = (s, i, j, ei, ej)
        if not best: break
        _, i, j, ei, ej = best; a1 = out[i] if ei else out[i][::-1]; b1 = out[j][::-1] if ej else out[j]; out = [l for k, l in enumerate(out) if k not in (i, j)] + [a1 + b1]
    out = [l for l in out if len(l) > 1 or len(out) == 1]
    xs = [p[0] for l in out for p in l]; ys = [p[1] for l in out for p in l]; s = 100 / max(max(ys) - min(ys), (max(xs) - min(xs)) * .8, 1); r = []
    for l in out:
        l = [l[0] if l[0][1] <= l[-1][1] else l[-1]] + (l[1:] if l[0][1] <= l[-1][1] else l[::-1][1:]); l = l[::3] + [l[-1]]; r.append([[round((x - min(xs)) * s, 1), round((y - min(ys)) * s, 1)] for x, y in l])
    return sorted(r, key=lambda l: (min(p[0] for p in l) + min(p[1] for p in l)))


if __name__ == "__main__":
    d = {}
    for name, f in FONTS.items():
        p = os.path.join(os.environ.get("WINDIR", r"C:\Windows"), "Fonts", f)
        if os.path.exists(p): ft = ImageFont.truetype(p, 110); d[name] = {c: strokes(c, ft) for c in "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789"}
    json.dump(d, open(sys.argv[1], "w")); print("%d hands" % len(d))
    if len(sys.argv) > 2:
        im = Image.new("L", (62 * 60, len(d) * 70), 255); D = ImageDraw.Draw(im)
        for r, h in enumerate(d.values()):
            for k, st in enumerate(h.values()):
                for i, l in enumerate(st): D.line([(k * 60 + 6 + x * .45, r * 70 + 8 + y * .5) for x, y in l], fill=(0, 110, 60, 160)[i % 4], width=2)
        w = im.width // 2; o = Image.new("L", (w, im.height * 2 + 10), 255); o.paste(im.crop((0, 0, w, im.height)), (0, 0)); o.paste(im.crop((w, 0, im.width, im.height)), (0, im.height + 10)); o.save(sys.argv[2])
