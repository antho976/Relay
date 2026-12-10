package com.quietsoftware.avex.rs;

import android.app.AlarmManager;
import android.app.Notification;
import android.app.NotificationChannel;
import android.app.NotificationManager;
import android.app.PendingIntent;
import android.content.BroadcastReceiver;
import android.content.Context;
import android.content.Intent;
import android.content.SharedPreferences;

import androidx.core.app.NotificationCompat;

/**
 * The training reminder's alarm and receiver. Rust decides (relay_gym::reminder::plan) and hands
 * over the next week's reminders, one a line ("atMs\ttitle\tbody"); this keeps that list, arms an
 * inexact alarm (RTC_WAKEUP, setAndAllowWhileIdle: a reminder a few minutes late is fine, and it
 * needs no exact-alarm permission) at the first one still to come, posts it when it fires, and
 * arms the next. After a reboot (BOOT_COMPLETED) or an update the kept list is armed again.
 * Nothing here decides whether a day gets a reminder or what it says.
 */
public class Reminders extends BroadcastReceiver {
    static final String CHANNEL = "avex_reminder";
    static final int ID = 3;
    private static final String FIRE = "com.quietsoftware.avex.rs.REMINDER";
    private static final String KEY = "list";
    /** A reminder that fires this late (the phone was off) is dropped, not posted. */
    private static final long LATE_MS = 2 * 60 * 60 * 1000L;

    private static SharedPreferences prefs(Context c) {
        return c.getSharedPreferences("reminders", Context.MODE_PRIVATE);
    }

    /** The new list from Rust: kept, and the alarm moved to its first entry (or cancelled). */
    static void set(Context c, String list) {
        prefs(c).edit().putString(KEY, list == null ? "" : list).apply();
        arm(c);
    }

    private static PendingIntent pending(Context c) {
        Intent i = new Intent(c, Reminders.class).setAction(FIRE);
        return PendingIntent.getBroadcast(c, 7, i, PendingIntent.FLAG_UPDATE_CURRENT | PendingIntent.FLAG_IMMUTABLE);
    }

    /** The first kept entry after `after`: {at, title, body}, or null. */
    private static String[] next(Context c, long after) {
        String[] best = null;
        for (String line : prefs(c).getString(KEY, "").split("\n")) {
            String[] f = line.split("\t", 3);
            if (f.length < 3) continue;
            try {
                long at = Long.parseLong(f[0]);
                if (at > after && (best == null || at < Long.parseLong(best[0]))) best = f;
            } catch (NumberFormatException ignored) {
                // A line that does not read is skipped.
            }
        }
        return best;
    }

    static void arm(Context c) {
        AlarmManager am = c.getSystemService(AlarmManager.class);
        String[] n = next(c, System.currentTimeMillis());
        if (n == null) {
            am.cancel(pending(c));
            return;
        }
        am.setAndAllowWhileIdle(AlarmManager.RTC_WAKEUP, Long.parseLong(n[0]), pending(c));
    }

    @Override
    public void onReceive(Context c, Intent i) {
        if (FIRE.equals(i.getAction())) {
            long now = System.currentTimeMillis();
            // The entry due now: the latest one at or before now, not too late.
            String[] due = null;
            for (String line : prefs(c).getString(KEY, "").split("\n")) {
                String[] f = line.split("\t", 3);
                if (f.length < 3) continue;
                try {
                    long at = Long.parseLong(f[0]);
                    if (at <= now + 60_000 && now - at < LATE_MS && (due == null || at > Long.parseLong(due[0]))) due = f;
                } catch (NumberFormatException ignored) {
                    // Skipped.
                }
            }
            if (due != null) post(c, due[1], due[2]);
            arm(c);
            return;
        }
        // BOOT_COMPLETED, MY_PACKAGE_REPLACED: the kept list armed again, and the launcher entry
        // enabled if an older build's icon picker had disabled it.
        LauncherIcons.restore(c);
        arm(c);
    }

    private static void post(Context c, String title, String body) {
        NotificationManager nm = c.getSystemService(NotificationManager.class);
        NotificationChannel ch = new NotificationChannel(CHANNEL, c.getString(R.string.channel_reminder), NotificationManager.IMPORTANCE_DEFAULT);
        ch.setDescription(c.getString(R.string.channel_reminder_about));
        nm.createNotificationChannel(ch);
        if (!nm.areNotificationsEnabled()) return;
        Notification n = new NotificationCompat.Builder(c, CHANNEL)
            .setSmallIcon(R.drawable.ic_stat_avex)
            .setContentTitle(title)
            .setContentText(body)
            .setContentIntent(Notices.open(c, 3))
            .setAutoCancel(true)
            .setCategory(NotificationCompat.CATEGORY_REMINDER)
            .build();
        nm.notify(ID, n);
    }
}
