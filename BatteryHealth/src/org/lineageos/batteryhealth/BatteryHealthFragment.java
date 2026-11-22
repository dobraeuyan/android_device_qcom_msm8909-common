package org.lineageos.batteryhealth;

import android.app.ActionBar;
import android.app.Activity;
import android.content.BroadcastReceiver;
import android.content.Context;
import android.content.Intent;
import android.content.IntentFilter;
import android.os.Bundle;
import android.preference.Preference;
import android.preference.PreferenceFragment;
import android.view.View;
import android.widget.ListView;

import java.text.NumberFormat;
import java.util.Locale;

public class BatteryHealthFragment extends PreferenceFragment {

    private static final String KEY_ILLUSTRATION = "battery_health_illustration";
    private static final String KEY_STATUS = "battery_health_status";
    private static final String KEY_CAPACITY_FULL = "battery_capacity_full";
    private static final String KEY_CAPACITY_DESIGN = "battery_capacity_design";
    private static final String KEY_CYCLE_COUNT = "battery_cycle_count";
    private static final String KEY_GAUGE_HEALTH = "battery_gauge_health";
    private static final float ACTION_BAR_ELEVATION_HIGH = 8f;

    private IllustrationPreference mIllustrationPref;
    private Preference mStatusPref;
    private Preference mCapacityFullPref;
    private Preference mCapacityDesignPref;
    private Preference mCycleCountPref;
    private Preference mGaugeHealthPref;

    private final BroadcastReceiver mBatteryReceiver = new BroadcastReceiver() {
        @Override
        public void onReceive(Context context, Intent intent) {
            refreshData();
        }
    };

    @Override
    public void onCreate(Bundle savedInstanceState) {
        super.onCreate(savedInstanceState);
        addPreferencesFromResource(R.xml.battery_health_preferences);

        mIllustrationPref = (IllustrationPreference) findPreference(KEY_ILLUSTRATION);
        mStatusPref = findPreference(KEY_STATUS);
        mCapacityFullPref = findPreference(KEY_CAPACITY_FULL);
        mCapacityDesignPref = findPreference(KEY_CAPACITY_DESIGN);
        mCycleCountPref = findPreference(KEY_CYCLE_COUNT);
        mGaugeHealthPref = findPreference(KEY_GAUGE_HEALTH);
    }

    @Override
    public void onViewCreated(View view, Bundle savedInstanceState) {
        super.onViewCreated(view, savedInstanceState);
        ListView listView = view.findViewById(android.R.id.list);
        if (listView != null) {
            listView.setDivider(null);
            listView.setDividerHeight(0);
            listView.setPadding(0, 0, 0, 0);
            listView.setOnScrollChangeListener((v, scrollX, scrollY, oldScrollX, oldScrollY) -> {
                Activity activity = getActivity();
                ActionBar actionBar = activity != null ? activity.getActionBar() : null;
                if (actionBar != null) {
                    actionBar.setElevation(
                            v.canScrollVertically(-1) ? ACTION_BAR_ELEVATION_HIGH : 0f);
                }
            });
        }
        refreshData();
    }

    @Override
    public void onResume() {
        super.onResume();
        refreshData();
        if (mIllustrationPref != null) {
            mIllustrationPref.setHostResumed(true);
        }
        Activity activity = getActivity();
        if (activity != null) {
            activity.registerReceiver(
                    mBatteryReceiver, new IntentFilter(Intent.ACTION_BATTERY_CHANGED));
        }
    }

    @Override
    public void onPause() {
        Activity activity = getActivity();
        if (activity != null) {
            try {
                activity.unregisterReceiver(mBatteryReceiver);
            } catch (IllegalArgumentException ignored) {
            }
        }
        if (mIllustrationPref != null) {
            mIllustrationPref.setHostResumed(false);
        }
        super.onPause();
    }

    private void refreshData() {
        if (!isAdded()) {
            return;
        }
        BatteryGaugeReader.Snapshot snapshot = BatteryGaugeReader.read();
        String unavailable = getString(R.string.battery_health_unavailable);
        NumberFormat numberFormat = NumberFormat.getIntegerInstance(Locale.getDefault());

        if (snapshot.valid) {
            if (mIllustrationPref != null) {
                mIllustrationPref.setHealthRatio(snapshot.healthRatio);
            }
            if (mStatusPref != null) {
                String condition = formatCondition(snapshot.healthPercent);
                mStatusPref.setSummary(getString(
                        R.string.battery_health_status_format,
                        condition,
                        snapshot.healthPercent));
            }
            if (mCapacityFullPref != null) {
                mCapacityFullPref.setSummary(getString(
                        R.string.battery_health_mah_format,
                        numberFormat.format(snapshot.chargeFullMah)));
            }
            if (mCapacityDesignPref != null) {
                mCapacityDesignPref.setSummary(getString(
                        R.string.battery_health_mah_format,
                        numberFormat.format(snapshot.chargeDesignMah)));
            }
            if (mCycleCountPref != null) {
                mCycleCountPref.setSummary(snapshot.cycleCount >= 0
                        ? numberFormat.format(snapshot.cycleCount)
                        : unavailable);
            }
            if (mGaugeHealthPref != null) {
                mGaugeHealthPref.setSummary(formatGaugeHealth(snapshot.gaugeHealth));
            }
        } else {
            if (mStatusPref != null) {
                mStatusPref.setSummary(unavailable);
            }
            if (mCapacityFullPref != null) {
                mCapacityFullPref.setSummary(unavailable);
            }
            if (mCapacityDesignPref != null) {
                mCapacityDesignPref.setSummary(unavailable);
            }
            if (mCycleCountPref != null) {
                mCycleCountPref.setSummary(unavailable);
            }
            if (mGaugeHealthPref != null) {
                mGaugeHealthPref.setSummary(unavailable);
            }
        }
    }

    private String formatCondition(int percent) {
        if (percent >= 90) {
            return getString(R.string.battery_health_condition_optimal);
        }
        if (percent >= 80) {
            return getString(R.string.battery_health_condition_good);
        }
        if (percent >= 70) {
            return getString(R.string.battery_health_condition_fair);
        }
        return getString(R.string.battery_health_condition_degraded);
    }

    private String formatGaugeHealth(String raw) {
        if (raw == null || raw.isEmpty()) {
            return getString(R.string.battery_gauge_unknown);
        }
        switch (raw.toLowerCase(Locale.US)) {
            case "good":
                return getString(R.string.battery_gauge_good);
            case "overheat":
                return getString(R.string.battery_gauge_overheat);
            case "cold":
                return getString(R.string.battery_gauge_cold);
            case "dead":
                return getString(R.string.battery_gauge_dead);
            case "over voltage":
                return getString(R.string.battery_gauge_over_voltage);
            case "unspecified failure":
                return getString(R.string.battery_gauge_failure);
            default:
                return raw;
        }
    }
}
