package com.quietsoftware.avex.rs;

import android.app.Notification;
import android.app.NotificationChannel;
import android.app.NotificationManager;
import android.app.PendingIntent;
import android.content.Context;
import android.content.Intent;
import android.os.Build;
import android.os.SystemClock;
import android.os.VibrationEffect;
import android.os.Vibrator;
import android.os.VibratorManager;
import android.service.notification.StatusBarNotification;

import androidx.core.app.NotificationCompat;

/**
 * The two notifications, built from what Rust decided (shell.rs); nothing here decides what they
 * say or when. Kotlin's channels and look (WorkoutSessionService): a quiet ongoing one while a
 * workout is open, and a high-importance "Rest done" with the 0-300-100-300 buzz.
 */
final class Notices {
    static final String CHANNEL_SESSION = "avex_session";
    static final String CHANNEL_TIMER = "avex_timer";
    static final int ID_SESSION = 1;
    static final int ID_TIMER = 2;

    /** How the ongoing notification's clock runs: shell.rs `Chrono`. */
    static final int CHRONO_NONE = 0;
    static final int CHRONO_DOWN_TO_BOOT = 1;
    static final int CHRONO_UP_FROM_WALL = 2;

    private Notices() {}

    static void channels(Context c) {
        NotificationManager nm = c.getSystemService(NotificationManager.class);
        NotificationChannel session = new NotificationChannel(CHANNEL_SESSION,
            c.getString(R.string.channel_session), NotificationManager.IMPORTANCE_LOW);
        session.setDescription(c.getString(R.string.channel_session_about));
        session.setShowBadge(false);
        NotificationChannel timer = new NotificationChannel(CHANNEL_TIMER,
            c.getString(R.string.channel_timer), NotificationManager.IMPORTANCE_HIGH);
        timer.setDescription(c.getString(R.string.channel_timer_about));
        nm.createNotificationChannel(session);
        nm.createNotificationChannel(timer);
    }

    /** A tap opens the app where it was (singleTask). */
    static PendingIntent open(Context c, int code) {
        Intent i = new Intent(c, AvexActivity.class).addFlags(Intent.FLAG_ACTIVITY_SINGLE_TOP);
        return PendingIntent.getActivity(c, code, i, PendingIntent.FLAG_UPDATE_CURRENT | PendingIntent.FLAG_IMMUTABLE);
    }

    /** The workout's ongoing notification. A countdown's end is on the boot clock; the chronometer
     *  wants the wall clock, so it is moved across once, here. */
    static Notification ongoing(Context c, String title, String text, int chrono, long at) {
        NotificationCompat.Builder b = new NotificationCompat.Builder(c, CHANNEL_SESSION)
            .setSmallIcon(R.drawable.ic_stat_avex)
            .setContentTitle(title)
            .setContentText(text)
            .setContentIntent(open(c, 0))
            .setOngoing(true)
            .setSilent(true)
            .setOnlyAlertOnce(true)
            .setCategory(NotificationCompat.CATEGORY_STATUS);
        if (chrono == CHRONO_DOWN_TO_BOOT) {
            b.setWhen(System.currentTimeMillis() + (at - SystemClock.elapsedRealtime()))
                .setShowWhen(true).setUsesChronometer(true).setChronometerCountDown(true);
        } else if (chrono == CHRONO_UP_FROM_WALL) {
            b.setWhen(at).setShowWhen(true).setUsesChronometer(true);
        } else {
            b.setShowWhen(false);
        }
        return b.build();
    }

    /** The ongoing notification is showing (the service is up). */
    static boolean ongoingShown(Context c) {
        for (StatusBarNotification n : c.getSystemService(NotificationManager.class).getActiveNotifications()) {
            if (n.getId() == ID_SESSION) return true;
        }
        return false;
    }

    /** Replaces the ongoing notification in place, when it is showing. */
    static void updateOngoing(Context c, String title, String text, int chrono, long at) {
        if (!ongoingShown(c)) return;
        c.getSystemService(NotificationManager.class).notify(ID_SESSION, ongoing(c, title, text, chrono, at));
    }

    /** "Rest done", and the buzz. */
    static void restDone(Context c, String title, String text) {
        buzz(c);
        Notification n = new NotificationCompat.Builder(c, CHANNEL_TIMER)
            .setSmallIcon(R.drawable.ic_stat_avex)
            .setContentTitle(title)
            .setContentText(text)
            .setContentIntent(open(c, 1))
            .setAutoCancel(true)
            .setPriority(NotificationCompat.PRIORITY_HIGH)
            .setCategory(NotificationCompat.CATEGORY_ALARM)
            .build();
        c.getSystemService(NotificationManager.class).notify(ID_TIMER, n);
    }

    private static void buzz(Context c) {
        VibrationEffect e = VibrationEffect.createWaveform(new long[] {0, 300, 100, 300}, -1);
        Vibrator v;
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.S) {
            v = c.getSystemService(VibratorManager.class).getDefaultVibrator();
        } else {
            v = c.getSystemService(Vibrator.class);
        }
        if (v != null) v.vibrate(e);
    }
}
