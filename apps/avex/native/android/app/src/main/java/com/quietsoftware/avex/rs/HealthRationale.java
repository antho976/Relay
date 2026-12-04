package com.quietsoftware.avex.rs;

import android.app.Activity;
import android.os.Bundle;
import android.widget.ScrollView;
import android.widget.TextView;

/**
 * What Health Connect shows when the owner asks why Avex RS wants its data (its "privacy policy"
 * link, required before Health Connect will show the permission sheet at all). Plain words, no
 * logic: what is read, what for, and that nothing is written or sent anywhere.
 */
public class HealthRationale extends Activity {
    @Override
    protected void onCreate(Bundle saved) {
        super.onCreate(saved);
        TextView t = new TextView(this);
        int pad = (int) (24 * getResources().getDisplayMetrics().density);
        t.setPadding(pad, pad, pad, pad);
        t.setTextSize(16);
        t.setText(R.string.health_rationale);
        ScrollView s = new ScrollView(this);
        s.addView(t);
        setContentView(s);
        setTitle(R.string.health_title);
    }
}
