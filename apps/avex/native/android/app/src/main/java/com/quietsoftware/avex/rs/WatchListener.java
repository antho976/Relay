package com.quietsoftware.avex.rs;

import android.util.Log;

import com.google.android.gms.wearable.MessageEvent;
import com.google.android.gms.wearable.WearableListenerService;

/**
 * The wrist's commands, heart rate and buzz acks (/cmd, /hr, /haptic), with the app open or not:
 * the system starts this service, and the process with it, when a message arrives. The bytes go to
 * Rust (WatchLink), which handles them on the store's worker before this returns.
 */
public class WatchListener extends WearableListenerService {
    @Override
    public void onMessageReceived(MessageEvent event) {
        try {
            WatchLink.message(this, event.getPath(), event.getData());
        } catch (RuntimeException | UnsatisfiedLinkError e) {
            // Contained: the wrist resends a command it has no ack for.
            Log.w("avex", "watch message dropped: " + e);
        }
    }
}
