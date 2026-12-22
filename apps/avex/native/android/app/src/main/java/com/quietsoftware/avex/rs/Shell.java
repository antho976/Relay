package com.quietsoftware.avex.rs;

import android.content.Context;
import android.content.Intent;

import androidx.core.content.ContextCompat;

/**
 * Carries out what shell.rs decided: starts or stops WorkoutService with its notification, arms or
 * cancels RestAlarm. Called by AvexActivity with the screen open, and by WatchLink when the watch
 * changed a workout with no screen (the app closed). Nothing here decides anything.
 */
final class Shell {
    static final int UNCHANGED = -1;
    static final int INEXACT = 0;
    static final int DONE = 1;

    /** The last call's values, for the whole process: the same call again changes nothing. */
    private static String applied = "";

    private Shell() {}

    /** `alarm` 0 cancels, 1 leaves it, 2 arms it at `alarmAt` on the boot clock. */
    static synchronized int apply(Context c, boolean ongoing, String title, String text, int chrono, long chronoAt,
                                  int alarm, long alarmAt, String doneTitle, String doneText,
                                  String thenTitle, String thenText, int thenChrono, long thenAt) {
        String key = ongoing + "|" + title + "|" + text + "|" + chrono + "|" + chronoAt + "|" + alarm + "|"
            + alarmAt + "|" + doneTitle + "|" + doneText + "|" + thenTitle + "|" + thenText + "|" + thenChrono + "|" + thenAt;
        if (key.equals(applied)) return UNCHANGED;
        applied = key;
        Notices.channels(c);
        Intent service = new Intent(c, WorkoutService.class);
        if (ongoing) {
            service.putExtra(WorkoutService.TITLE, title).putExtra(WorkoutService.TEXT, text)
                .putExtra(WorkoutService.CHRONO, chrono).putExtra(WorkoutService.AT, chronoAt);
            try {
                ContextCompat.startForegroundService(c, service);
            } catch (IllegalStateException e) {
                // In the background Android may refuse a start (12 and later): the running
                // service's notification is updated in place instead.
                Notices.updateOngoing(c, title, text, chrono, chronoAt);
            }
        } else {
            c.stopService(service);
        }
        if (alarm == 0) {
            RestAlarm.cancel(c);
        } else if (alarm == 2) {
            return RestAlarm.arm(c, alarmAt, doneTitle, doneText, thenTitle, thenText, thenChrono, thenAt) ? DONE : INEXACT;
        }
        return DONE;
    }
}
