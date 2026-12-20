// SPDX-License-Identifier: Apache-2.0
package fit3.ask;

import java.io.IOException;
import java.util.ArrayList;
import java.util.List;

/** One visit to the band: fetch the question, ask the AI, write the answer. Plain Java: tested on a PC. */
final class Talk {
    static final String DICT = "ASK DICT";        // the band has no dictionary yet
    static final String READY = "READY";          // from our own app: only write the ready-made questions
    static final int KEPT = 20, BACK = 4;         // answers remembered; how many of them a follow-up takes along
    interface Brain { Ai.Got answer(List<Ai.Turn> before, String q) throws Ai.Trouble; }
    /** What the phone remembers between visits. */
    interface Words { byte[] load() throws IOException; void alive() throws IOException; }      // alive: the transfer moves on
    interface Memory { String load(String name); void save(String name, String value); }
    static boolean isSignal(String t) { return t != null && (t.equals("ASK") || t.startsWith("ASK ")); }

    static final class Kept { int id, prev; String q, a, by; }
    /** oldest first */
    static List<Kept> kept(Memory m) {
        List<Kept> l = new ArrayList<>(); String s = m.load("talk"); if (s == null) return l;
        try { for (Object o : (List<?>) Json.parse(s)) { Kept k = new Kept(); k.id = ((Double) Json.at(o, 0)).intValue(); k.prev = ((Double) Json.at(o, 1)).intValue(); k.q = (String) Json.at(o, 2); k.a = (String) Json.at(o, 3); k.by = (String) Json.at(o, 4); l.add(k); } } catch (RuntimeException e) { l.clear(); }
        return l;
    }
    private static Kept find(List<Kept> l, int id) { for (int i = l.size() - 1; i >= 0; i--) if (l.get(i).id == id) return l.get(i); return null; }
    private static void keep(Memory m, List<Kept> l, Msg q, String a, String by) {
        l.removeIf(k -> k.id == q.id); Kept n = new Kept(); n.id = q.id; n.prev = q.prev; n.q = q.text; n.a = a; n.by = by; l.add(n); while (l.size() > KEPT) l.remove(0);
        StringBuilder b = new StringBuilder("["); for (Kept k : l) b.append(b.length() > 1 ? "," : "").append('[').append(k.id).append(',').append(k.prev).append(',').append(Json.quote(k.q)).append(',').append(Json.quote(k.a)).append(',').append(k.by == null ? "null" : Json.quote(k.by)).append(']'); m.save("talk", b.append(']').toString());
    }
    /** the ready-made questions as typed on the phone, in the form the band reads: at most 8 lines of 190 letters */
    static String ready(String s) { StringBuilder b = new StringBuilder(); int n = 0; for (String l : s.split("\n")) { l = Plain.of(l).replace('\n', ' '); if (l.isEmpty() || n == 8) continue; if (l.length() > 190) l = l.substring(0, 190); if (b.length() + l.length() + 1 > Msg.TEXT) break; b.append(n++ > 0 ? "\n" : "").append(l); } return b.toString(); }

    private static final String EDITION = "" + Msg.DICT_EDITION;
    static final int SENDS = 6;                   // of the dictionary in a day: a band that cannot keep it (full, or the link breaks) must not empty two batteries
    static long clock() { return System.currentTimeMillis() + skew; } static long skew;          // tests move it
    private static long[] sends(Memory m) { long[] r = {0, 0, 0}; String s = m.load("dict"); if (s != null) try { String[] p = s.split(":"); for (int i = 0; i < 3; i++) r[i] = Long.parseLong(p[i]); } catch (RuntimeException e) { r = new long[]{0, 0, 0}; } return r; }      // day, how often, when it last arrived
    private static void sends(Memory m, long[] r) { m.save("dict", r[0] + ":" + r[1] + ":" + r[2]); }
    /** `asked`: the band itself asked for it. A question or a second request made while the dictionary was on its way still says that it is missing. */
    private static boolean just(long[] r, boolean asked) { return Math.abs(clock() - r[2]) < (asked ? 20_000L : 600_000L); }

    /** Returns what to show on the phone. Safe to repeat: a question that was answered already is not asked again. */
    static String visit(BandFiles f, String signal, Memory m, Brain brain, Words words) throws IOException {
        String done = null; boolean dict = signal.equals(DICT);
        if (!signal.equals(READY) && !dict) {
            Msg q = Msg.decode(f.read(Msg.Q, 4096)); if (q == null) throw new IOException("The signal arrived, but the question could not be read from the band.");
            List<Kept> l = kept(m); Kept old = find(l, q.id); String a, why = null;
            if (old != null && old.prev == q.prev && old.q.equals(q.text)) a = old.a;
            else {
                List<Ai.Turn> before = new ArrayList<>(); int p = q.prev; for (int i = 0; i < BACK && p != 0; i++) { Kept k = find(l, p); if (k == null || (i > 0 && k.id >= q.id)) break; before.add(0, new Ai.Turn(k.q, k.a)); p = k.prev == k.id ? 0 : k.prev; }
                if (q.prev != 0 && before.isEmpty()) { a = null; why = "The phone no longer has that conversation. Ask it as a new question."; }
                else try { if (q.wantsReceipt()) f.write(Msg.G, q.receipt(), n -> {}); Ai.Got g = brain.answer(before, q.text); a = g.text; keep(m, l, q, a, g.by); } catch (Ai.Trouble e) { a = null; why = e.getMessage(); }
            }
            f.write(Msg.A, Msg.answer(q, a != null ? a : why, a == null), n -> {}); done = a != null ? "Answered." : why; int has = q.dict & 255; dict = (q.dict & 0xff00) == Msg.DICT_ASK && (has == 0 || (has != Msg.DICT_EDITION && !EDITION.equals(m.load("dict_is"))));      // a newer one goes out once: an older band app does not say that it has it
        }
        String r = m.load("ready");
        if (r != null && !r.equals(m.load("ready_sent"))) try { f.write(Msg.R, new Msg(0, 0, r).encode(), n -> {}); m.save("ready_sent", r); if (done == null) done = "Your ready questions are on the band."; } catch (IOException e) { if (done == null) throw e; }      // the answer is there: that counts
        long[] r3 = sends(m); long day = clock() / 86_400_000L; if (r3[0] != day) { r3[0] = day; r3[1] = 0; }
        if (dict && just(r3, done == null)) { dict = false; if (done == null) done = "The full dictionary is on the band."; }
        if (dict && r3[1] >= SENDS) { dict = false; if (done == null) done = "The dictionary did not stay on the band. Its storage may be full. The app tries again tomorrow."; }
        if (dict) try { r3[1]++; sends(m, r3); f.write(Msg.D, words.load(), n -> words.alive()); r3[2] = clock(); sends(m, r3); m.save("dict_is", EDITION); if (done == null) done = "The full dictionary is on the band."; } catch (IOException e) { if (done == null) throw e; }      // it asks again the next time
        return done == null ? "Nothing to do." : done;
    }
}
