// SPDX-License-Identifier: Apache-2.0
package fit3.ask;

import java.io.ByteArrayOutputStream;
import java.io.IOException;
import java.io.InputStream;
import java.net.HttpURLConnection;
import java.net.URL;
import java.nio.charset.StandardCharsets;
import java.security.MessageDigest;
import java.util.Base64;
import java.util.List;

/** Asks the AI. Two ways in: OpenRouter (a sign-in, no key to copy) or a Gemini key. Only free OpenRouter models are ever named here. */
final class Ai {
    /** A problem in words for the band's screen. */
    static final class Trouble extends IOException { 
        /** `connect`: the account is the problem; `last`: another AI would not help */
        final boolean connect, last; Trouble(String s, boolean connect) { this(s, connect, false); } Trouble(String s, boolean connect, boolean last) { super(s); this.connect = connect; this.last = last; }
    }
    static final class Turn { final String q, a; Turn(String q, String a) { this.q = q; this.a = a; } }
    static final class Reply { final int code; final String body; Reply(int code, String body) { this.code = code; this.body = body; } }
    interface Web { /** body null: a GET */ Reply post(String url, String header, String value, String body, int timeout) throws IOException; }
    static final String[] GEMINI = {"gemini-flash-latest", "gemini-3.5-flash-lite"};
    /** The ways to an AI that this phone has. `chosen`: the model the user picked, null: automatic. */
    static final class Access { final String router, gemini, chosen; final List<Models.Model> models; Access(String router, String gemini, String chosen, List<Models.Model> models) { this.router = router; this.gemini = gemini; this.chosen = chosen; this.models = models; } }
    /** An answer and who gave it. */
    static final class Got { final String text, by; Got(String text, String by) { this.text = text; this.by = by; } }
    static final int PATIENCE = 60_000, OFFLINE = 4; static int wait = 3000;          // tests do not wait

    static boolean isRouter(String key) { return key.startsWith("sk-or-"); }
    /** what was pasted, as a key; null: cannot be one */
    static String key(String s) { s = s.trim(); return s.matches("[A-Za-z0-9._-]{20,300}") && (isRouter(s) || s.startsWith("AIza") || s.startsWith("AQ.")) ? s : null; }
    static String system(String now) {
        return "You answer questions on a small wrist band (about 20 letters per line). Be correct, direct and short: usually under 60 words, up to 250 when the user asks for more. Plain text only: no Markdown, no tables, no emoji, no links. "
            + "The band can show only basic Latin letters (ASCII). If the user writes in another language with Latin letters, such as Roman Urdu or Hindi, reply in that language with Latin letters. "
            + "You cannot look things up online: for live facts such as weather, prices or news, say so in one sentence. The phone's date and time: " + now + ".";
    }
    private static String ask(String k, String v) { return "{" + Json.quote(k) + ":" + Json.quote(v); }
    static String routerBody(String model, String system, List<Turn> before, String q) {
        StringBuilder b = new StringBuilder(ask("model", model)).append(",\"max_tokens\":2000,\"messages\":[").append(ask("role", "system")).append(",\"content\":").append(Json.quote(system)).append('}');
        for (Turn t : before) b.append(",{\"role\":\"user\",\"content\":").append(Json.quote(t.q)).append("},{\"role\":\"assistant\",\"content\":").append(Json.quote(t.a)).append('}');
        return b.append(",{\"role\":\"user\",\"content\":").append(Json.quote(q)).append("}]}").toString();
    }
    static String geminiBody(String system, List<Turn> before, String q) {
        StringBuilder b = new StringBuilder("{\"systemInstruction\":{\"parts\":[{\"text\":").append(Json.quote(system)).append("}]},\"generationConfig\":{\"maxOutputTokens\":4000},\"contents\":[");
        for (Turn t : before) b.append("{\"role\":\"user\",\"parts\":[{\"text\":").append(Json.quote(t.q)).append("}]},{\"role\":\"model\",\"parts\":[{\"text\":").append(Json.quote(t.a)).append("}]},");
        return b.append("{\"role\":\"user\",\"parts\":[{\"text\":").append(Json.quote(q)).append("}]}]}").toString();
    }
    /** The answer, ready for the band. When one model is busy, gone or used up, the next one is asked; after OpenRouter's, Gemini. */
    static Got answer(Web web, Access a, String now, List<Turn> before, String q) throws Trouble {
        if (a.router == null && a.gemini == null) throw new Trouble("Ask AI is not connected to an AI yet. Open Ask AI on the phone and tap Connect.", true);
        long end = System.currentTimeMillis() + PATIENCE; Trouble first = null;
        if (a.router != null) try { return ask(web, a.router, Models.order(a.models, a.chosen), a.models, now, before, q, end); } catch (Trouble e) { first = e; if (a.gemini == null || e.last) throw e; }
        try { return ask(web, a.gemini, java.util.Arrays.asList(GEMINI), a.models, now, before, q, end); } catch (Trouble e) { throw first == null || e.last ? e : first; }
    }
    private static Got ask(Web web, String key, List<String> models, List<Models.Model> names, String now, List<Turn> before, String q, long end) throws Trouble {
        boolean router = isRouter(key); String system = system(now); Trouble last = null;
        for (String model : models) {
            int left = (int) (end - System.currentTimeMillis()); if (left < 3000) break; Reply r = null;
            for (int off = 0; r == null; off++) try {
                r = router ? web.post("https://openrouter.ai/api/v1/chat/completions", "Authorization", "Bearer " + key, routerBody(model, system, before, q), Math.min(left, 25_000))
                    : web.post("https://generativelanguage.googleapis.com/v1beta/models/" + model + ":generateContent", "x-goog-api-key", key, geminiBody(system, before, q), Math.min(left, 25_000));
            } catch (java.net.SocketTimeoutException e) { last = new Trouble("The AI took too long. Try again.", false); break; }
            catch (IOException e) { if (off == OFFLINE || end - System.currentTimeMillis() < 30_000) throw new Trouble("The phone is not online.", false, true); try { Thread.sleep(wait); } catch (InterruptedException x) { throw new Trouble("Stopped.", false, true); } }      // a phone that just woke up needs a moment
            if (r == null) continue;
            Object j = null; try { j = Json.parse(r.body); } catch (IllegalArgumentException e) { /* a page, not an answer */ }
            int code = r.code; Object inner = Json.at(j, "error", "code"); if (code == 200 && inner instanceof Double) code = ((Double) inner).intValue();       // a fault in the middle arrives as 200
            if (code == 200 && Json.at(j, "error") == null) {
                if (blocked(j)) throw new Trouble("The AI did not want to answer this.", false, true);
                String t = text(j, router); if (t == null || t.trim().isEmpty()) { last = new Trouble("The AI sent an empty answer. Try again.", false); continue; }
                String p = Plain.of(t); if (Plain.lost(t) || p.isEmpty()) { last = new Trouble("The answer came in letters the band cannot show. Ask for it in Roman letters.", false); continue; }
                Object by = Json.at(j, "model"); return new Got(Plain.cut(p, Msg.ANSWER), router ? Models.name(names, by instanceof String ? (String) by : model) : "Gemini");
            }
            last = trouble(code, r.body, router); if (last.connect || code == 402 || (r.body != null && r.body.contains("free-models-per-day"))) throw last;      // the daily count is for the whole account: other models would not help
        }
        throw last != null ? last : new Trouble("The AI took too long. Try again.", false);
    }
    /** null: no list now */
    static List<Models.Model> models(Web web) { try { Reply r = web.post(Models.URL, null, null, null, 15_000); return r.code == 200 ? Models.parse(r.body) : null; } catch (IOException e) { return null; } }
    private static boolean blocked(Object j) { return Json.at(j, "promptFeedback", "blockReason") != null || "SAFETY".equals(Json.at(j, "candidates", 0, "finishReason")) || "content_filter".equals(Json.at(j, "choices", 0, "finish_reason")); }
    private static String text(Object j, boolean router) {
        if (router) { Object t = Json.at(j, "choices", 0, "message", "content"); return t instanceof String ? (String) t : null; }
        Object parts = Json.at(j, "candidates", 0, "content", "parts"); if (!(parts instanceof List)) return null; StringBuilder b = new StringBuilder();
        for (Object p : (List<?>) parts) if (Json.at(p, "text") instanceof String && !Boolean.TRUE.equals(Json.at(p, "thought"))) b.append(Json.at(p, "text"));
        return b.toString();
    }
    private static Trouble trouble(int code, String body, boolean router) {
        String b = body == null ? "" : body;
        if (code == 401 || b.contains("API_KEY_INVALID") || b.contains("reported as leaked")) return new Trouble("The AI no longer accepts this connection. Open Ask AI on the phone and connect again.", true);
        if (b.contains("data policy") || b.contains("privacy")) return new Trouble("OpenRouter needs one setting for free models. Open Ask AI on the phone: it shows which.", false);
        if (b.contains("location is not supported")) return new Trouble("Google does not offer this in your country. Connect with OpenRouter instead.", false);
        if (code == 429) return new Trouble(b.contains("per-day") || b.contains("PerDay") ? "Today's free questions are used up. Try again tomorrow, or add a Gemini key on the phone." : "The free AI is busy. Try again in a minute.", false);
        if (code == 402) return new Trouble("The AI account has a negative balance, which blocks free questions too.", false);
        return new Trouble("The AI could not answer (error " + code + "). Try again in a minute.", false);
    }

    // ---- signing in: the OpenRouter page sends the browser back to this phone with a code, which is exchanged for a key ----
    static String challenge(String verifier) { try { return Base64.getUrlEncoder().withoutPadding().encodeToString(MessageDigest.getInstance("SHA-256").digest(verifier.getBytes(StandardCharsets.US_ASCII))); } catch (java.security.NoSuchAlgorithmException e) { throw new IllegalStateException(e); } }
    static String secret() { byte[] b = new byte[32]; new java.security.SecureRandom().nextBytes(b); return Base64.getUrlEncoder().withoutPadding().encodeToString(b); }
    static String signIn(int port, String verifier, String state) { return "https://openrouter.ai/auth?callback_url=http%3A%2F%2Flocalhost%3A" + port + "%2Fconnected&code_challenge=" + challenge(verifier) + "&code_challenge_method=S256&key_label=Ask%20AI%20for%20Fit3&state=" + state; }
    /** The code in the first line of the browser's request; null: not our sign-in. */
    static String code(String line, String state) {
        java.util.regex.Matcher m = java.util.regex.Pattern.compile("^GET /connected\\?(\\S+) HTTP/1\\.[01]$").matcher(line == null ? "" : line); if (!m.matches()) return null; String code = null, st = null;
        for (String p : m.group(1).split("&")) { if (p.startsWith("code=")) code = p.substring(5); if (p.startsWith("state=")) st = p.substring(6); }
        return state.equals(st) && code != null && code.matches("[A-Za-z0-9._~%-]{1,500}") ? code : null;
    }
    static String exchange(Web web, String code, String verifier) throws IOException {
        try { code = java.net.URLDecoder.decode(code, "UTF-8"); } catch (IllegalArgumentException e) { throw new IOException("The sign-in did not work. Try again."); }
        Reply r = web.post("https://openrouter.ai/api/v1/auth/keys", null, null, ask("code", code) + ",\"code_verifier\":" + Json.quote(verifier) + ",\"code_challenge_method\":\"S256\"}", 20_000); Object k = null;
        try { k = Json.at(Json.parse(r.body), "key"); } catch (IllegalArgumentException e) { /* not an answer */ }
        if (r.code != 200 || !(k instanceof String) || key((String) k) == null) throw new IOException("OpenRouter did not accept the sign-in (" + r.code + "). Try again."); return (String) k;
    }

    static final Web NET = (url, header, value, body, timeout) -> {
        HttpURLConnection c = (HttpURLConnection) new URL(url).openConnection();
        try {
            c.setRequestMethod(body == null ? "GET" : "POST"); c.setConnectTimeout(Math.min(timeout, 10_000)); c.setReadTimeout(timeout); c.setInstanceFollowRedirects(false); if (header != null) c.setRequestProperty(header, value);
            if (body != null) { byte[] b = body.getBytes(StandardCharsets.UTF_8); c.setDoOutput(true); c.setRequestProperty("Content-Type", "application/json"); c.setFixedLengthStreamingMode(b.length); c.getOutputStream().write(b); }
            int code = c.getResponseCode(); InputStream in = code >= 400 ? c.getErrorStream() : c.getInputStream();
            ByteArrayOutputStream o = new ByteArrayOutputStream(); byte[] t = new byte[8192]; long end = System.currentTimeMillis() + timeout;
            if (in != null) for (int n; (n = in.read(t)) > 0; ) { o.write(t, 0, n); if (o.size() > 8 << 20) throw new IOException("too long"); if (System.currentTimeMillis() > end) throw new java.net.SocketTimeoutException(); }
            return new Reply(code, o.toString("UTF-8"));
        } finally { c.disconnect(); }
    };
}
