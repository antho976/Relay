package com.quietsoftware.leaf;

import android.app.job.JobInfo;
import android.app.job.JobParameters;
import android.app.job.JobScheduler;
import android.app.job.JobService;
import android.content.ComponentName;
import android.content.Context;
import android.net.ConnectivityManager;
import android.net.Network;
import android.net.NetworkCapabilities;
import android.util.Log;

import java.io.File;
import java.io.FileInputStream;
import java.nio.charset.StandardCharsets;

/**
 * Downloads you asked for keep saving while Leaf is closed (smart.rs, {@code line}): scheduled
 * when Leaf leaves the screen with chapters still in its line ({@code offline/queue.json}), it
 * runs the line for most of a job's ten minutes and asks to run again while chapters are left.
 * Everything it does is Rust's; while Leaf's process is alive the saver is the app's own.
 */
public class LeafLineJob extends JobService {
    private static final int JOB_ID = 0x4c4c;
    /** The same line, once the phone is on Wi-Fi: Auto downloads' chapters wait for it. */
    private static final int WIFI_JOB_ID = 0x4c57;

    private static final boolean NATIVE;

    static {
        boolean ok;
        try {
            System.loadLibrary("leaf");
            ok = true;
        } catch (Throwable e) {
            ok = false;
        }
        NATIVE = ok;
    }

    /** What it did, in words for the log ("line done", "still saving", "waiting for Wi-Fi"). */
    private static native String nativeLine(String filesDir, boolean unmetered);

    /** Chapters wait in the line: the file the saver keeps holds at least one. */
    static boolean waiting(Context c) {
        File f = new File(new File(c.getFilesDir(), "offline"), "queue.json");
        if (!f.isFile() || f.length() < 3) return false;
        try (FileInputStream in = new FileInputStream(f)) {
            byte[] b = new byte[(int) Math.min(f.length(), 1 << 20)];
            int n = in.read(b);
            return n > 0 && new org.json.JSONArray(new String(b, 0, n, StandardCharsets.UTF_8)).length() > 0;
        } catch (Exception e) {
            return false;
        }
    }

    /** Leaf left the screen: with chapters in the line, the job is asked for (once). */
    public static void scheduleIfWaiting(Context c) {
        if (!NATIVE || !waiting(c)) return;
        JobScheduler js = c.getSystemService(JobScheduler.class);
        if (js == null || js.getPendingJob(JOB_ID) != null) return;
        JobInfo job = new JobInfo.Builder(JOB_ID, new ComponentName(c, LeafLineJob.class))
                .setRequiredNetworkType(JobInfo.NETWORK_TYPE_ANY)
                .setBackoffCriteria(60_000, JobInfo.BACKOFF_POLICY_LINEAR)
                .build();
        try {
            js.schedule(job);
        } catch (RuntimeException ignored) {
            // Too many jobs: the line goes on when Leaf opens again.
        }
    }

    /** Only Auto downloads' chapters are left, and "Only on Wi-Fi" holds them: again on Wi-Fi. */
    static void scheduleOnWifi(Context c) {
        JobScheduler js = c.getSystemService(JobScheduler.class);
        if (js == null || js.getPendingJob(WIFI_JOB_ID) != null) return;
        JobInfo job = new JobInfo.Builder(WIFI_JOB_ID, new ComponentName(c, LeafLineJob.class))
                .setRequiredNetworkType(JobInfo.NETWORK_TYPE_UNMETERED)
                .build();
        try {
            js.schedule(job);
        } catch (RuntimeException ignored) {
            // Too many jobs: tonight's run or Leaf opening takes them up.
        }
    }

    private Thread worker;

    @Override
    public boolean onStartJob(final JobParameters params) {
        if (!NATIVE) return false;
        worker = new Thread(() -> {
            boolean again = false;
            try {
                String did = nativeLine(getFilesDir().getAbsolutePath(), unmetered());
                Log.i("leaf", "line: " + did);
                // Again only while chapters were still saving: one that didn't save waits for
                // Retry in the app, not for this job. Auto downloads' held off mobile data wait for
                // Wi-Fi.
                again = "still saving".equals(did);
                if ("waiting for Wi-Fi".equals(did)) scheduleOnWifi(this);
            } catch (Throwable e) {
                Log.w("leaf", "line: " + e);
            }
            jobFinished(params, again);
        }, "leaf-line");
        worker.start();
        return true;
    }

    @Override
    public boolean onStopJob(JobParameters params) {
        // Out of time: a half-saved chapter is taken up where it stopped next time.
        return true;
    }

    private boolean unmetered() {
        ConnectivityManager cm = (ConnectivityManager) getSystemService(CONNECTIVITY_SERVICE);
        if (cm == null) return false;
        Network n = cm.getActiveNetwork();
        if (n == null) return false;
        NetworkCapabilities c = cm.getNetworkCapabilities(n);
        return c != null && c.hasCapability(NetworkCapabilities.NET_CAPABILITY_NOT_METERED);
    }
}
