// SPDX-License-Identifier: Apache-2.0
package fit3.ask;

import android.Manifest;
import android.R.color;
import android.app.Activity;
import android.app.AlertDialog;
import android.content.ActivityNotFoundException;
import android.content.Intent;
import android.content.SharedPreferences;
import android.content.pm.PackageManager;
import android.content.res.ColorStateList;
import android.content.res.Configuration;
import android.graphics.drawable.ColorDrawable;
import android.graphics.drawable.GradientDrawable;
import android.graphics.drawable.RippleDrawable;
import android.net.Uri;
import android.os.Build;
import android.os.Bundle;
import android.provider.Settings;
import android.text.InputType;
import android.text.TextUtils;
import android.view.Gravity;
import android.view.View;
import android.view.WindowInsets;
import android.view.inputmethod.EditorInfo;
import android.view.inputmethod.InputMethodManager;
import android.widget.EditText;
import android.widget.FrameLayout;
import android.widget.LinearLayout;
import android.widget.ScrollView;
import android.widget.TextView;
import android.widget.Toast;
import java.util.ArrayList;
import java.util.List;

/** What is still to set up, a place to ask from the phone, the last answers and the settings. */
public final class MainActivity extends Activity {
    static final String READY = "Tell me an interesting fact\nGive me a quick healthy snack idea\nTeach me a useful English word\nA two minute stretch routine";
    private LinearLayout page; private EditText box; private int ink, soft, card, accent, onAccent, open; private boolean dark;
    private static volatile boolean trying; private static Ai.Got here; private static String asked = "";

    private int dp(float v) { return Math.round(v * getResources().getDisplayMetrics().density); }
    private boolean has(String p, int from) { return Build.VERSION.SDK_INT < from || checkSelfPermission(p) == PackageManager.PERMISSION_GRANTED; }
    private boolean allowed() { return has(Manifest.permission.BLUETOOTH_CONNECT, 31) && has(Manifest.permission.POST_NOTIFICATIONS, 33); }
    private SharedPreferences prefs() { return Link.prefs(this); }

    @Override protected void onCreate(Bundle b) {
        super.onCreate(b); dark = (getResources().getConfiguration().uiMode & Configuration.UI_MODE_NIGHT_MASK) == Configuration.UI_MODE_NIGHT_YES; int back;
        if (Build.VERSION.SDK_INT >= 31) {                              // the phone's own colours
            ink = getColor(dark ? color.system_neutral1_50 : color.system_neutral1_900); soft = getColor(dark ? color.system_neutral2_300 : color.system_neutral2_600); back = getColor(dark ? color.system_neutral1_900 : color.system_neutral1_50);
            card = getColor(dark ? color.system_neutral1_800 : color.system_neutral1_0); accent = getColor(dark ? color.system_accent1_200 : color.system_accent1_600); onAccent = getColor(dark ? color.system_accent1_800 : color.system_accent1_0);
        } else { ink = dark ? 0xfff2f2f6 : 0xff181a26; soft = dark ? 0xffa8abba : 0xff5c6072; card = dark ? 0xff20222d : 0xffffffff; accent = dark ? 0xffaab4ff : 0xff4350b5; onAccent = dark ? 0xff141a4a : 0xffffffff; back = dark ? 0xff11121a : 0xfff2f3f8; }
        getWindow().getDecorView().setBackgroundColor(back);
        if (Build.VERSION.SDK_INT >= 30 && !dark) { int f = android.view.WindowInsetsController.APPEARANCE_LIGHT_STATUS_BARS | android.view.WindowInsetsController.APPEARANCE_LIGHT_NAVIGATION_BARS; getWindow().getInsetsController().setSystemBarsAppearance(f, f); }
        page = new LinearLayout(this); page.setOrientation(LinearLayout.VERTICAL); page.setPadding(dp(16), dp(24), dp(16), dp(32)); page.setFocusableInTouchMode(true); page.setDefaultFocusHighlightEnabled(false);
        ScrollView s = new ScrollView(this); s.addView(page);
        s.setOnApplyWindowInsetsListener((v, in) -> {
            if (Build.VERSION.SDK_INT >= 30) { android.graphics.Insets i = in.getInsets(WindowInsets.Type.systemBars() | WindowInsets.Type.displayCutout() | WindowInsets.Type.ime()); v.setPadding(i.left, i.top, i.right, i.bottom); }
            else v.setPadding(0, in.getSystemWindowInsetTop(), 0, in.getSystemWindowInsetBottom());
            return in;
        });
        box = field(b == null ? "" : b.getString("box", ""), InputType.TYPE_CLASS_TEXT | InputType.TYPE_TEXT_FLAG_CAP_SENTENCES); box.setHint("Ask something here"); box.setHintTextColor(soft); box.setTextColor(ink); box.setTextSize(16); box.setBackground(null); box.setPadding(0, 0, 0, 0);
        box.setImeOptions(EditorInfo.IME_ACTION_SEND); box.setOnEditorActionListener((v, a, e) -> { here(); return true; });
        setContentView(s); draw();
    }
    @Override protected void onSaveInstanceState(Bundle b) { super.onSaveInstanceState(b); b.putString("box", box.getText().toString()); }
    @Override protected void onStart() { super.onStart(); Link.onChange = () -> runOnUiThread(this::draw); if (allowed()) Link.show(this); draw(); Link.refreshLater(this); }
    @Override protected void onStop() { super.onStop(); Link.onChange = null; }
    @Override public void onRequestPermissionsResult(int code, String[] p, int[] r) {
        if (allowed()) Link.show(this); else if (r.length > 0) startActivity(new Intent(Settings.ACTION_APPLICATION_DETAILS_SETTINGS, Uri.parse("package:" + getPackageName())));
        draw();
    }

    private void draw() {
        if (isDestroyed()) return;
        boolean typing = box.hasFocus(); if (box.getParent() != null) ((LinearLayout) box.getParent()).removeView(box);
        page.removeAllViews(); Ai.Access ai = Link.access(this); boolean on = ai.router != null || ai.gemini != null; LinearLayout c;
        List<Talk.Kept> talk = Talk.kept(memory()); boolean seen = prefs().getBoolean("seen", false) || !talk.isEmpty(); String last = prefs().getString("last", ""), said = prefs().getString("said", "");
        int left = (on ? 0 : 1) + (allowed() ? 0 : 1) + (seen ? 0 : 1);
        add(text("Ask AI", 32, ink, true), 0); add(text(left == 0 ? "Ready. Open Ask AI on your band and ask." : left == 1 ? "One step left." : left + " steps left.", 16, soft, false), 4);

        if (!on) {
            c = card(20); title(c, "Connect a free AI", Connect.waiting ? "Finish signing in on the page that opened, then come back." : "Sign in to OpenRouter with your Google account and approve. Free, up to 50 questions a day.");
            button(c, Connect.waiting ? "Open the page again" : "Connect", true, v -> Connect.begin(this)); button(c, "Use a key instead", false, v -> paste());
        }
        if (!allowed()) { c = card(on ? 20 : 12); title(c, "Allow access to the band", "Nearby devices reaches it over Bluetooth. Notifications lets it send your questions."); button(c, "Allow", on, v -> ask()); }
        if (!seen) { c = card(12); title(c, "Let the band see this app", "In Galaxy Wearable, open the band's notification settings and turn on Ask AI. Then ask something on the band."); button(c, "Done", false, v -> { prefs().edit().putBoolean("seen", true).apply(); draw(); }); }
        boolean setting = (said + last).contains("needs one setting");
        if (setting) { c = card(12); title(c, "OpenRouter needs one setting", "Allow free models on its privacy page, then ask again."); button(c, "Open that page", false, v -> web("https://openrouter.ai/settings/privacy")); }
        else if (!said.isEmpty()) { c = card(12); c.addView(text(said, 15, ink, false)); button(c, "OK", false, v -> Link.say(this, "")); }

        if (on) {
            c = card(20); c.setPadding(dp(16), dp(4), dp(8), dp(4)); LinearLayout r = new LinearLayout(this); r.setGravity(Gravity.CENTER_VERTICAL); r.addView(box, new LinearLayout.LayoutParams(0, dp(48), 1));
            TextView go = text(trying ? "Asking\u2026" : "Ask", 15, trying ? soft : accent, true); go.setGravity(Gravity.CENTER); go.setPadding(dp(16), 0, dp(12), 0); go.setOnClickListener(v -> here()); r.addView(go, new LinearLayout.LayoutParams(-2, dp(48))); c.addView(r);
            if (here != null) {
                TextView q = text(asked, 15, ink, true), a = text(here.text, 15, ink, false), by = text(here.by == null ? "" : here.by, 13, soft, false); a.setTextIsSelectable(true);
                q.setPadding(0, dp(8), dp(8), 0); a.setPadding(0, dp(4), dp(8), 0); by.setPadding(0, dp(6), 0, dp(10)); c.addView(q); c.addView(a); c.addView(by);
            }
            if (typing) box.requestFocus();
        }

        head("From your band"); c = list();
        if (talk.isEmpty()) row(c, "No questions yet", last.isEmpty() ? "They appear here with their answers." : last, null);
        else {
            if (!last.isEmpty() && !last.endsWith("Answered.")) row(c, "Last time", last, null);
            for (int i = talk.size() - 1, n = 0; i >= 0 && n < 5; i--, n++) {
                Talk.Kept k = talk.get(i); boolean full = open == k.id; TextView t = row(c, k.q, full ? k.a + (k.by == null ? "" : "\n\n" + k.by) : k.a.replace('\n', ' '), v -> { open = full ? 0 : k.id; draw(); });
                if (!full) short2(t);
            }
            row(c, "Forget these", "Clears them on this phone, not on the band", v -> confirm("Forget the questions and answers on this phone? You can no longer follow up on them. Those on the band stay until you clear them there.", "Forget", () -> prefs().edit().remove("talk").remove("last").putBoolean("seen", true).apply()));
        }

        head("Settings"); c = list();
        if (ai.router != null) row(c, "Free AI model", ai.chosen == null ? "Automatic. Starts with " + ai.models.get(0).name + "." : Models.name(ai.models, ai.chosen) + ". Others step in when it is busy.", v -> choose());
        row(c, "AI accounts", ai.router != null && ai.gemini != null ? "OpenRouter, then Gemini" : ai.router != null ? "OpenRouter" : ai.gemini != null ? "Gemini" : "Not connected", v -> accounts());
        short2(row(c, "Ready questions", ready().replace("\n", ", "), v -> edit()));
        row(c, "Notification for the band", "Keep it: the band sends questions through it. Tap to show it again.", v -> {
            if (!allowed()) { ask(); return; }
            getSystemService(android.app.NotificationManager.class).cancel(Link.ID); Link.show(this); Toast.makeText(this, "Shown again", Toast.LENGTH_SHORT).show();
        });
        TextView note = text("Your questions go to the AI service you connected. Free services may keep them and learn from them, so leave out anything private.", 13, soft, false); note.setPadding(dp(4), 0, dp(4), 0); add(note, 16);
    }
    private Talk.Memory memory() { return new Talk.Memory() { @Override public String load(String n) { return prefs().getString(n, null); } @Override public void save(String n, String v) { } }; }
    private String ready() { return prefs().getString("ready", READY); }
    private void ask() { List<String> p = new ArrayList<>(); if (Build.VERSION.SDK_INT >= 31) p.add(Manifest.permission.BLUETOOTH_CONNECT); if (Build.VERSION.SDK_INT >= 33) p.add(Manifest.permission.POST_NOTIFICATIONS); if (!p.isEmpty()) requestPermissions(p.toArray(new String[0]), 1); }
    private void web(String url) { try { startActivity(new Intent(Intent.ACTION_VIEW, Uri.parse(url))); } catch (ActivityNotFoundException e) { Link.say(this, "This phone has no web browser."); } }
    private void confirm(String what, String yes, Runnable then) { new AlertDialog.Builder(this).setMessage(what).setPositiveButton(yes, (d, w) -> { then.run(); draw(); }).setNegativeButton("Cancel", null).show(); }

    /** a question typed on the phone: shown here only */
    private void here() {
        String q = box.getText().toString().trim(); if (trying || q.isEmpty()) return;
        trying = true; asked = q; here = null; prefs().edit().remove("said").apply(); box.setText(""); box.clearFocus(); getSystemService(InputMethodManager.class).hideSoftInputFromWindow(box.getWindowToken(), 0); draw(); final Ai.Access ai = Link.access(this);
        new Thread(() -> {
            Ai.Got g; try { g = Ai.answer(Ai.NET, ai, Link.now(), new ArrayList<>(), q); } catch (Ai.Trouble e) { g = new Ai.Got(e.getMessage(), null); if (e.getMessage().contains("needs one setting")) Link.say(getApplicationContext(), e.getMessage()); } catch (RuntimeException e) { g = new Ai.Got("Something went wrong. Try again.", null); }
            here = g; trying = false; Link.changed();
        }).start();
    }
    private void choose() {
        Ai.Access ai = Link.access(this); List<String> names = new ArrayList<>(); names.add("Automatic (recommended)"); int at = 0; for (Models.Model m : ai.models) { names.add(m.name); if (m.id.equals(ai.chosen)) at = names.size() - 1; }
        new AlertDialog.Builder(this).setTitle("Free AI model").setSingleChoiceItems(names.toArray(new String[0]), at, (d, w) -> { if (w == 0) prefs().edit().remove("model").apply(); else prefs().edit().putString("model", ai.models.get(w - 1).id).apply(); d.dismiss(); draw(); })
            .setNeutralButton("Update list", (d, w) -> new Thread(() -> { Link.refreshModels(getApplicationContext(), true); runOnUiThread(() -> { if (!isDestroyed() && !isFinishing()) choose(); }); }).start()).setNegativeButton("Close", null).show();
    }
    private void accounts() {
        Ai.Access ai = Link.access(this); List<String> l = new ArrayList<>(); List<Runnable> go = new ArrayList<>();
        if (ai.router == null) { l.add("Connect OpenRouter"); go.add(() -> Connect.begin(this)); }
        else { l.add("Disconnect OpenRouter"); go.add(() -> confirm("Remove OpenRouter from this phone? To end it there too, delete the key \u201cAsk AI for Fit3\u201d on its website.", "Disconnect", () -> prefs().edit().remove("key").remove("model").apply())); }
        if (ai.gemini == null) { l.add("Add a Gemini key as a spare"); go.add(this::paste); }
        else { l.add("Remove the Gemini key"); go.add(() -> confirm("Remove the Gemini key from this phone?", "Remove", () -> { SharedPreferences.Editor e = prefs().edit().remove("gemini"); if (Link.access(this).router == null) e.remove("key"); e.apply(); })); }
        new AlertDialog.Builder(this).setTitle("AI accounts").setItems(l.toArray(new String[0]), (d, w) -> go.get(w).run()).setNegativeButton("Close", null).show();
    }
    private void edit() {
        EditText t = field(ready(), InputType.TYPE_CLASS_TEXT | InputType.TYPE_TEXT_FLAG_MULTI_LINE | InputType.TYPE_TEXT_FLAG_CAP_SENTENCES);
        new AlertDialog.Builder(this).setTitle("Ready questions").setMessage("One tap on the band asks them. One on each line, up to 8.").setView(frame(t)).setNegativeButton("Cancel", null).setPositiveButton("Save", (d, w) -> {
            String r = Talk.ready(t.getText().toString()); prefs().edit().putString("ready", r.isEmpty() ? READY : r).apply(); if (allowed()) { Link.note(this, "Sending your ready questions to the band."); Link.signal(this, Talk.READY); }
            draw();
        }).show();
    }
    private void paste() {
        EditText t = field("", InputType.TYPE_CLASS_TEXT | InputType.TYPE_TEXT_VARIATION_PASSWORD | InputType.TYPE_TEXT_FLAG_NO_SUGGESTIONS); t.setHint("Paste the key");
        AlertDialog d = new AlertDialog.Builder(this).setTitle("Add a key").setMessage("A free Gemini key comes from Google: tap Get key, sign in, copy the key and paste it here. An OpenRouter key works too.").setView(frame(t)).setNegativeButton("Cancel", null).setNeutralButton("Get key", null).setPositiveButton("Save", null).show();
        d.getButton(AlertDialog.BUTTON_NEUTRAL).setOnClickListener(v -> web("https://aistudio.google.com/apikey"));
        d.getButton(AlertDialog.BUTTON_POSITIVE).setOnClickListener(v -> { String k = Ai.key(t.getText().toString()); if (k == null) { t.setError("This does not look like a Gemini or OpenRouter key."); return; } d.dismiss(); Link.connected(this, k); });
    }
    private EditText field(String s, int type) { EditText t = new EditText(this); t.setInputType(type); t.setText(s); t.setImportantForAutofill(View.IMPORTANT_FOR_AUTOFILL_NO); return t; }
    private View frame(View v) { FrameLayout f = new FrameLayout(this); f.setPadding(dp(20), 0, dp(20), 0); f.addView(v); return f; }

    // ---- pieces of the page ----
    private void head(String s) { TextView t = text(s, 14, accent, true); t.setPadding(dp(4), 0, 0, 0); t.setAccessibilityHeading(true); add(t, 28); }
    private LinearLayout card(int gap) { LinearLayout c = new LinearLayout(this); c.setOrientation(LinearLayout.VERTICAL); c.setPadding(dp(16), dp(16), dp(16), dp(12)); c.setBackground(round(card, 20)); c.setClipToOutline(true); add(c, gap); return c; }
    private LinearLayout list() { LinearLayout c = card(8); c.setPadding(0, dp(4), 0, dp(4)); return c; }
    private void title(LinearLayout c, String name, String what) { c.addView(text(name, 18, ink, true)); TextView w = text(what, 15, soft, false); w.setPadding(0, dp(4), 0, dp(4)); c.addView(w); }
    private static void short2(TextView t) { t.setMaxLines(2); t.setEllipsize(TextUtils.TruncateAt.END); }
    /** a line of a list; returns its second text */
    private TextView row(LinearLayout c, String name, String what, View.OnClickListener l) {
        LinearLayout r = new LinearLayout(this); r.setOrientation(LinearLayout.VERTICAL); r.setPadding(dp(16), dp(12), dp(16), dp(12)); TextView w = text(what, 14, soft, false); w.setPadding(0, dp(2), 0, 0); r.addView(text(name, 16, ink, false)); r.addView(w);
        if (l != null) { r.setOnClickListener(l); r.setFocusable(true); r.setBackground(new RippleDrawable(ColorStateList.valueOf(soft & 0xffffff | 0x33000000), null, new ColorDrawable(0xffffffff))); }
        c.addView(r); return w;
    }
    private void button(LinearLayout c, String go, boolean main, View.OnClickListener l) {
        int on = main ? onAccent : accent; TextView t = text(go, 15, on, true); t.setGravity(Gravity.CENTER); t.setBackground(new RippleDrawable(ColorStateList.valueOf(on & 0xffffff | 0x33000000), main ? round(accent, 24) : null, round(0xffffffff, 24))); t.setOnClickListener(l); t.setFocusable(true);
        LinearLayout.LayoutParams p = new LinearLayout.LayoutParams(-1, dp(48)); p.topMargin = dp(main ? 12 : 4); c.addView(t, p);
    }
    private GradientDrawable round(int colour, int r) { GradientDrawable g = new GradientDrawable(); g.setColor(colour); g.setCornerRadius(dp(r)); return g; }
    private void add(View v, int gap) { LinearLayout.LayoutParams p = new LinearLayout.LayoutParams(-1, -2); p.topMargin = dp(gap); page.addView(v, p); }
    private TextView text(String s, float size, int colour, boolean strong) { TextView t = new TextView(this); t.setText(s); t.setTextSize(size); t.setTextColor(colour); if (strong) t.setTypeface(android.graphics.Typeface.create("sans-serif-medium", 0)); return t; }
}
