// SPDX-License-Identifier: Apache-2.0
package fit3.ask;

import android.app.Notification;
import android.app.NotificationChannel;
import android.app.NotificationManager;
import android.app.PendingIntent;
import android.app.Person;
import android.app.RemoteInput;
import android.content.BroadcastReceiver;
import android.content.Context;
import android.content.Intent;
import android.content.SharedPreferences;
import android.graphics.drawable.Icon;
import android.os.Build;
import java.text.DateFormat;
import java.util.Date;

/** The notification the band replies to. Its form (a message with one reply field) is the one Fit3-Workbench found the band accepts. */
final class Link {
    static final String CHANNEL = "link", KEY = "ask", TITLE = "Ask AI"; static final int ID = 1;
    static volatile Runnable onChange;

    static SharedPreferences prefs(Context c) { return c.getSharedPreferences("ask", Context.MODE_PRIVATE); }
    static void note(Context c, String s) { prefs(c).edit().putString("last", DateFormat.getTimeInstance().format(new Date()) + "  " + s).apply(); changed(); }
    static void changed() { Runnable r = onChange; if (r != null) r.run(); }
    /** shown next to the AI connection */
    static void say(Context c, String s) { prefs(c).edit().putString("said", s).apply(); changed(); }
    static Ai.Access access(Context c) {
        SharedPreferences p = prefs(c); String k = p.getString("key", null), g = p.getString("gemini", null); boolean r = k != null && Ai.isRouter(k);      // 1.0 kept either kind in "key"
        return new Ai.Access(r ? k : null, g != null ? g : r ? null : k, p.getString("model", null), Models.load(p.getString("models", null)));
    }
    static void connected(Context c, String key) {
        Ai.Access had = access(c); SharedPreferences.Editor e = prefs(c).edit().remove("said"); if (Ai.isRouter(key)) { e.putString("key", key); if (had.gemini != null) e.putString("gemini", had.gemini); } else e.putString("gemini", key); e.apply(); changed(); refreshLater(c);
    }
    static void refreshLater(Context c) { final Context a = c.getApplicationContext(); new Thread(() -> refreshModels(a, false)).start(); }
    /** Fetches the list of free models: at most twice a day unless `now`. Not on the main thread. */
    static void refreshModels(Context c, boolean now) {
        SharedPreferences p = prefs(c); Ai.Access had = access(c); if (had.router == null || (!now && Math.abs(System.currentTimeMillis() - p.getLong("models_at", 0)) < 12 * 3600_000L)) return;
        java.util.List<Models.Model> l = Ai.models(Ai.NET); if (l == null) return; boolean there = had.chosen == null; for (Models.Model m : l) if (m.id.equals(had.chosen)) there = true;
        SharedPreferences.Editor e = p.edit().putString("models", Models.save(l)).putLong("models_at", System.currentTimeMillis());
        if (!there) e.remove("model").putString("said", Models.name(had.models, had.chosen) + " is no longer free. The app now picks the model by itself."); e.apply(); changed();
    }
    static String now() { return new java.text.SimpleDateFormat("EEEE d MMMM yyyy, HH:mm", java.util.Locale.ENGLISH).format(new Date()); }
    private static PendingIntent to(Context c, Class<?> k, int code, int flag) { return PendingIntent.getBroadcast(c, code, new Intent(c, k), PendingIntent.FLAG_UPDATE_CURRENT | flag); }

    static void show(Context c) {
        NotificationManager m = c.getSystemService(NotificationManager.class); m.createNotificationChannel(new NotificationChannel(CHANNEL, "Link to the band", NotificationManager.IMPORTANCE_DEFAULT));
        prefs(c).edit().putBoolean("on", true).apply(); Icon icon = Icon.createWithResource(c, R.mipmap.ic_launcher);
        RemoteInput in = new RemoteInput.Builder(KEY).setLabel("Question").setAllowFreeFormInput(false).build();
        Notification.Action reply = new Notification.Action.Builder(Icon.createWithResource(c, R.drawable.ic_stat), "Reply", to(c, Reply.class, 1, Build.VERSION.SDK_INT >= 31 ? PendingIntent.FLAG_MUTABLE : 0)).addRemoteInput(in).setSemanticAction(Notification.Action.SEMANTIC_ACTION_REPLY).build();
        m.notify(ID, new Notification.Builder(c, CHANNEL).setSmallIcon(R.drawable.ic_stat).setContentTitle(TITLE).setStyle(new Notification.MessagingStyle(new Person.Builder().setName(TITLE).build()).addMessage("Ready", System.currentTimeMillis(), new Person.Builder().setName(TITLE).setIcon(icon).build()))
            .addAction(reply).setOnlyAlertOnce(true).setContentIntent(PendingIntent.getActivity(c, 3, new Intent(c, MainActivity.class), PendingIntent.FLAG_IMMUTABLE)).setDeleteIntent(to(c, Again.class, 2, PendingIntent.FLAG_IMMUTABLE)).build());
    }
    static void signal(Context c, String text) {
        if (!Visit.WORK.add(text, System.currentTimeMillis())) return;      // whoever works now sees it
        if (!Answer.start(c) && !AnswerJob.schedule(c)) note(c, "The signal arrived, but Android did not let the app work. Open Ask AI on the phone and ask again.");
    }

    /** The band's reply, handed over by Galaxy Wearable. */
    public static final class Reply extends BroadcastReceiver {
        @Override public void onReceive(Context c, Intent i) {
            android.os.Bundle b = RemoteInput.getResultsFromIntent(i); CharSequence t = b == null ? null : b.getCharSequence(KEY); if (t == null) return;
            String s = t.length() > 200 ? t.subSequence(0, 200).toString() : t.toString(); if (!Talk.isSignal(s)) { note(c, "Another reply arrived: \u201c" + s + "\u201d."); return; }
            note(c, s.equals(Talk.DICT) ? "Sending the dictionary to the band." : "A question arrived. Working on it."); signal(c, s);
        }
    }
    /** Shows the notification again after it was swiped away (the band can do that too), a restart or an update. */
    public static final class Again extends BroadcastReceiver {
        @Override public void onReceive(Context c, Intent i) {
            SharedPreferences p = prefs(c); if (!p.getBoolean("on", false)) return; long now = System.currentTimeMillis(), first = p.getLong("again", 0); int n = p.getInt("agains", 0);
            if (now < first || now - first > 60_000) { first = now; n = 0; } if (++n > 5) return;                          // never a loop of dismissing and showing
            p.edit().putLong("again", first).putInt("agains", n).apply(); show(c);
        }
    }
}
