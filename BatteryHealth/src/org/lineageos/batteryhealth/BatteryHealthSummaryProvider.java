package org.lineageos.batteryhealth;

import android.content.ContentProvider;
import android.content.ContentValues;
import android.content.Context;
import android.database.Cursor;
import android.net.Uri;
import android.os.Bundle;

public class BatteryHealthSummaryProvider extends ContentProvider {

    private static final String METHOD_SUMMARY = "summary";
    private static final String KEY_SUMMARY = "com.android.settings.summary";

    @Override
    public boolean onCreate() {
        return true;
    }

    @Override
    public Bundle call(String method, String arg, Bundle extras) {
        if (!METHOD_SUMMARY.equals(method)) {
            return null;
        }
        Context context = getContext();
        if (context == null) {
            return null;
        }
        Bundle result = new Bundle();
        BatteryGaugeReader.Snapshot snapshot = BatteryGaugeReader.read();
        String summary;
        if (!snapshot.valid) {
            summary = context.getString(R.string.battery_health_unavailable);
        } else if (snapshot.cycleCount >= 0) {
            summary = context.getResources().getQuantityString(
                    R.plurals.battery_health_summary_with_cycles,
                    snapshot.cycleCount,
                    snapshot.healthPercent,
                    snapshot.cycleCount);
        } else {
            summary = context.getString(
                    R.string.battery_health_summary_percent_only,
                    snapshot.healthPercent);
        }
        result.putString(KEY_SUMMARY, summary);
        return result;
    }

    @Override
    public Cursor query(Uri uri, String[] projection, String selection,
            String[] selectionArgs, String sortOrder) {
        return null;
    }

    @Override
    public String getType(Uri uri) {
        return null;
    }

    @Override
    public Uri insert(Uri uri, ContentValues values) {
        return null;
    }

    @Override
    public int delete(Uri uri, String selection, String[] selectionArgs) {
        return 0;
    }

    @Override
    public int update(Uri uri, ContentValues values, String selection, String[] selectionArgs) {
        return 0;
    }
}
