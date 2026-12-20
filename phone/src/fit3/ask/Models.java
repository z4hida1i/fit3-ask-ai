// SPDX-License-Identifier: Apache-2.0
package fit3.ask;

import java.util.ArrayList;
import java.util.List;
import java.util.regex.Matcher;
import java.util.regex.Pattern;

/** The free models OpenRouter offers at the moment, best guess first. The list comes from its public address, so new offers appear and ended ones go without an update of this app. */
final class Models {
    static final String URL = "https://openrouter.ai/api/v1/models", ANY = "openrouter/free"; static final int TRIES = 4;
    static final class Model { final String id, name; final double made; Model(String id, String name, double made) { this.id = id; this.name = name; this.made = made; } }
    /** Until the first list arrives. */
    static final List<Model> FIRST = List.of(new Model("google/gemma-4-31b-it:free", "Gemma 4 31B", 0), new Model("google/gemma-4-26b-a4b-it:free", "Gemma 4 26B A4B", 0), new Model("z-ai/glm-5.3:free", "GLM 5.3", 0));
    /** Families of general chat models, in the order to try them; the rest follow, newest first. */
    private static final Pattern[] ORDER = {Pattern.compile("/gemma-.*"), Pattern.compile("/(glm|qwen|llama|deepseek|mistral|gpt-oss|kimi|minimax).*"), Pattern.compile("/nemotron.*(lightning|super|ultra).*")};
    private static final Pattern SPECIAL = Pattern.compile("toolcall|guard|safety|moderation|embed|rerank|coder|translate|ocr|-vl"), SMALL = Pattern.compile("[-/][0-4](\\.\\d+)?b\\b"), SIZE = Pattern.compile("-(\\d+)b");
    private static int rank(Model m) { if (SMALL.matcher(m.id).find()) return 9; for (int i = 0; i < ORDER.length; i++) if (ORDER[i].matcher(m.id.substring(m.id.indexOf('/'))).matches()) return i; return 8; }
    private static int size(String id) { Matcher m = SIZE.matcher(id); return m.find() ? Integer.parseInt(m.group(1)) : 0; }
    private static String pretty(String n) { n = n.replace("(free)", "").trim(); int c = n.indexOf(": "); return c > 0 ? n.substring(c + 2) : n; }

    /** null when it is not the list */
    static List<Model> parse(String body) {
        Object d; try { d = Json.at(Json.parse(body), "data"); } catch (IllegalArgumentException e) { return null; }
        if (!(d instanceof List)) return null; List<Model> l = new ArrayList<>();
        for (Object o : (List<?>) d) {
            Object id = Json.at(o, "id"), name = Json.at(o, "name"), made = Json.at(o, "created"), out = Json.at(o, "architecture", "output_modalities"), in = Json.at(o, "architecture", "input_modalities");
            if (!(id instanceof String) || !((String) id).matches("[a-z0-9-]+/[A-Za-z0-9._-]+:free") || SPECIAL.matcher((String) id).find()) continue;
            if (!"0".equals(Json.at(o, "pricing", "prompt")) || !"0".equals(Json.at(o, "pricing", "completion")) || !(out instanceof List) || !((List<?>) out).contains("text") || !(in instanceof List) || !((List<?>) in).contains("text")) continue;
            l.add(new Model((String) id, pretty(name instanceof String ? (String) name : (String) id), made instanceof Double ? (Double) made : 0));
        }
        l.sort((a, b) -> { int r = rank(a) - rank(b); if (r != 0) return r; if (rank(a) == 0 && size(a.id) != size(b.id)) return size(b.id) - size(a.id); return Double.compare(b.made, a.made); });
        return l.isEmpty() ? null : l;
    }
    static String save(List<Model> l) { StringBuilder b = new StringBuilder("["); for (Model m : l) b.append(b.length() > 1 ? "," : "").append('[').append(Json.quote(m.id)).append(',').append(Json.quote(m.name)).append(']'); return b.append(']').toString(); }
    static List<Model> load(String s) {
        List<Model> l = new ArrayList<>();
        if (s != null) try { for (Object o : (List<?>) Json.parse(s)) l.add(new Model((String) Json.at(o, 0), (String) Json.at(o, 1), 0)); } catch (RuntimeException e) { l.clear(); }
        return l.isEmpty() ? FIRST : l;
    }
    /** What to ask, in order: the chosen one, then the best few, then OpenRouter's own pick of any free model. */
    static List<String> order(List<Model> l, String chosen) {
        List<String> o = new ArrayList<>(); if (chosen != null) o.add(chosen);
        for (Model m : l) if (o.size() < TRIES && !o.contains(m.id)) o.add(m.id);
        o.add(ANY); return o;
    }
    static String name(List<Model> l, String id) {
        for (Model m : l) if (m.id.equals(id) || m.id.startsWith(id + ":") || id.startsWith(m.id.replace(":free", "") + "-20")) return m.name;
        return id.substring(id.indexOf('/') + 1).replace(":free", "");
    }
}
