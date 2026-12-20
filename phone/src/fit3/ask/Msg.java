// SPDX-License-Identifier: Apache-2.0
package fit3.ask;

import java.nio.ByteBuffer;
import java.nio.ByteOrder;
import java.nio.charset.StandardCharsets;
import java.util.zip.CRC32;

/** The records of band/ask.c: q.bin (the question, written by the band), a.bin (the answer), r.bin (the ready-made questions) and d.bin (the dictionary of its keyboard). All text is ASCII. */
final class Msg {
    static final int SHORT = 1024, TEXT = 999, LONG = 4096, ANSWER = 3050, MAGIC_Q = 0x514b5341, MAGIC_A = 0x414b5341;
    static final String Q = "/user/ask/q.bin", A = "/user/ask/a.bin", R = "/user/ask/r.bin", D = "/user/ask/d.bin", G = "/user/ask/g.bin";
    final int id, prev; final String text; int dict;          // dict: what the band says about its dictionary
    static final int GOT_ASK = 0x10000, MAGIC_G = 0x474b5341, DICT_ASK = 0xd100, DICT_EDITION = 2;
    Msg(int id, int prev, String text) { this.id = id; this.prev = prev; this.text = text; }
    static int crc(byte[] b, int from, int to) { CRC32 c = new CRC32(); c.update(b, from, to - from); return (int) c.getValue(); }
    private static byte[] seal(ByteBuffer b) { b.putInt(4, crc(b.array(), 8, b.capacity())); return b.array(); }
    private static byte[] ascii(String s, int max) { return (s.length() > max ? s.substring(0, max) : s).getBytes(StandardCharsets.US_ASCII); }
    byte[] encode() { byte[] t = ascii(text, TEXT); ByteBuffer b = ByteBuffer.allocate(SHORT).order(ByteOrder.LITTLE_ENDIAN); b.putInt(MAGIC_Q).putInt(0).putInt(id).putInt(prev).putInt(t.length).putInt(0).put(t); return seal(b); }
    /** `bad`: the text is what went wrong, not an answer */
    static byte[] answer(Msg q, String text, boolean bad) {
        byte[] t = ascii(q.text, TEXT), a = ascii(text, ANSWER); ByteBuffer b = ByteBuffer.allocate(LONG).order(ByteOrder.LITTLE_ENDIAN);
        b.putInt(MAGIC_A).putInt(0).putInt(q.id).putInt(q.prev).putInt(bad ? 1 : 0).putInt(t.length).putInt(a.length).putInt(0).put(t).put((byte) 0).put(a); return seal(b);
    }
    /** The receipt: the phone has the question. Only for a band app that asks for it: an older one knows nothing of it. */
    boolean wantsReceipt() { return (dict & 0xff00) == DICT_ASK && (dict & GOT_ASK) != 0; }
    byte[] receipt() { return ByteBuffer.allocate(12).order(ByteOrder.LITTLE_ENDIAN).putInt(MAGIC_G).putInt(id).putInt(~id).array(); }
    /** null when the bytes are not a whole, intact question */
    static Msg decode(byte[] a) {
        if (a == null || a.length != SHORT) return null; ByteBuffer b = ByteBuffer.wrap(a).order(ByteOrder.LITTLE_ENDIAN);
        if (b.getInt() != MAGIC_Q || b.getInt() != crc(a, 8, SHORT)) return null; int id = b.getInt(), prev = b.getInt(), n = b.getInt(); if (n < 0 || n > TEXT) return null;
        int d = b.getInt(); Msg m = new Msg(id, prev, new String(a, 24, n, StandardCharsets.ISO_8859_1)); m.dict = d; return m;
    }
}
