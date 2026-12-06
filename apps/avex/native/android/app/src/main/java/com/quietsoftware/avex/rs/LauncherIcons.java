package com.quietsoftware.avex.rs;

import android.content.ComponentName;
import android.content.Context;
import android.content.pm.PackageManager;

/**
 * The home-screen entry is the {@code .icon.Rs} activity-alias. Until 2026-12-05 the app had 24
 * launcher icons, one alias each with exactly one enabled, and picking another disabled this one.
 * The others are gone from the manifest, so a phone that had picked one would have no launcher
 * entry at all: this puts the alias back to the manifest's own state (enabled). Enabling never
 * ends a task, so it is safe with the app in front. Called after an update (Reminders, on
 * MY_PACKAGE_REPLACED) and when the app opens.
 */
final class LauncherIcons {
    private LauncherIcons() {}

    static void restore(Context c) {
        ComponentName rs = new ComponentName(c.getPackageName(), "com.quietsoftware.avex.rs.icon.Rs");
        PackageManager pm = c.getPackageManager();
        try {
            if (pm.getComponentEnabledSetting(rs) == PackageManager.COMPONENT_ENABLED_STATE_DISABLED) {
                pm.setComponentEnabledSetting(rs, PackageManager.COMPONENT_ENABLED_STATE_DEFAULT, PackageManager.DONT_KILL_APP);
            }
        } catch (IllegalArgumentException | SecurityException e) {
            android.util.Log.w("avex", "launcher entry not restored: " + e);
        }
    }
}
