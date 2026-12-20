// SPDX-License-Identifier: Apache-2.0
package fit3.ask;

import java.util.ArrayList;
import java.util.LinkedHashMap;
import java.util.List;
import java.util.Map;

/** Just enough JSON: Map, List, String, Double, Boolean, null. Plain Java, so that the AI part is tested on a PC. */
final class Json {
    private final String s; private int i; private int depth;
    private Json(String s) { this.s = s; }
    static Object parse(String s) { Json j = new Json(s); Object v = j.value(); j.space(); if (j.i != s.length()) throw j.bad(); return v; }
    private IllegalArgumentException bad() { return new IllegalArgumentException("not JSON at " + i); }
    private void space() { while (i < s.length() && s.charAt(i) <= ' ') i++; }
    private char next() { if (i >= s.length()) throw bad(); return s.charAt(i++); }
    private boolean at(char c) { space(); if (i < s.length() && s.charAt(i) == c) { i++; return true; } return false; }
    private Object word(String w, Object v) { if (!s.startsWith(w, i)) throw bad(); i += w.length(); return v; }
    private Object value() {
        space(); if (i >= s.length() || ++depth > 100) throw bad(); Object v; char c = s.charAt(i);
        if (c == '{') { i++; Map<String, Object> m = new LinkedHashMap<>(); if (!at('}')) do { space(); if (next() != '"') throw bad(); String k = string(); if (!at(':')) throw bad(); m.put(k, value()); } while (at(',') || end('}')); v = m; }
        else if (c == '[') { i++; List<Object> l = new ArrayList<>(); if (!at(']')) do l.add(value()); while (at(',') || end(']')); v = l; }
        else if (c == '"') { i++; v = string(); }
        else if (c == 't') v = word("true", true); else if (c == 'f') v = word("false", false); else if (c == 'n') v = word("null", null);
        else { int from = i; while (i < s.length() && "+-.eE0123456789".indexOf(s.charAt(i)) >= 0) i++; try { v = Double.valueOf(s.substring(from, i)); } catch (NumberFormatException e) { throw bad(); } }
        depth--; return v;
    }
    private boolean end(char c) { if (!at(c)) throw bad(); return false; }
    private String string() {
        StringBuilder b = new StringBuilder();
        for (char c; (c = next()) != '"'; ) {
            if (c != '\\') { b.append(c); continue; }
            c = next(); int k = "nrtbf".indexOf(c);
            if (c == 'u') { if (i + 4 > s.length()) throw bad(); try { b.append((char) Integer.parseInt(s.substring(i, i + 4), 16)); } catch (NumberFormatException e) { throw bad(); } i += 4; } else b.append(k >= 0 ? "\n\r\t\b\f".charAt(k) : c);
        }
        return b.toString();
    }
    /** The value under names and list positions; null when any step is missing. */
    static Object at(Object v, Object... path) {
        for (Object p : path) { if (p instanceof String) v = v instanceof Map ? ((Map<?, ?>) v).get(p) : null; else { int n = (Integer) p; v = v instanceof List && n < ((List<?>) v).size() ? ((List<?>) v).get(n) : null; } }
        return v;
    }
    static String quote(String t) {
        StringBuilder b = new StringBuilder("\""); for (char c : t.toCharArray()) { if (c == '"' || c == '\\') b.append('\\').append(c); else if (c < ' ') b.append(String.format("\\u%04x", (int) c)); else b.append(c); }
        return b.append('"').toString();
    }
}
