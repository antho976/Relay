package com.quietsoftware.avex.rs;

import android.annotation.SuppressLint;
import android.content.Context;
import android.net.Uri;
import android.util.Log;

import com.google.android.gms.wearable.CapabilityClient;
import com.google.android.gms.wearable.CapabilityInfo;
import com.google.android.gms.wearable.PutDataRequest;
import com.google.android.gms.wearable.Wearable;

/**
 * The watch's door, carrying bytes only (watch.rs decides). Started by whichever comes first, the
 * activity or WatchListener (a message with the app closed): it loads libavex.so and starts the
 * process's one store worker on the app's files folder, shared with the screen. Rust calls back
 * put, delete and shell from that worker; the Kotlin wear app's capability (avex_wear_app) tells
 * Rust whether a watch is paired and in reach.
 */
final class WatchLink {
    private static final String CAPABILITY = "avex_wear_app";
    /** The application context only, which lives as long as the process. */
    @SuppressLint("StaticFieldLeak")
    private static Context app;

    private WatchLink() {}

    private static native void nativeStart(String dir);

    private static native boolean nativeMessage(String path, byte[] data);

    private static native void nativeNodes(boolean paired, boolean reachable);

    static synchronized void start(Context c) {
        if (app != null) return;
        app = c.getApplicationContext();
        System.loadLibrary("avex");
        nativeStart(app.getFilesDir().getAbsolutePath());
        try {
            Wearable.getCapabilityClient(app).addListener(info -> nodes(), CAPABILITY);
        } catch (RuntimeException e) {
            Log.w("avex", "no Wearable API: " + e);
        }
        nodes();
    }

    /** A message from the wrist, handled before this returns (the listener keeps the process). */
    static void message(Context c, String path, byte[] data) {
        start(c);
        if (!nativeMessage(path, data == null ? new byte[0] : data)) Log.w("avex", "watch message not handled in time: " + path);
    }

    /** Paired: any node with the wear app; in reach: one reachable now. No Play services: neither. */
    private static void nodes() {
        try {
            CapabilityClient cc = Wearable.getCapabilityClient(app);
            cc.getCapability(CAPABILITY, CapabilityClient.FILTER_ALL).addOnCompleteListener(all ->
                cc.getCapability(CAPABILITY, CapabilityClient.FILTER_REACHABLE).addOnCompleteListener(near ->
                    nativeNodes(has(all.isSuccessful() ? all.getResult() : null), has(near.isSuccessful() ? near.getResult() : null))));
        } catch (RuntimeException e) {
            nativeNodes(false, false);
        }
    }

    private static boolean has(CapabilityInfo info) {
        return info != null && !info.getNodes().isEmpty();
    }

    /** From Rust: a DataItem at `path`, sent at once. */
    @SuppressWarnings("unused")
    static void put(String path, byte[] data) {
        PutDataRequest r = PutDataRequest.create(path);
        r.setData(data);
        r.setUrgent();
        Wearable.getDataClient(app).putDataItem(r);
    }

    /** From Rust: the DataItem at `path` gone, on every node. */
    @SuppressWarnings("unused")
    static void delete(String path) {
        Wearable.getDataClient(app).deleteDataItems(Uri.parse("wear://*" + path));
    }

    /** From Rust, with no screen open: what shell.rs decided (AvexActivity.applyShell's values). */
    @SuppressWarnings("unused")
    static void shell(boolean ongoing, String title, String text, int chrono, long chronoAt,
                      int alarm, long alarmAt, String doneTitle, String doneText,
                      String thenTitle, String thenText, int thenChrono, long thenAt, boolean ask) {
        Shell.apply(app, ongoing, title, text, chrono, chronoAt, alarm, alarmAt, doneTitle, doneText,
            thenTitle, thenText, thenChrono, thenAt);
    }
}
