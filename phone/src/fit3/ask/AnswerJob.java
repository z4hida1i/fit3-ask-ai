// SPDX-License-Identifier: Apache-2.0
package fit3.ask;

import android.app.job.JobInfo;
import android.app.job.JobParameters;
import android.app.job.JobScheduler;
import android.app.job.JobService;
import android.content.ComponentName;
import android.content.Context;
import android.os.Build;

/** The second way to keep the app alive, for when Android does not allow the first (Answer). */
public final class AnswerJob extends JobService {
    private Visit now;
    static boolean schedule(Context c) {
        JobScheduler s = c.getSystemService(JobScheduler.class); int ok = JobScheduler.RESULT_FAILURE;
        for (int fast = Build.VERSION.SDK_INT >= 31 ? 1 : 0; fast >= 0 && ok != JobScheduler.RESULT_SUCCESS; fast--) {
            JobInfo.Builder b = new JobInfo.Builder(1, new ComponentName(c, AnswerJob.class)); if (fast == 1) b.setExpedited(true); else b.setOverrideDeadline(0);
            try { ok = s.schedule(b.build()); } catch (RuntimeException e) { /* no quota left for a fast one */ }
        }
        return ok == JobScheduler.RESULT_SUCCESS;
    }
    @Override public boolean onStartJob(JobParameters p) { now = Visit.start(this, () -> jobFinished(p, false)); return now != null; }
    @Override public boolean onStopJob(JobParameters p) { if (now != null) now.stop(); now = null; return false; }
}
