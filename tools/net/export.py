# SPDX-License-Identifier: Apache-2.0
"""band/net.h from what train.py saved: export.py in.pt out.h"""
import sys, zlib, numpy as np, torch
st, keep = torch.load(sys.argv[1], weights_only=False); W1, b1, W2, b2 = [st[k].double().numpy() for k in ("0.weight", "0.bias", "3.weight", "3.bias")]; U = 12.0
s = np.maximum(np.abs(W1).max(1), 1e-6) / 7.5 * .75; q1 = np.clip(np.round(W1 / s[:, None]), -8, 7).astype(int); B = np.round(b1 / s * 128).astype(int)
V = W2 * s; t = np.abs(V).max(1) / 7.5 * .8; q2 = np.clip(np.round(V / t[:, None]), -8, 7).astype(int); M = np.round(t / 128 * 8 * 64 * U * 4096).astype(int); C = np.round(b2 * U).astype(int); C -= C.min()
pack = lambda q: bytes(int((a & 15) | (b & 15) << 4) for a, b in q.reshape(-1, 2)); n1, n2 = pack(q1), pack(q2); NH, NF = q1.shape; SEE = int(sys.argv[3]) if len(sys.argv) > 3 else 10
arr = lambda ty, n, v: "static const %s %s[%d] = {%s};\n" % (ty, n, len(v), ",".join(map(str, v))); wide = lambda v: "i32" if np.abs(v).max() > 32767 else "short"
open(sys.argv[2], "w", newline="\n").write("/* made by tools/net/export.py: the network that reads drawn letters, %d numbers in, %d between, 37 out (a-z, 0-9, not one letter). Learned from UJIpenchars2 (see NOTICE) */\n#define NF %du\n#define NH %du\n#define NET_ID 0x%xu\n#ifndef NET_SEE\n#define NET_SEE %d\n#endif\n" % (NF, NH, NF, NH, zlib.crc32(n1 + n2) & 0xffffffff, SEE)
    + arr("u8", "NET1", list(n1)) + arr(wide(B), "NETB", B) + arr("u8", "NET2", list(n2)) + arr(wide(M), "NETM", M) + arr("short", "NETC", C))
print("net.h: %d bytes, M up to %d, B up to %d" % (len(n1) + len(n2) + len(B) * (4 if wide(B) == "i32" else 2) + 37 * (2 + (4 if wide(M) == "i32" else 2)), M.max(), np.abs(B).max()))
