// SPDX-License-Identifier: Apache-2.0
package fit3.ask;

/** What is waiting for a visit to the band, and how long trying makes sense. Plain Java: tested on a PC. A question goes first; the dictionary, which takes long, last. */
final class Work {
    static final long PATIENCE = 85_000;          // the band shows "No answer" 100 seconds after it asked
    private String ask; private boolean ready, dict, busy; private long since;
    /** true: somebody has to start working */
    synchronized boolean add(String s, long now) {
        if (s.equals(Talk.DICT)) dict = true; else if (s.equals(Talk.READY)) ready = true;
        else { if (!s.equals("ASK") || ask == null) ask = s; if (!s.equals("ASK") || since == 0) since = now; }      // a plain "ASK" is the band repeating itself
        return !busy;
    }
    /** true: the caller works now; false: somebody does already */
    synchronized boolean begin() { if (busy) return false; busy = true; return true; }
    /** The next thing to do; null: nothing is left, and the work is over. */
    synchronized String take() {
        if (ask != null) { String s = ask; ask = null; return s; }
        if (ready) { ready = false; return Talk.READY; } if (dict) { dict = false; return Talk.DICT; }
        busy = false; since = 0; return null;
    }
    /** The question was answered: the band's own repeat of it is not needed. */
    synchronized void answered() { if ("ASK".equals(ask)) ask = null; if (ask == null) since = 0; }
    synchronized boolean question() { return ask != null; }
    /** After the connection failed: try `s` once more? A question that came meanwhile goes first. */
    synchronized boolean again(String s, long now, int tries) {
        if (s.equals(Talk.DICT) || s.equals(Talk.READY)) { if (ask != null) { if (s.equals(Talk.DICT)) dict = true; else ready = true; return false; } return tries < 2; }
        if (ask != null && !ask.equals("ASK")) return false;
        boolean more = since == 0 ? tries < 2 : Math.abs(now - since) < PATIENCE; if (!more) { ask = null; since = 0; }      // too late for the band's repeat as well
        return more;
    }
    synchronized boolean working() { return busy; }
}
