// SPDX-License-Identifier: Apache-2.0
package fit3.ask;

import android.app.Activity;
import android.app.Notification;
import android.app.NotificationChannel;
import android.app.NotificationManager;
import android.app.Service;
import android.content.ActivityNotFoundException;
import android.content.Intent;
import android.net.Uri;
import android.os.IBinder;
import java.io.BufferedReader;
import java.io.IOException;
import java.io.InputStreamReader;
import java.net.InetAddress;
import java.net.ServerSocket;
import java.net.Socket;
import java.net.SocketTimeoutException;
import java.nio.charset.StandardCharsets;

/** Waits, only on this phone's own address and only during a sign-in, for the browser to come back with the code. A foreground service: Android would otherwise freeze the app behind the browser. */
public final class Connect extends Service {
    private static ServerSocket door; private static String verifier, state; static volatile boolean waiting; private static final long LIMIT = 10 * 60_000;

    static void begin(Activity a) {
        new Thread(() -> {
            try {
                final String url; synchronized (Connect.class) { close(); door = new ServerSocket(0, 4, InetAddress.getByName("127.0.0.1")); door.setSoTimeout(1000); verifier = Ai.secret(); state = Ai.secret(); url = Ai.signIn(door.getLocalPort(), verifier, state); }
                a.runOnUiThread(() -> { try { a.startForegroundService(new Intent(a, Connect.class)); a.startActivity(new Intent(Intent.ACTION_VIEW, Uri.parse(url))); } catch (ActivityNotFoundException e) { a.stopService(new Intent(a, Connect.class)); Link.say(a, "This phone has no web browser to sign in with."); } });
            } catch (IOException e) { Link.say(a, "The sign-in could not start. Try again."); }
        }).start();
    }
    private static synchronized void close() { if (door != null) try { door.close(); } catch (IOException e) { /* closing */ } door = null; }

    @Override public IBinder onBind(Intent i) { return null; }
    @Override public int onStartCommand(Intent i, int flags, int id) {
        NotificationManager m = getSystemService(NotificationManager.class); m.createNotificationChannel(new NotificationChannel("connect", "Signing in", NotificationManager.IMPORTANCE_LOW));
        startForeground(2, new Notification.Builder(this, "connect").setSmallIcon(R.drawable.ic_stat).setContentTitle("Waiting for you to sign in").setLocalOnly(true).build());
        final ServerSocket s; final String v, st; synchronized (Connect.class) { s = door; v = verifier; st = state; }
        if (s == null) { stopSelf(id); return START_NOT_STICKY; }
        waiting = true; new Thread(() -> { try { serve(s, v, st); } finally { synchronized (Connect.class) { if (door == s) { close(); waiting = false; } } stopSelf(id); Link.changed(); } }).start(); return START_NOT_STICKY;
    }
    @Override public void onDestroy() { close(); waiting = false; }

    private void serve(ServerSocket s, String verifier, String state) {
        long end = System.currentTimeMillis() + LIMIT;
        while (System.currentTimeMillis() < end) {
            try (Socket c = s.accept()) {
                c.setSoTimeout(5000); String line = new BufferedReader(new InputStreamReader(c.getInputStream(), StandardCharsets.ISO_8859_1), 4096).readLine(), code = Ai.code(line, state);
                if (line == null || !line.startsWith("GET /connected")) { reply(c, "404 Not Found", "Nothing here."); continue; }
                if (code == null) { reply(c, "200 OK", "Not connected. Go back to Ask AI and tap Connect again."); continue; }
                try { Link.connected(this, Ai.exchange(Ai.NET, code, verifier)); reply(c, "200 OK", "Connected. You can go back to Ask AI."); }
                catch (IOException e) { String w = e.getMessage() != null && e.getMessage().startsWith("OpenRouter") ? e.getMessage() : "The phone could not finish the sign-in. Try again."; Link.say(this, w); reply(c, "200 OK", w); }
                return;
            } catch (SocketTimeoutException e) { /* still waiting */ } catch (IOException e) { if (s.isClosed()) return; }
        }
        Link.say(this, "The sign-in took too long. Tap Connect to try again.");
    }
    private static void reply(Socket c, String status, String text) throws IOException {
        byte[] b = ("<!doctype html><meta name=viewport content='width=device-width'><title>Ask AI</title><body style='font:20px sans-serif;margin:15vh 24px;max-width:30em'><p>" + text + "</p><p><a href='fit3ask://open'>Open Ask AI</a></p>").getBytes(StandardCharsets.UTF_8);
        c.getOutputStream().write(("HTTP/1.1 " + status + "\r\nContent-Type: text/html; charset=utf-8\r\nCache-Control: no-store\r\nReferrer-Policy: no-referrer\r\nConnection: close\r\nContent-Length: " + b.length + "\r\n\r\n").getBytes(StandardCharsets.US_ASCII)); c.getOutputStream().write(b); c.getOutputStream().flush();
    }
}
