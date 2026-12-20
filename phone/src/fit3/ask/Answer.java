// SPDX-License-Identifier: Apache-2.0
package fit3.ask;

import android.app.Notification;
import android.app.NotificationChannel;
import android.app.NotificationManager;
import android.app.Service;
import android.content.Context;
import android.content.Intent;
import android.content.pm.ServiceInfo;
import android.os.Build;
import android.os.IBinder;

/** Keeps the app alive while it answers the band. A foreground service: a job was stopped in the middle when the band was slow. Usually over before Android shows its notification. */
public final class Answer extends Service {
    static boolean start(Context c) {
        if (Build.VERSION.SDK_INT >= 31 && c.checkSelfPermission(android.Manifest.permission.BLUETOOTH_CONNECT) != android.content.pm.PackageManager.PERMISSION_GRANTED) return false;
        try { return c.startForegroundService(new Intent(c, Answer.class)) != null; } catch (RuntimeException e) { return false; }      // not allowed from here
    }
    @Override public IBinder onBind(Intent i) { return null; }
    @Override public int onStartCommand(Intent i, int flags, int id) {
        NotificationManager m = getSystemService(NotificationManager.class); m.createNotificationChannel(new NotificationChannel("work", "Answering the band", NotificationManager.IMPORTANCE_LOW));
        Notification n = new Notification.Builder(this, "work").setSmallIcon(R.drawable.ic_stat).setContentTitle("Answering your band").setLocalOnly(true).build();
        try { if (Build.VERSION.SDK_INT >= 29) startForeground(3, n, ServiceInfo.FOREGROUND_SERVICE_TYPE_CONNECTED_DEVICE); else startForeground(3, n); } catch (RuntimeException e) { AnswerJob.schedule(this); stopSelf(); return START_NOT_STICKY; }
        if (Visit.start(this, () -> { Link.refreshModels(getApplicationContext(), false); last(id); }) == null) { mine = id; if (!Visit.WORK.working()) stopSelf(id); }
        else mine = id;
        return START_NOT_STICKY;
    }
    private volatile int mine;
    /** stops, unless a newer visit has begun */
    private void last(int id) { if (!Visit.WORK.working()) stopSelf(mine); }
}
