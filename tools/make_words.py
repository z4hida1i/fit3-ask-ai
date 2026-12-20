# SPDX-License-Identifier: Apache-2.0
"""phone/assets/d.bin, the dictionary the phone app puts on the band, from dict/en_wordlist.combined (Android's LatinIME, Apache-2.0: dict/NOTICE) and words.txt; and band/words.h, the few words the band app has without it.
d.bin: 8 words of header (VERSION: the format; EDITION: the words in it, 0 in the first one); for the common and then the rare words 26 * 26 + 1 offsets, by first and last letter; the entries; the usual next words as text; the magic number again.
Entry: letters shared with the entry before << 4 | letters that follow; how common 0-31 << 3 | 1 a name, 2 all capitals, 3 Roman Urdu; the letters, 26 an apostrophe. Without the first and the last letter."""
import os, re, struct
HERE = os.path.dirname(os.path.abspath(__file__)); V = "aeiou"; MAGIC = 0x444b5341; VERSION = 1; EDITION = 2; COMMON = 72; LONGEST = 20
code = lambda s: bytes(26 if c == "'" else ord(c) - 97 for c in s)


def forms(w, tail):
    yield w
    if not tail: return
    yield w[:-1] + "ies" if w[-1] == "y" and w[-2] not in V else w + ("es" if w.endswith(("s", "sh", "ch", "x", "z")) else "s")
    if tail == "*": yield w[:-1] + "ied" if w[-1] == "y" and w[-2] not in V else w + ("d" if w[-1] == "e" else "ed"); yield (w[:-1] if w[-1] == "e" else w) + "ing"


def own():
    out, group = {}, 0
    for line in open(os.path.join(HERE, "words.txt"), encoding="ascii"):
        if line.startswith("#"): continue
        if line.startswith("="): group = int(line[1:]); continue
        for t in line.split():
            m = re.fullmatch(r"([a-z']+)([+*]?)", t); assert m, t
            for i, w in enumerate(forms(m[1], m[2])): out[w] = min(out.get(w, 3), group if i == 0 else min(3, group + 1))
    return out


TWO = set("to of in is on as by at an he it or we be me go so my no up us if do km ok uk mm dr cm ex mr am ft pc vs kg ad pm lb id oh uv iq hi yo oz ml ox pi ma pa eu tv ai ah uh um ha".split())      # the list is full of two-letter abbreviations
def fits(w): return re.fullmatch(r"[a-z][a-z']*[a-z]", w) and len(w) <= LONGEST


def android():
    out = {}
    for line in open(os.path.join(HERE, "dict", "en_wordlist.combined"), encoding="utf-8"):
        m = re.match(r" word=([^,]+),f=(\d+)", line)
        if not m or "not_a_word" in line or "flags=nonword" in line or "possibly_offensive" in line: continue
        w, f = m[1], int(m[2]); low = w.lower()
        if len(low.replace("'", '')) == 2 and low not in TWO and low not in ("i'm", "i'd"): continue
        if f and fits(low) and (low not in out or f > out[low][0]): out[low] = (f, 2 if w.isupper() else 1 if w[0].isupper() else 0)
    return out


def main():
    mine, w = own(), android(); GIVEN = {0: 176, 1: 150, 2: 112, 3: 80}
    english = {x: f for x, (f, _) in w.items()}
    for x, g in mine.items():
        if fits(x) and x not in w: w[x] = (GIVEN[g], 1 if x.startswith(("i'", "i")) and x in ("i'm", "i'll", "i've", "i'd") else 0)
    for x in re.findall(r"^[^#].*", open(os.path.join(HERE, "dict", "urdu.txt"), encoding="ascii").read(), re.M):
        for x in x.split():
            if len(x) > 1 and english.get(x, 0) < 88: w[x] = (max(88, w[x][0] if x in w else 0), 3)      # 3: Roman Urdu. The list has few of them, and those as something rare
    for x, f in ("i'm", 185), ("i'll", 168), ("i've", 168), ("i'd", 160): w[x] = (f, 1)       # the list has some of them far too low
    tiers = [{}, {}]
    for x, (f, cap) in w.items(): tiers[f < COMMON].setdefault((ord(x[0]) - 97) * 26 + ord(x[-1]) - 97, []).append(x)
    at, index, body, left, n = 32 + 2 * 677 * 4, [], bytearray(), [], 0
    for t in tiers:
        for k in range(676):
            index.append(at + len(body)); last = ""
            for x in sorted(t.get(k, ())):
                m, s = x[1:-1], 0
                while s < min(len(m), len(last), 15) and m[s] == last[s]: s += 1
                if len(m) - s > 15: left.append(x); continue
                body += bytes((s << 4 | len(m) - s, min(31, w[x][0] >> 3) << 3 | w[x][1])) + code(m[s:]); last = m; n += 1
        index.append(at + len(body))
    pairs = open(os.path.join(HERE, "dict", "pairs.txt"), encoding="ascii").read().encode(); po = at + len(body); size = po + len(pairs) + 4
    d = struct.pack("<8I", MAGIC, VERSION, size, n, po, len(pairs), EDITION, 0) + struct.pack("<1354I", *index) + bytes(body) + pairs + struct.pack("<I", MAGIC); assert len(d) == size
    os.makedirs(os.path.join(HERE, "..", "phone", "assets"), exist_ok=True); open(os.path.join(HERE, "..", "phone", "assets", "d.bin"), "wb").write(d)
    big = sorted(((index[i + 1] - index[i]) for i in list(range(676)) + list(range(677, 1353))), reverse=True)[:3]
    print("d.bin: %d words, %d bytes, common part %d, largest buckets %s, left out %s" % (n, size, index[676] - at, big, left))
    b, last, c = bytearray(), "", 0
    for x in sorted([x for x in mine if mine[x] < 2 and fits(x) and len(x) < 16][:110] + ["hello", "thanks", "please"]):
        s = 0
        while s < min(len(x), len(last)) and x[s] == last[s]: s += 1
        if s == len(x): s -= 1
        z = bytearray(code(x[s:])); z[0] |= mine[x] << 5; b.append(s << 4 | len(x) - s); b += z; last = x; c += 1
    with open(os.path.join(HERE, "..", "band", "words.h"), "w", newline="\n") as f:
        f.write("/* made by tools/make_words.py from tools/words.txt: the %d words the band app has before the phone sent the dictionary */\n#define WORDS_SIZE %du\n#define DICT_MAGIC %#xu\n#define DICT_VERSION %du\nstatic const u8 WORDS[WORDS_SIZE] = {\n" % (c, len(b), MAGIC, VERSION))
        for i in range(0, len(b), 40): f.write(",".join(map(str, b[i:i + 40])) + ",\n")
        f.write("};\n")
    print("words.h: %d words, %d bytes" % (c, len(b)))


if __name__ == "__main__": main()
