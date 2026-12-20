// SPDX-License-Identifier: Apache-2.0
package fit3.ask;

import java.text.Normalizer;

/** Turns an AI's text into what the band's font can show: plain ASCII, no Markdown. */
final class Plain {
    private static final String[][] SIGNS = {{"\u2018", "'"}, {"\u2019", "'"}, {"\u201c", "\""}, {"\u201d", "\""}, {"\u2013", "-"}, {"\u2014", "-"}, {"\u2212", "-"}, {"\u2010", "-"}, {"\u2011", "-"}, {"\u2026", "..."}, {"\u2022", "-"}, {"\u00b7", "-"}, {"\u00b0", " deg "}, {"\u00d7", "x"}, {"\u00f7", "/"}, {"\u2248", "about "},
        {"\u2264", "<="}, {"\u2265", ">="}, {"\u2260", "!="}, {"\u2192", "->"}, {"\u20ac", "EUR "}, {"\u00a3", "GBP "}, {"\u20b9", "Rs "}, {"\u20a8", "Rs "}, {"\u00df", "ss"}, {"\u00e6", "ae"}, {"\u00f8", "o"}, {"\u0142", "l"}, {"\u0131", "i"}, {"\u00bd", "1/2"}, {"\u00bc", "1/4"}, {"\u00be", "3/4"}, {"\u00b2", "^2"}, {"\u00b3", "^3"}, {"\u00b5", "u"}, {"\u03c0", "pi"}};
    static String of(String s) {
        s = s.replace("\r", "").replaceAll("(?m)^\\s*```.*$", "").replaceAll("(?m)^\\s*#{1,6}\\s+", "").replaceAll("(?m)^(\\s*)[*+]\\s+", "$1- ").replaceAll("\\[([^\\]\\n]+)\\]\\((https?:[^)\\s]+)\\)", "$1").replaceAll("\\*\\*(.+?)\\*\\*", "$1").replaceAll("(?<![\\w*])\\*(\\S[^*\\n]*?)\\*(?![\\w*])", "$1").replaceAll("`([^`\\n]+)`", "$1").replace("\\(", "").replace("\\)", "");
        for (String[] x : SIGNS) s = s.replace(x[0], x[1]);
        s = Normalizer.normalize(s, Normalizer.Form.NFKD).replace('\u00a0', ' ').replace('\t', ' ').replaceAll("[^\\n -~]", "");
        return s.replaceAll(" +([,.;:!?\\n])", "$1").replaceAll(" {2,}", " ").replaceAll("\\n{3,}", "\n\n").trim();
    }
    /** true when most of the letters are of a script the band cannot show */
    static boolean lost(String s) { int all = 0, gone = 0; for (int c : s.codePoints().toArray()) if (Character.isLetter(c)) { all++; if (Character.UnicodeScript.of(c) != Character.UnicodeScript.LATIN) gone++; } return gone * 3 > all; }
    /** at most `max` bytes of ASCII, cut after a sentence or a word */
    static String cut(String s, int max) {
        if (s.length() <= max) return s; s = s.substring(0, max - 4); int p = Math.max(s.lastIndexOf(". "), s.lastIndexOf('\n')), w = s.lastIndexOf(' ');
        return (p > max * 3 / 4 ? s.substring(0, p + 1).trim() : w > 0 ? s.substring(0, w) : s) + " ...";
    }
}
