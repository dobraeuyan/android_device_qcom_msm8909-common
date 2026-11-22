package org.lineageos.batteryhealth;

import java.io.BufferedReader;
import java.io.File;
import java.io.FileReader;
import java.io.IOException;

public final class BatteryGaugeReader {

    private static final String[] CANDIDATE_NODES = {
        "/sys/class/power_supply/bms",
        "/sys/class/power_supply/coulometer"
    };

    public static final class Snapshot {
        public final boolean valid;
        public final long chargeFullUah;
        public final long chargeDesignUah;
        public final int chargeFullMah;
        public final int chargeDesignMah;
        public final float healthRatio;
        public final int healthPercent;
        public final int cycleCount;
        public final String gaugeHealth;

        private Snapshot(boolean valid, long chargeFullUah, long chargeDesignUah,
                int cycleCount, String gaugeHealth) {
            this.valid = valid;
            this.chargeFullUah = chargeFullUah;
            this.chargeDesignUah = chargeDesignUah;
            this.chargeFullMah = chargeFullUah > 0 ? Math.round(chargeFullUah / 1000f) : -1;
            this.chargeDesignMah = chargeDesignUah > 0 ? Math.round(chargeDesignUah / 1000f) : -1;
            if (valid && chargeDesignUah > 0) {
                float raw = (float) chargeFullUah / (float) chargeDesignUah;
                this.healthRatio = Math.max(0f, Math.min(1f, raw));
                this.healthPercent = Math.round(this.healthRatio * 100f);
            } else {
                this.healthRatio = 0f;
                this.healthPercent = -1;
            }
            this.cycleCount = cycleCount;
            this.gaugeHealth = gaugeHealth;
        }

        public static Snapshot invalid() {
            return new Snapshot(false, -1, -1, -1, null);
        }
    }

    private BatteryGaugeReader() {
    }

    public static Snapshot read() {
        for (String basePath : CANDIDATE_NODES) {
            File dir = new File(basePath);
            if (!dir.isDirectory()) {
                continue;
            }
            long full = readLong(new File(dir, "charge_full"));
            long design = readLong(new File(dir, "charge_full_design"));
            if (full <= 0 || design <= 0) {
                continue;
            }
            int cycles = (int) readLong(new File(dir, "cycle_count"));
            String health = readString(new File(dir, "health"));
            return new Snapshot(true, full, design, cycles, health);
        }
        return Snapshot.invalid();
    }

    private static long readLong(File file) {
        String value = readString(file);
        if (value == null) {
            return -1L;
        }
        try {
            return Long.parseLong(value);
        } catch (NumberFormatException e) {
            return -1L;
        }
    }

    private static String readString(File file) {
        if (!file.canRead()) {
            return null;
        }
        try (BufferedReader reader = new BufferedReader(new FileReader(file))) {
            String line = reader.readLine();
            return line != null ? line.trim() : null;
        } catch (IOException e) {
            return null;
        }
    }
}
