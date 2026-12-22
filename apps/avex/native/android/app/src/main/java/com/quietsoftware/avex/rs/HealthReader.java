package com.quietsoftware.avex.rs;

import android.content.Context;
import android.content.pm.PackageManager;
import android.health.connect.AggregateRecordsGroupedByPeriodResponse;
import android.health.connect.AggregateRecordsRequest;
import android.health.connect.HealthConnectException;
import android.health.connect.HealthConnectManager;
import android.health.connect.LocalTimeRangeFilter;
import android.health.connect.ReadRecordsRequestUsingFilters;
import android.health.connect.ReadRecordsResponse;
import android.health.connect.TimeInstantRangeFilter;
import android.health.connect.datatypes.ExerciseSessionRecord;
import android.health.connect.datatypes.HeartRateVariabilityRmssdRecord;
import android.health.connect.datatypes.Record;
import android.health.connect.datatypes.RestingHeartRateRecord;
import android.health.connect.datatypes.SleepSessionRecord;
import android.health.connect.datatypes.StepsRecord;
import android.health.connect.datatypes.WeightRecord;
import android.os.Build;
import android.os.OutcomeReceiver;

import androidx.annotation.RequiresApi;

import java.time.Instant;
import java.time.LocalDateTime;
import java.time.Period;
import java.time.ZoneId;
import java.util.List;
import java.util.concurrent.CountDownLatch;
import java.util.concurrent.Executor;
import java.util.concurrent.Executors;
import java.util.concurrent.TimeUnit;
import java.util.concurrent.atomic.AtomicReference;

/**
 * Reads Health Connect through the platform API (android.health.connect, Android 14 and later), so
 * no Kotlin and no library: Jetpack's client is Kotlin-only, the platform's is plain Java. Only
 * reads; Avex RS writes nothing to Health Connect. Nothing here decides what to read or what a
 * record means: Rust (relay_gym::health) sends the request, one line per kind
 * ("kind\tfromMs\ttoMs"), and gets back every record as a line, plus "done" for each kind read
 * without error or "fail" with why. Everything runs on one background thread, one kind at a time.
 */
final class HealthReader {
    /** The kinds, their Rust codes and their read permissions, in relay_gym::health::Kind's order. */
    static final String[] CODES = {"sleep", "resting_hr", "hrv", "steps", "weight", "exercise"};
    static final String[] PERMISSIONS = {
        "android.permission.health.READ_SLEEP",
        "android.permission.health.READ_RESTING_HEART_RATE",
        "android.permission.health.READ_HEART_RATE_VARIABILITY",
        "android.permission.health.READ_STEPS",
        "android.permission.health.READ_WEIGHT",
        "android.permission.health.READ_EXERCISE",
    };
    /** At most this many pages of one kind, as Kotlin's readAllPages bounds it. */
    private static final int MAX_PAGES = 20;
    private static final Executor ONE = Executors.newSingleThreadExecutor(r -> new Thread(r, "avex-health"));

    private HealthReader() {}

    static boolean available(Context c) {
        return Build.VERSION.SDK_INT >= Build.VERSION_CODES.UPSIDE_DOWN_CAKE
            && c.getSystemService(HealthConnectManager.class) != null;
    }

    /** "" without Health Connect, else "ok" and the kinds whose permission is granted. */
    static String state(Context c) {
        if (!available(c)) return "";
        StringBuilder b = new StringBuilder("ok");
        for (int i = 0; i < CODES.length; i++) {
            if (c.checkSelfPermission(PERMISSIONS[i]) == PackageManager.PERMISSION_GRANTED) b.append(',').append(CODES[i]);
        }
        return b.toString();
    }

    interface Answer {
        void done(String lines);
    }

    /** Carries the request out off the UI thread; `answer` is called on that thread. */
    static void read(Context c, String request, Answer answer) {
        if (Build.VERSION.SDK_INT < Build.VERSION_CODES.UPSIDE_DOWN_CAKE || !available(c)) return;
        Context app = c.getApplicationContext();
        ONE.execute(() -> answer.done(readAll(app, request)));
    }

    @RequiresApi(Build.VERSION_CODES.UPSIDE_DOWN_CAKE)
    private static String readAll(Context c, String request) {
        HealthConnectManager hc = c.getSystemService(HealthConnectManager.class);
        StringBuilder out = new StringBuilder();
        for (String line : request.split("\n")) {
            String[] f = line.split("\t");
            if (f.length < 3) continue;
            String kind = f[0];
            long from;
            long to;
            try {
                from = Long.parseLong(f[1]);
                to = Long.parseLong(f[2]);
            } catch (NumberFormatException e) {
                continue;
            }
            StringBuilder got = new StringBuilder();
            try {
                switch (kind) {
                    case "sleep":
                        for (SleepSessionRecord r : records(hc, SleepSessionRecord.class, from, to)) {
                            got.append("sleep\t").append(r.getStartTime().toEpochMilli()).append('\t').append(r.getEndTime().toEpochMilli())
                                .append('\t').append(clean(r.getMetadata().getDataOrigin().getPackageName())).append('\n');
                        }
                        break;
                    case "resting_hr":
                        for (RestingHeartRateRecord r : records(hc, RestingHeartRateRecord.class, from, to)) {
                            got.append("resting_hr\t").append(r.getTime().toEpochMilli()).append('\t').append(r.getBeatsPerMinute()).append('\n');
                        }
                        break;
                    case "hrv":
                        for (HeartRateVariabilityRmssdRecord r : records(hc, HeartRateVariabilityRmssdRecord.class, from, to)) {
                            got.append("hrv\t").append(r.getTime().toEpochMilli()).append('\t').append(r.getHeartRateVariabilityMillis()).append('\n');
                        }
                        break;
                    case "weight":
                        for (WeightRecord r : records(hc, WeightRecord.class, from, to)) {
                            got.append("weight\t").append(r.getTime().toEpochMilli()).append('\t').append(r.getWeight().getInGrams() / 1000.0)
                                .append('\t').append(clean(r.getMetadata().getId())).append('\n');
                        }
                        break;
                    case "exercise":
                        for (ExerciseSessionRecord r : records(hc, ExerciseSessionRecord.class, from, to)) {
                            CharSequence title = r.getTitle();
                            got.append("exercise\t").append(r.getStartTime().toEpochMilli()).append('\t').append(r.getEndTime().toEpochMilli())
                                .append('\t').append(r.getExerciseType()).append('\t').append(clean(r.getMetadata().getId()))
                                .append('\t').append(clean(r.getMetadata().getDataOrigin().getPackageName()))
                                .append('\t').append(clean(title == null ? "" : title.toString())).append('\n');
                        }
                        break;
                    case "steps":
                        steps(hc, from, to, got);
                        break;
                    default:
                        continue;
                }
                out.append(got).append("done\t").append(kind).append('\t').append(from).append('\t').append(to).append('\n');
            } catch (Exception e) {
                // Not granted any more, Health Connect busy or updating, a timeout: that kind is
                // left as it was and asked again next time.
                out.append("fail\t").append(kind).append('\t').append(clean(e.getClass().getSimpleName())).append('\n');
            }
        }
        return out.toString();
    }

    private static String clean(String s) {
        return s == null ? "" : s.replace('\t', ' ').replace('\n', ' ');
    }

    /** Every page of one record type in [from, to), bounded by MAX_PAGES. */
    @RequiresApi(Build.VERSION_CODES.UPSIDE_DOWN_CAKE)
    private static <T extends Record> List<T> records(HealthConnectManager hc, Class<T> type, long from, long to) throws Exception {
        TimeInstantRangeFilter range = new TimeInstantRangeFilter.Builder()
            .setStartTime(Instant.ofEpochMilli(from)).setEndTime(Instant.ofEpochMilli(to)).build();
        List<T> all = new java.util.ArrayList<>();
        long token = -1;
        for (int page = 0; page < MAX_PAGES; page++) {
            ReadRecordsRequestUsingFilters.Builder<T> b = new ReadRecordsRequestUsingFilters.Builder<>(type)
                .setTimeRangeFilter(range).setPageSize(1000);
            if (token != -1) b.setPageToken(token);
            ReadRecordsResponse<T> r = await(cb -> hc.readRecords(b.build(), Runnable::run, cb));
            all.addAll(r.getRecords());
            token = r.getNextPageToken();
            if (token == -1 || r.getRecords().isEmpty()) break;
        }
        return all;
    }

    /** Health Connect's own daily step totals (its priority de-duplicates a phone and a watch),
     *  each day from local midnight; the line carries that midnight's epoch ms. */
    @RequiresApi(Build.VERSION_CODES.UPSIDE_DOWN_CAKE)
    private static void steps(HealthConnectManager hc, long from, long to, StringBuilder got) throws Exception {
        ZoneId zone = ZoneId.systemDefault();
        LocalDateTime start = Instant.ofEpochMilli(from).atZone(zone).toLocalDate().atStartOfDay();
        LocalDateTime end = Instant.ofEpochMilli(to).atZone(zone).toLocalDateTime();
        if (!start.isBefore(end)) return;
        AggregateRecordsRequest<Long> req = new AggregateRecordsRequest.Builder<Long>(
            new LocalTimeRangeFilter.Builder().setStartTime(start).setEndTime(end).build())
            .addAggregationType(StepsRecord.STEPS_COUNT_TOTAL).build();
        List<AggregateRecordsGroupedByPeriodResponse<Long>> days =
            await(cb -> hc.aggregateGroupByPeriod(req, Period.ofDays(1), Runnable::run, cb));
        for (AggregateRecordsGroupedByPeriodResponse<Long> d : days) {
            Long n = d.get(StepsRecord.STEPS_COUNT_TOTAL);
            if (n == null) continue;
            got.append("steps\t").append(d.getStartTime().atZone(zone).toInstant().toEpochMilli()).append('\t').append(n).append('\n');
        }
    }

    @RequiresApi(Build.VERSION_CODES.UPSIDE_DOWN_CAKE)
    private interface Call<R> {
        void start(OutcomeReceiver<R, HealthConnectException> cb);
    }

    /** One asynchronous call waited for (on the reader's own thread), up to 30 seconds. */
    @RequiresApi(Build.VERSION_CODES.UPSIDE_DOWN_CAKE)
    private static <R> R await(Call<R> call) throws Exception {
        CountDownLatch done = new CountDownLatch(1);
        AtomicReference<R> ok = new AtomicReference<>();
        AtomicReference<Exception> err = new AtomicReference<>();
        call.start(new OutcomeReceiver<R, HealthConnectException>() {
            @Override
            public void onResult(R r) {
                ok.set(r);
                done.countDown();
            }

            @Override
            public void onError(HealthConnectException e) {
                err.set(e);
                done.countDown();
            }
        });
        if (!done.await(30, TimeUnit.SECONDS)) throw new java.util.concurrent.TimeoutException();
        if (err.get() != null) throw err.get();
        return ok.get();
    }
}
