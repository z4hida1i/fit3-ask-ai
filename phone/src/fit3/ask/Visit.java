// SPDX-License-Identifier: Apache-2.0
package fit3.ask;

import android.annotation.SuppressLint;
import android.bluetooth.BluetoothAdapter;
import android.bluetooth.BluetoothDevice;
import android.bluetooth.BluetoothManager;
import android.bluetooth.BluetoothSocket;
import android.content.Context;
import android.os.PowerManager;
import java.io.IOException;
import java.util.UUID;

/** Connects to the band and answers, on a thread of its own, until nothing is left to do. Answer (or AnswerJob) keeps the app alive meanwhile. */
final class Visit {
    private static final UUID FILES = UUID.fromString("db764ac8-4b08-7f25-aafe-59d03c27bae3");
    static final Work WORK = new Work();
    private static final long CONNECT = 12_000, SILENCE = 30_000;       // Bluetooth sockets have no time limits of their own: connecting to a busy band once hung until Android stopped the app
    private final Context c; private volatile BluetoothSocket open; private volatile long deadline; private volatile boolean stop;
    private Visit(Context c) { this.c = c.getApplicationContext(); }

    /** `over` is called once, on any thread, when there is nothing left to do. null: somebody else is working. */
    static Visit start(Context c, Runnable over) {
        if (!WORK.begin()) return null; Visit v = new Visit(c);
        new Thread(() -> { PowerManager.WakeLock w = v.c.getSystemService(PowerManager.class).newWakeLock(PowerManager.PARTIAL_WAKE_LOCK, "Fit3Ask:visit"); w.acquire(6 * 60_000L); try { v.all(); } finally { if (w.isHeld()) w.release(); over.run(); } }, "visit").start(); return v;
    }
    /** Android wants the time back: the present connection ends. */
    void stop() { stop = true; shut(open); }

    private void all() {
        String s; while ((s = WORK.take()) != null) {
            for (int tries = 1; ; tries++) {
                try { String done = visit(s); if (Talk.isSignal(s)) WORK.answered(); Link.note(c, done); break; }      // safe to repeat: the answer is kept, so the AI is not asked twice
                catch (Lost e) { if (!stop && WORK.again(s, System.currentTimeMillis(), tries)) { nap(tries < 3 ? 1500 : 4000); continue; } if (!WORK.question()) Link.note(c, stop ? "Android stopped the app before it reached the band. Ask again." : e.getMessage()); break; }
                catch (IOException e) { Link.note(c, e.getMessage()); break; }
                catch (RuntimeException e) { android.util.Log.e("Fit3Ask", "visit", e); Link.note(c, "Something went wrong."); break; }
            }
        }
    }
    private static void nap(long ms) { try { Thread.sleep(ms); } catch (InterruptedException e) { /* on */ } }
    private static void shut(BluetoothSocket s) { if (s != null) try { s.close(); } catch (IOException e) { /* closing */ } }

    /** The band was not reached, or the connection broke. */
    private static final class Lost extends IOException { Lost(String s) { super(s); } }
    private String visit(String signal) throws IOException {
        Talk.Memory m = new Talk.Memory() {
            @Override public String load(String n) { return Link.prefs(c).getString(n, null); }
            @Override public void save(String n, String v) { Link.prefs(c).edit().putString(n, v).apply(); }
        };
        BluetoothSocket s = connect(); Thread guard = new Thread(() -> { try { while (System.currentTimeMillis() < deadline) Thread.sleep(500); shut(s); } catch (InterruptedException e) { /* done */ } }); deadline = System.currentTimeMillis() + SILENCE; guard.start();
        try {
            return Talk.visit(new BandFiles(s.getInputStream(), s.getOutputStream()), signal, m, (before, q) -> { deadline = Long.MAX_VALUE; try { return Ai.answer(Ai.NET, Link.access(c), Link.now(), before, q); } finally { deadline = System.currentTimeMillis() + SILENCE; } }, new Talk.Words() {
                @Override public byte[] load() throws IOException { java.io.ByteArrayOutputStream o = new java.io.ByteArrayOutputStream(1 << 20); byte[] b = new byte[16384]; try (java.io.InputStream i = c.getAssets().open("d.bin")) { for (int n; (n = i.read(b)) > 0; ) o.write(b, 0, n); } alive(); return o.toByteArray(); }
                @Override public void alive() throws IOException { deadline = System.currentTimeMillis() + SILENCE; if (WORK.question()) throw new IOException("A question goes first."); }
            });
        } catch (BandFiles.Final e) { throw e; }
        catch (IOException e) { String w = e.getMessage(); throw new Lost(w == null || !w.contains("band") || w.contains("closed the connection") ? "The connection to the band was lost. Keep the band near the phone and ask again." : w); }
        finally { guard.interrupt(); open = null; shut(s); }
    }
    @SuppressLint("MissingPermission")
    private BluetoothSocket connect() throws IOException {
        BluetoothAdapter a = c.getSystemService(BluetoothManager.class).getAdapter(); BluetoothDevice band = null; if (a == null || !a.isEnabled()) throw new IOException("Bluetooth is off.");
        try { for (BluetoothDevice d : a.getBondedDevices()) { String n = d.getName(); if (n != null && n.startsWith("Galaxy Fit3")) band = d; } } catch (SecurityException e) { throw new IOException("Allow Nearby devices for Ask AI."); }
        if (band == null) throw new IOException("No Galaxy Fit3 is paired with this phone.");
        if (stop) throw new Lost("");
        BluetoothSocket s; try { s = band.createRfcommSocketToServiceRecord(FILES); } catch (SecurityException e) { throw new IOException("Allow Nearby devices for Ask AI."); } open = s;
        Thread guard = new Thread(() -> { try { Thread.sleep(CONNECT); shut(s); } catch (InterruptedException e) { /* connected */ } }); guard.start();
        try { s.connect(); return s; } catch (SecurityException e) { shut(s); throw new IOException("Allow Nearby devices for Ask AI."); }
        catch (IOException e) { open = null; shut(s); throw new Lost("The question arrived, but the phone could not reach the band's files. Close Fit 3 Companion and Fit3 Reader on the phone, then ask again. If it stays like this, turn Bluetooth off and on."); }
        finally { guard.interrupt(); }
    }
}
