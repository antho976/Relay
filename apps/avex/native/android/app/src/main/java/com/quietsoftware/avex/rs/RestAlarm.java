package com.quietsoftware.avex.rs;

import android.app.AlarmManager;
import android.app.PendingIntent;
import android.content.BroadcastReceiver;
import android.content.Context;
import android.content.Intent;
import android.os.Build;

/**
 * The alarm at the rest's end (ELAPSED_REALTIME_WAKEUP, on the boot clock Rust times the rest by)
 * and its receiver. Everything the receiver shows comes in the alarm's intent, decided by Rust
 * (shell.rs `AtZero`), so it works with the app killed: no native code runs here.
 */
public class RestAlarm extends BroadcastReceiver {
    private static final String DONE_TITLE = "done_title";
    private static final String DONE_TEXT = "done_text";
    private static final String THEN_TITLE = "then_title";
    private static final String THEN_TEXT = "then_text";
    private static final String THEN_CHRONO = "then_chrono";
    private static final String THEN_AT = "then_at";

    private static PendingIntent pending(Context c, Intent i) {
        return PendingIntent.getBroadcast(c, 0, i, PendingIntent.FLAG_UPDATE_CURRENT | PendingIntent.FLAG_IMMUTABLE);
    }

    /** Whether exact alarms may be set (Android 12 on asks the person; earlier always). */
    static boolean exactAllowed(Context c) {
        return Build.VERSION.SDK_INT < Build.VERSION_CODES.S
            || c.getSystemService(AlarmManager.class).canScheduleExactAlarms();
    }

    /** Arms (or moves) the one alarm. Returns false when it had to be inexact. */
    static boolean arm(Context c, long atBoot, String doneTitle, String doneText,
                       String thenTitle, String thenText, int thenChrono, long thenAt) {
        Intent i = new Intent(c, RestAlarm.class)
            .putExtra(DONE_TITLE, doneTitle).putExtra(DONE_TEXT, doneText)
            .putExtra(THEN_TITLE, thenTitle).putExtra(THEN_TEXT, thenText)
            .putExtra(THEN_CHRONO, thenChrono).putExtra(THEN_AT, thenAt);
        AlarmManager am = c.getSystemService(AlarmManager.class);
        PendingIntent p = pending(c, i);
        if (exactAllowed(c)) {
            try {
                am.setExactAndAllowWhileIdle(AlarmManager.ELAPSED_REALTIME_WAKEUP, atBoot, p);
                return true;
            } catch (SecurityException e) {
                // Taken away between the check and the call: inexact below.
            }
        }
        am.setAndAllowWhileIdle(AlarmManager.ELAPSED_REALTIME_WAKEUP, atBoot, p);
        return false;
    }

    static void cancel(Context c) {
        c.getSystemService(AlarmManager.class).cancel(pending(c, new Intent(c, RestAlarm.class)));
    }

    @Override
    public void onReceive(Context c, Intent i) {
        String title = i.getStringExtra(DONE_TITLE);
        if (title != null && !title.isEmpty()) {
            Notices.channels(c);
            Notices.restDone(c, title, i.getStringExtra(DONE_TEXT));
        }
        Notices.updateOngoing(c, i.getStringExtra(THEN_TITLE), i.getStringExtra(THEN_TEXT),
            i.getIntExtra(THEN_CHRONO, 0), i.getLongExtra(THEN_AT, 0));
    }
}
