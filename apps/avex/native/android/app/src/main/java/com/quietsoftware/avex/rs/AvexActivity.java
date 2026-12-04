package com.quietsoftware.avex.rs;

import android.Manifest;
import android.app.AlertDialog;
import android.content.Intent;
import android.content.SharedPreferences;
import android.content.pm.PackageManager;
import android.net.Uri;
import android.os.Build;
import android.provider.Settings;

import androidx.core.content.ContextCompat;
import androidx.core.view.WindowCompat;
import androidx.core.view.WindowInsetsControllerCompat;

import com.google.androidgamesdk.GameActivity;

import java.io.File;
import java.io.FileOutputStream;
import java.io.InputStream;
import java.io.OutputStream;

/**
 * Avex RS's activity: GameActivity, plus what Android gives an app only through Java.
 *
 * The app is Rust (libavex.so); this class exists because
 * - edge to edge: the app draws under the bars and keeps clear of them itself (android.rs);
 * - Back: AndroidX's back dispatcher finishes the activity before the key reaches native code, so
 *   a callback here hands every Back to Rust, which goes back a tab or leaves;
 * - a link (VIDEO's YouTube search) goes to another app by an intent, which needs no permission;
 * - the backup picker: the system's document picker, the file copied into the cache for Rust;
 * - the shell: Rust decides (shell.rs) and calls applyShell, which starts or stops WorkoutService
 *   and arms or cancels RestAlarm (Shell.apply), and asks once for the permissions those need;
 * - the watch: WatchLink is started here as well as by WatchListener, whichever comes first;
 * - progress photos (stage 7): the system camera (ACTION_IMAGE_CAPTURE into a file of
 *   files/progress_photos through a FileProvider; the app declares no CAMERA permission, so none is
 *   needed) and the system photo picker (PickVisualMedia; no storage permission), the file handed
 *   to Rust, which keeps it on the phone; and the notification and exact-alarm state Settings
 *   shows, with a way to the system page for each.
 * Nothing here decides what a workout shows or when a rest ends.
 */
public class AvexActivity extends GameActivity {
    // Loaded here too, not only through android.app.lib_name: a launch through one of the
    // .icon.* aliases names the alias, and GameActivity reads the library from its meta-data.
    static {
        System.loadLibrary("avex");
    }

    private static final int ASK_NOTIFY = 42;

    /** The Back gesture or key, to Rust. */
    private static native void nativeBack();

    /** The picker's answer, to Rust: the copy's path, or "" and why ("" when nothing was picked). */
    private static native void nativePicked(String path, String why);

    /** Called from Rust (android.rs, `open_link`): the link to whatever app views it. */
    public void openLink(String url) {
        try {
            Intent i = new Intent(Intent.ACTION_VIEW, Uri.parse(url));
            i.addFlags(Intent.FLAG_ACTIVITY_NEW_TASK);
            startActivity(i);
        } catch (android.content.ActivityNotFoundException e) {
            android.util.Log.w("avex", "no app opens " + url);
        }
    }

    /** The system's document picker; its answer is copied off the UI thread ([`copyPicked`]). */
    private final androidx.activity.result.ActivityResultLauncher<String[]> picker =
        registerForActivityResult(new androidx.activity.result.contract.ActivityResultContracts.OpenDocument(), this::copyPicked);

    /** Called from Rust (`pick_backup`): the system's picker for the Kotlin app's backup ZIP. */
    public void pickBackup() {
        runOnUiThread(() -> {
            try {
                picker.launch(new String[] {"application/zip", "application/octet-stream"});
            } catch (android.content.ActivityNotFoundException e) {
                nativePicked("", getString(R.string.pick_none));
            }
        });
    }

    /** The "Save to" sheet's answer, to Rust: what to say ("" when cancelled). */
    private static native void nativeSaved(String words);

    /** The export waiting for the "Save to" sheet's answer: its file and name. */
    private File saving;
    private String savingName = "";

    /** One "Save to" sheet per type: CreateDocument takes the type when it is made. */
    private final androidx.activity.result.ActivityResultLauncher<String> saveCsv =
        registerForActivityResult(new androidx.activity.result.contract.ActivityResultContracts.CreateDocument("text/csv"), this::copySaved);
    private final androidx.activity.result.ActivityResultLauncher<String> saveJson =
        registerForActivityResult(new androidx.activity.result.contract.ActivityResultContracts.CreateDocument("application/json"), this::copySaved);
    private final androidx.activity.result.ActivityResultLauncher<String> saveBinary =
        registerForActivityResult(new androidx.activity.result.contract.ActivityResultContracts.CreateDocument("application/octet-stream"), this::copySaved);

    /** Called from Rust (`save_file`): the system's "Save to" sheet for an export in the data folder. */
    public void saveFile(String path, String name, String mime) {
        runOnUiThread(() -> {
            saving = new File(path);
            savingName = name;
            try {
                if (mime.equals("text/csv")) saveCsv.launch(name);
                else if (mime.equals("application/json")) saveJson.launch(name);
                else saveBinary.launch(name);
            } catch (android.content.ActivityNotFoundException e) {
                nativeSaved(getString(R.string.save_none, path));
            }
        });
    }

    /** The export copied where the person chose, off the UI thread (a backup can be large). */
    private void copySaved(Uri uri) {
        File from = saving;
        String name = savingName;
        saving = null;
        if (uri == null || from == null) {
            nativeSaved("");
            return;
        }
        new Thread(() -> {
            try (InputStream in = new java.io.FileInputStream(from);
                 OutputStream out = getContentResolver().openOutputStream(uri, "wt")) {
                if (out == null) throw new java.io.IOException(uri.toString());
                byte[] buf = new byte[1 << 16];
                for (int n; (n = in.read(buf)) > 0; ) out.write(buf, 0, n);
                nativeSaved(getString(R.string.saved, name));
            } catch (java.io.IOException | SecurityException e) {
                nativeSaved(getString(R.string.save_failed, name));
            }
        }, "avex-save").start();
    }

    /** The file picked, copied into the cache for Rust, which deletes it after the import. */
    private void copyPicked(Uri uri) {
        if (uri == null) {
            nativePicked("", "");
            return;
        }
        // Off the UI thread: a backup with photos can be hundreds of megabytes.
        new Thread(() -> {
            File dir = new File(getCacheDir(), "import");
            File to = new File(dir, "picked.zip");
            try {
                if (!dir.isDirectory() && !dir.mkdirs()) throw new java.io.IOException(dir.getPath());
                try (InputStream in = getContentResolver().openInputStream(uri);
                     OutputStream out = new FileOutputStream(to)) {
                    if (in == null) throw new java.io.IOException(uri.toString());
                    byte[] buf = new byte[1 << 16];
                    for (int n; (n = in.read(buf)) > 0; ) out.write(buf, 0, n);
                }
                nativePicked(to.getAbsolutePath(), "");
            } catch (java.io.IOException | SecurityException e) {
                //noinspection ResultOfMethodCallIgnored
                to.delete();
                nativePicked("", getString(R.string.pick_unreadable));
            }
        }, "avex-pick").start();
    }

    /**
     * Called from Rust (`apply_shell`) whenever shell.rs decides something new (Shell.apply carries
     * it out), and asks once for the permissions it needs: exact alarms said once, notifications
     * asked once while a workout is open.
     */
    public void applyShell(boolean ongoing, String title, String text, int chrono, long chronoAt,
                           int alarm, long alarmAt, String doneTitle, String doneText,
                           String thenTitle, String thenText, int thenChrono, long thenAt, boolean ask) {
        // A workout open keeps the screen on, as the Kotlin app does by default.
        runOnUiThread(() -> {
            if (ongoing) getWindow().addFlags(android.view.WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
            else getWindow().clearFlags(android.view.WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
        });
        int exact = Shell.apply(this, ongoing, title, text, chrono, chronoAt, alarm, alarmAt, doneTitle, doneText,
            thenTitle, thenText, thenChrono, thenAt);
        if (exact == Shell.UNCHANGED) return;
        if (exact == Shell.INEXACT) onceAbout("told_inexact", R.string.inexact_title, R.string.inexact_text,
            Build.VERSION.SDK_INT >= Build.VERSION_CODES.S
                ? new Intent(Settings.ACTION_REQUEST_SCHEDULE_EXACT_ALARM, Uri.parse("package:" + getPackageName()))
                : null);
        if (ask) askNotificationsOnce();
    }

    /**
     * Called from Rust (`haptic`): one buzz, Kotlin's Strong mapping (HapticExt.kt): 0 a logged set
     * or the rest's last ten seconds (VIRTUAL_KEY), 1 a record or the rest's end (LONG_PRESS).
     */
    public void haptic(int kind) {
        runOnUiThread(() -> getWindow().getDecorView().performHapticFeedback(
            kind == 1 ? android.view.HapticFeedbackConstants.LONG_PRESS : android.view.HapticFeedbackConstants.VIRTUAL_KEY));
    }

    private SharedPreferences prefs() {
        return getSharedPreferences("shell", MODE_PRIVATE);
    }

    /** Android 13 and later: the notification permission, explained first, asked once. A refusal
     *  holds nothing up; the workout runs without the notifications. */
    private void askNotificationsOnce() {
        if (Build.VERSION.SDK_INT < Build.VERSION_CODES.TIRAMISU) return;
        if (ContextCompat.checkSelfPermission(this, Manifest.permission.POST_NOTIFICATIONS) == PackageManager.PERMISSION_GRANTED) return;
        if (prefs().getBoolean("asked_notify", false)) return;
        prefs().edit().putBoolean("asked_notify", true).apply();
        runOnUiThread(() -> new AlertDialog.Builder(this)
            .setTitle(R.string.notify_title)
            .setMessage(R.string.notify_text)
            .setPositiveButton(R.string.notify_allow,
                (d, w) -> requestPermissions(new String[] {Manifest.permission.POST_NOTIFICATIONS}, ASK_NOTIFY))
            .setNegativeButton(R.string.not_now, null)
            .show());
    }

    /** A plain-words note shown once ever, with a way to the setting when there is one. */
    private void onceAbout(String flag, int title, int text, Intent settings) {
        if (prefs().getBoolean(flag, false)) return;
        prefs().edit().putBoolean(flag, true).apply();
        runOnUiThread(() -> {
            AlertDialog.Builder b = new AlertDialog.Builder(this).setTitle(title).setMessage(text)
                .setNegativeButton(R.string.ok, null);
            if (settings != null) {
                b.setPositiveButton(R.string.open_settings, (d, w) -> {
                    try {
                        startActivity(settings);
                    } catch (android.content.ActivityNotFoundException e) {
                        android.util.Log.w("avex", "no exact-alarm settings screen");
                    }
                });
            }
            b.show();
        });
    }

    /** The camera's or the picker's answer, to Rust: the file in progress_photos, or "" and why. */
    private static native void nativePhoto(String path, String why);

    /** The file the camera is writing, while it is open. */
    private File shooting;

    private File photoDir() throws java.io.IOException {
        File dir = new File(getFilesDir(), "progress_photos");
        if (!dir.isDirectory() && !dir.mkdirs()) throw new java.io.IOException(dir.getPath());
        return dir;
    }

    private final androidx.activity.result.ActivityResultLauncher<Uri> camera =
        registerForActivityResult(new androidx.activity.result.contract.ActivityResultContracts.TakePicture(), ok -> {
            File f = shooting;
            shooting = null;
            if (f != null && Boolean.TRUE.equals(ok) && f.length() > 0) {
                nativePhoto(f.getAbsolutePath(), "");
            } else {
                //noinspection ResultOfMethodCallIgnored
                if (f != null) f.delete();
                nativePhoto("", "");
            }
        });

    /** Called from Rust (`take_photo`): the system camera, writing straight into the app's files. */
    public void takePhoto() {
        runOnUiThread(() -> {
            try {
                File f = new File(photoDir(), "cam-" + System.currentTimeMillis() + ".jpg");
                shooting = f;
                camera.launch(androidx.core.content.FileProvider.getUriForFile(this, getPackageName() + ".photos", f));
            } catch (java.io.IOException | IllegalArgumentException | android.content.ActivityNotFoundException e) {
                shooting = null;
                nativePhoto("", getString(R.string.camera_none));
            }
        });
    }

    private final androidx.activity.result.ActivityResultLauncher<androidx.activity.result.PickVisualMediaRequest> photoPicker =
        registerForActivityResult(new androidx.activity.result.contract.ActivityResultContracts.PickVisualMedia(), this::copyPhoto);

    /** Called from Rust (`pick_photo`): the system photo picker, images only. */
    public void pickPhoto() {
        runOnUiThread(() -> {
            try {
                photoPicker.launch(new androidx.activity.result.PickVisualMediaRequest.Builder()
                    .setMediaType(androidx.activity.result.contract.ActivityResultContracts.PickVisualMedia.ImageOnly.INSTANCE)
                    .build());
            } catch (android.content.ActivityNotFoundException e) {
                nativePhoto("", getString(R.string.pick_none));
            }
        });
    }

    /** The photo picked, copied into progress_photos off the UI thread. */
    private void copyPhoto(Uri uri) {
        if (uri == null) {
            nativePhoto("", "");
            return;
        }
        new Thread(() -> {
            File to = null;
            try {
                to = new File(photoDir(), "pick-" + System.currentTimeMillis() + ".img");
                try (InputStream in = getContentResolver().openInputStream(uri);
                     OutputStream out = new FileOutputStream(to)) {
                    if (in == null) throw new java.io.IOException(uri.toString());
                    byte[] buf = new byte[1 << 16];
                    for (int n; (n = in.read(buf)) > 0; ) out.write(buf, 0, n);
                }
                nativePhoto(to.getAbsolutePath(), "");
            } catch (java.io.IOException | SecurityException e) {
                //noinspection ResultOfMethodCallIgnored
                if (to != null) to.delete();
                nativePhoto("", getString(R.string.photo_unreadable));
            }
        }, "avex-photo-pick").start();
    }

    /** Called from Rust (Settings): bit 1 notifications allowed, bit 2 exact alarms allowed. */
    public int phoneState() {
        int bits = androidx.core.app.NotificationManagerCompat.from(this).areNotificationsEnabled() ? 1 : 0;
        boolean exact = Build.VERSION.SDK_INT < Build.VERSION_CODES.S
            || getSystemService(android.app.AlarmManager.class).canScheduleExactAlarms();
        return bits | (exact ? 2 : 0);
    }

    /** Called from Rust (Settings): the system page for "notifications" or "alarms". */
    public void openSystem(String which) {
        Intent i;
        if ("alarms".equals(which) && Build.VERSION.SDK_INT >= Build.VERSION_CODES.S) {
            i = new Intent(Settings.ACTION_REQUEST_SCHEDULE_EXACT_ALARM, Uri.parse("package:" + getPackageName()));
        } else {
            i = new Intent(Settings.ACTION_APP_NOTIFICATION_SETTINGS).putExtra(Settings.EXTRA_APP_PACKAGE, getPackageName());
        }
        try {
            startActivity(i);
        } catch (android.content.ActivityNotFoundException e) {
            android.util.Log.w("avex", "no settings screen for " + which);
        }
    }

    // ── Health Connect (stage 9): read only, asked from Settings, never at launch ──

    /** Health Connect's answer, to Rust (relay_gym::health::parse's lines). */
    private static native void nativeHealth(String lines);

    /** The permission sheet closed: Rust reads the grants again. */
    private static native void nativeHealthChanged();

    private final androidx.activity.result.ActivityResultLauncher<String[]> healthAsk =
        registerForActivityResult(new androidx.activity.result.contract.ActivityResultContracts.RequestMultiplePermissions(),
            granted -> nativeHealthChanged());

    /** Called from Rust: "" without Health Connect, else "ok" and the kinds granted. */
    public String healthState() {
        return HealthReader.state(this);
    }

    /** Called from Rust (the Settings row): Health Connect's own sheet for the six read
     *  permissions. A refusal leaves the app as it was. */
    public void askHealth() {
        if (!HealthReader.available(this)) return;
        runOnUiThread(() -> {
            try {
                healthAsk.launch(HealthReader.PERMISSIONS);
            } catch (android.content.ActivityNotFoundException e) {
                nativeHealthChanged();
            }
        });
    }

    /** Called from Rust (the Settings row, once granted): Health Connect's page for this app. */
    public void openHealth() {
        if (Build.VERSION.SDK_INT < Build.VERSION_CODES.UPSIDE_DOWN_CAKE) return;
        Intent i = new Intent(android.health.connect.HealthConnectManager.ACTION_MANAGE_HEALTH_PERMISSIONS)
            .putExtra(Intent.EXTRA_PACKAGE_NAME, getPackageName());
        try {
            startActivity(i);
        } catch (android.content.ActivityNotFoundException | SecurityException e) {
            try {
                startActivity(new Intent("android.health.connect.action.HEALTH_HOME_SETTINGS"));
            } catch (android.content.ActivityNotFoundException e2) {
                android.util.Log.w("avex", "no Health Connect page");
            }
        }
    }

    /** Called from Rust when a read is due: read off the UI thread, the answer handed back. */
    public void readHealth(String request) {
        HealthReader.read(this, request, AvexActivity::nativeHealth);
    }

    /** Called from Rust: the week's training reminders (Reminders keeps and arms them). */
    public void setReminders(String list) {
        Reminders.set(this, list);
    }

    /** Called from Rust when the app comes to the front: the system's "Remove animations" is on. */
    public boolean animationsOff() {
        return android.provider.Settings.Global.getFloat(getContentResolver(),
            android.provider.Settings.Global.ANIMATOR_DURATION_SCALE, 1f) == 0f;
    }

    /** The launcher icon Appearance picked (a SKINS key), set from Rust; swapped on leaving. */
    private volatile String iconWanted;
    /** The person left with Home or Recents (not a dialog or the camera over the app). */
    private boolean leaving;

    /** Called from Rust when the icon picked changes (and once at start with the kept one). */
    public void setIcon(String key) {
        iconWanted = key;
    }

    @Override
    protected void onUserLeaveHint() {
        super.onUserLeaveHint();
        leaving = true;
    }

    @Override
    protected void onResume() {
        super.onResume();
        leaving = false;
    }

    @Override
    protected void onStop() {
        super.onStop();
        String key = iconWanted;
        if (leaving && key != null) {
            leaving = false;
            LauncherIcons.apply(getApplicationContext(), key);
        }
    }

    @Override
    protected void onCreate(android.os.Bundle saved) {
        super.onCreate(saved);
        WindowCompat.setDecorFitsSystemWindows(getWindow(), false);
        WindowInsetsControllerCompat c = WindowCompat.getInsetsController(getWindow(), getWindow().getDecorView());
        c.setAppearanceLightStatusBars(false);
        c.setAppearanceLightNavigationBars(false);
        // The watch's door: the process's one store worker, shared with the screen (WatchLink).
        WatchLink.start(this);
        getOnBackPressedDispatcher().addCallback(this, new androidx.activity.OnBackPressedCallback(true) {
            @Override
            public void handleOnBackPressed() {
                nativeBack();
            }
        });
    }
}
