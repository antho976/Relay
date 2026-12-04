package com.quietsoftware.avex.rs;

import android.content.ComponentName;
import android.content.Context;
import android.content.pm.PackageManager;

/**
 * The home-screen icon (Appearance's App icon): one {@code .icon.<key>} activity-alias per skin in
 * the manifest, exactly one enabled. As the Kotlin app's AppIconManager: the target is enabled
 * before the rest are disabled, so there is never a moment with no launcher entry, and the swap
 * runs only once the app has left the foreground (AvexActivity.onStop after onUserLeaveHint),
 * because disabling the alias that launched a task in the foreground can end that task.
 */
final class LauncherIcons {
    private LauncherIcons() {}

    /** appearance.rs's SKINS keys, in its order; Rs ships enabled. */
    static final String[] KEYS = {
        "Rs", "Default", "AvexSignal", "SolidRed", "SolidEmber", "SolidGold", "SolidOlive", "SolidNavy",
        "SolidPaper", "MetalGold", "MetalChrome", "MetalCopper", "StealthCrimson", "StealthCyan",
        "MoltenEmber", "MoltenPlasma", "NebulaViolet", "NebulaTeal", "AuroraNorthern", "AuroraDusk",
        "GemEmerald", "GemHolo", "GymChalk", "GymIron",
    };

    private static ComponentName alias(Context c, String key) {
        return new ComponentName(c.getPackageName(), "com.quietsoftware.avex.rs.icon." + key);
    }

    private static boolean enabled(PackageManager pm, ComponentName n, boolean byDefault) {
        int s = pm.getComponentEnabledSetting(n);
        return s == PackageManager.COMPONENT_ENABLED_STATE_DEFAULT ? byDefault : s == PackageManager.COMPONENT_ENABLED_STATE_ENABLED;
    }

    /** Enable {@code key}'s alias (an unknown one is Rs) and disable the rest; nothing when it already is so. */
    static void apply(Context c, String key) {
        String want = "Rs";
        for (String k : KEYS) {
            if (k.equals(key)) want = k;
        }
        PackageManager pm = c.getPackageManager();
        boolean already = true;
        for (String k : KEYS) {
            if (enabled(pm, alias(c, k), k.equals("Rs")) != k.equals(want)) already = false;
        }
        if (already) return;
        try {
            pm.setComponentEnabledSetting(alias(c, want), PackageManager.COMPONENT_ENABLED_STATE_ENABLED, PackageManager.DONT_KILL_APP);
            for (String k : KEYS) {
                if (!k.equals(want)) {
                    pm.setComponentEnabledSetting(alias(c, k), PackageManager.COMPONENT_ENABLED_STATE_DISABLED, PackageManager.DONT_KILL_APP);
                }
            }
        } catch (IllegalArgumentException | SecurityException e) {
            android.util.Log.w("avex", "launcher icon not changed: " + e);
        }
    }
}
