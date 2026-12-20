package fit3.ask;
/** Test build only: replies to the app's own notification the way Galaxy Wearable does. */
public class TestActivity extends android.app.Activity {
    @Override protected void onCreate(android.os.Bundle b) {
        super.onCreate(b); String t = getIntent().getStringExtra("t");
        for (android.service.notification.StatusBarNotification n : getSystemService(android.app.NotificationManager.class).getActiveNotifications()) if (n.getNotification().actions != null) for (android.app.Notification.Action a : n.getNotification().actions) {
            android.os.Bundle r = new android.os.Bundle(); r.putCharSequence(a.getRemoteInputs()[0].getResultKey(), t); android.content.Intent i = new android.content.Intent(); android.app.RemoteInput.addResultsToIntent(a.getRemoteInputs(), i, r);
            try { a.actionIntent.send(this, 0, i); android.util.Log.i("AskTest", "sent " + t); } catch (Exception e) { android.util.Log.i("AskTest", "failed " + e); }
        }
        finish();
    }
}
