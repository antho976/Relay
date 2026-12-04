package com.quietsoftware.avex.rs;

import android.app.Service;
import android.content.Intent;
import android.content.pm.ServiceInfo;
import android.os.Build;
import android.os.IBinder;

import androidx.core.app.ServiceCompat;

/**
 * Runs while a workout is open, so the process and its rest stay up with the phone locked
 * (Kotlin's WorkoutSessionService, "specialUse"). It only shows the notification it is started
 * with; AvexActivity starts it again with each new one and stops it when the workout ends.
 */
public class WorkoutService extends Service {
    static final String TITLE = "title";
    static final String TEXT = "text";
    static final String CHRONO = "chrono";
    static final String AT = "at";

    @Override
    public int onStartCommand(Intent intent, int flags, int startId) {
        if (intent == null) {
            stopSelf();
            return START_NOT_STICKY;
        }
        android.app.Notification n = Notices.ongoing(this, intent.getStringExtra(TITLE),
            intent.getStringExtra(TEXT), intent.getIntExtra(CHRONO, 0), intent.getLongExtra(AT, 0));
        int type = Build.VERSION.SDK_INT >= Build.VERSION_CODES.UPSIDE_DOWN_CAKE
            ? ServiceInfo.FOREGROUND_SERVICE_TYPE_SPECIAL_USE : 0;
        ServiceCompat.startForeground(this, Notices.ID_SESSION, n, type);
        // Killed with the app, it is not restarted: the next start of the app decides again.
        return START_NOT_STICKY;
    }

    @Override
    public IBinder onBind(Intent intent) {
        return null;
    }
}
