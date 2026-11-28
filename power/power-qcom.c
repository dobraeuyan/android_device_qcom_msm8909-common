/*
 * Copyright (C) 2026 The LineageOS Project
 */

#define LOG_TAG "PowerHAL-msm8909"

#include <errno.h>
#include <fcntl.h>
#include <pthread.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

#include <log/log.h>
#include <hardware/hardware.h>
#include <hardware/power.h>

#define CORE_CTL_MIN_CPUS    "/sys/devices/system/cpu/cpu0/core_ctl/min_cpus"
#define CPU0_MIN_FREQ        "/sys/devices/system/cpu/cpu0/cpufreq/scaling_min_freq"
#define CPUINFO_MIN_FREQ     "/sys/devices/system/cpu/cpu0/cpufreq/cpuinfo_min_freq"
#define CPUINFO_MAX_FREQ     "/sys/devices/system/cpu/cpu0/cpufreq/cpuinfo_max_freq"

#define TOP_APP_STUNE        "/dev/stune/top-app/schedtune.boost"

#define GPU_MIN_FREQ         "/sys/class/kgsl/kgsl-3d0/devfreq/min_freq"
#define GPU_MAX_FREQ         "/sys/class/kgsl/kgsl-3d0/max_gpuclk"
#define GPU_AVAIL_FREQS      "/sys/class/kgsl/kgsl-3d0/devfreq/available_frequencies"

#ifndef TAP_TO_WAKE_NODE
#define TAP_TO_WAKE_NODE     "/sys/devices/virtual/gesture_mode/tp_gesture_status/gesture"
#endif
#define TAP_TO_WAKE_NODE_ALT "/sys/android_touch/SMWP"

#define BASE_INTERACTIVE_STUNE 10

#define INTERACTION_MS       900
#define INTERACTION_MAX_MS   5000
#define INTERACTION_FREQ     998400
#define INTERACTION_CPUS     4
#define INTERACTION_STUNE    15

#define SUSTAINED_CPUS       4
#define SUSTAINED_STUNE      15

#define LAUNCH_MS            2000
#define LAUNCH_CPUS          4
#define LAUNCH_STUNE         30

#define MAX_GPU_OPPS         16

struct power_target {
    int  freq;
    int  cpus;
    int  stune;
    int  gpu_freq;
    bool boosted;
};

static pthread_mutex_t s_lock = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t  s_cond;
static pthread_t       s_worker;
static bool            s_worker_started = false;

static bool     s_interactive      = true;
static bool     s_low_power        = false;
static bool     s_sustained        = false;
static bool     s_dirty            = false;
static bool     s_force_sync       = false;
static int64_t  s_inter_expiry_ms  = 0;
static int64_t  s_launch_expiry_ms = 0;
static uint32_t s_state_gen        = 0;

static int s_base_freq     = 200000;
static int s_inter_freq    = INTERACTION_FREQ;
static int s_max_freq      = 1267200;
static int s_base_cpus     = 1;
static int s_base_stune    = 0;
static int s_gpu_min_freq  = 0;
static int s_gpu_base_freq = 0;
static int s_gpu_max_freq  = 0;

static int64_t now_ms(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (int64_t)ts.tv_sec * 1000LL + (int64_t)(ts.tv_nsec / 1000000L);
}

static void ms_to_timespec(int64_t abs_ms, struct timespec *ts) {
    if (abs_ms < 0)
        abs_ms = 0;
    ts->tv_sec  = (time_t)(abs_ms / 1000LL);
    ts->tv_nsec = (long)((abs_ms % 1000LL) * 1000000LL);
}

static const char *tap_to_wake_node(void) {
    if (access(TAP_TO_WAKE_NODE, F_OK) == 0)
        return TAP_TO_WAKE_NODE;
    return TAP_TO_WAKE_NODE_ALT;
}

static bool sysfs_write(const char *path, const char *val) {
    int fd;
    do {
        fd = open(path, O_WRONLY | O_CLOEXEC);
    } while (fd < 0 && errno == EINTR);
    if (fd < 0) {
        ALOGV("open %s failed: %s", path, strerror(errno));
        return false;
    }

    size_t len = strlen(val);
    ssize_t n;
    do {
        n = write(fd, val, len);
    } while (n < 0 && errno == EINTR);

    bool ok = (n == (ssize_t)len);
    if (!ok)
        ALOGV("write %s=%s failed: %s", path, val, strerror(errno));
    close(fd);
    return ok;
}

static int sysfs_read_int(const char *path) {
    char buf[32];
    int fd;
    do {
        fd = open(path, O_RDONLY | O_CLOEXEC);
    } while (fd < 0 && errno == EINTR);
    if (fd < 0)
        return -1;
    ssize_t n;
    do {
        n = read(fd, buf, sizeof(buf) - 1);
    } while (n < 0 && errno == EINTR);
    close(fd);
    if (n <= 0)
        return -1;
    buf[n] = '\0';
    return atoi(buf);
}

static void sysfs_read_gpu_freqs(const char *path,
                                 int *out_min, int *out_mid, int *out_max) {
    char buf[256];
    int fd;
    do {
        fd = open(path, O_RDONLY | O_CLOEXEC);
    } while (fd < 0 && errno == EINTR);
    if (fd < 0)
        return;
    ssize_t n;
    do {
        n = read(fd, buf, sizeof(buf) - 1);
    } while (n < 0 && errno == EINTR);
    close(fd);
    if (n <= 0)
        return;
    buf[n] = '\0';

    int freqs[MAX_GPU_OPPS];
    int count = 0;
    const char *p = buf;
    while (*p && count < MAX_GPU_OPPS) {
        char *end = NULL;
        long val = strtol(p, &end, 10);
        if (end == p) {
            p++;
            continue;
        }
        if (val > 0)
            freqs[count++] = (int)val;
        p = end;
    }
    if (count == 0)
        return;

    int min_val = freqs[0];
    int max_val = freqs[0];
    for (int i = 1; i < count; i++) {
        if (freqs[i] < min_val)
            min_val = freqs[i];
        if (freqs[i] > max_val)
            max_val = freqs[i];
    }

    int mid_val = 0;
    for (int i = 0; i < count; i++) {
        if (freqs[i] < max_val && freqs[i] > mid_val)
            mid_val = freqs[i];
    }

    *out_min = min_val;
    *out_max = max_val;
    *out_mid = (mid_val > 0) ? mid_val : min_val;
}

static void compute_target_locked(int64_t now, struct power_target *out,
                                  int64_t *next_wake_ms) {
    if (s_inter_expiry_ms > 0 && now >= s_inter_expiry_ms)
        s_inter_expiry_ms = 0;
    if (s_launch_expiry_ms > 0 && now >= s_launch_expiry_ms)
        s_launch_expiry_ms = 0;

    bool allow_boost      = s_interactive && !s_low_power;
    bool sustained_active = allow_boost && s_sustained;
    bool inter_active     = allow_boost && (s_inter_expiry_ms > 0);
    bool launch_active    = allow_boost && (s_launch_expiry_ms > 0);

    out->freq     = s_base_freq;
    out->cpus     = s_base_cpus;
    out->stune    = allow_boost ? BASE_INTERACTIVE_STUNE : s_base_stune;
    out->gpu_freq = allow_boost ? s_gpu_base_freq : s_gpu_min_freq;
    out->boosted  = false;
    *next_wake_ms = 0;

    if (sustained_active) {
        out->freq     = s_inter_freq;
        out->cpus     = SUSTAINED_CPUS;
        out->stune    = SUSTAINED_STUNE;
        out->gpu_freq = s_gpu_max_freq;
        out->boosted  = true;
    }

    if (inter_active) {
        if (s_inter_freq > out->freq)
            out->freq = s_inter_freq;
        if (INTERACTION_CPUS > out->cpus)
            out->cpus = INTERACTION_CPUS;
        if (INTERACTION_STUNE > out->stune)
            out->stune = INTERACTION_STUNE;
        if (s_gpu_max_freq > out->gpu_freq)
            out->gpu_freq = s_gpu_max_freq;
        out->boosted  = true;
        *next_wake_ms = s_inter_expiry_ms;
    }

    if (launch_active) {
        if (s_max_freq > out->freq)
            out->freq = s_max_freq;
        if (LAUNCH_CPUS > out->cpus)
            out->cpus = LAUNCH_CPUS;
        if (LAUNCH_STUNE > out->stune)
            out->stune = LAUNCH_STUNE;
        if (s_gpu_max_freq > out->gpu_freq)
            out->gpu_freq = s_gpu_max_freq;
        out->boosted = true;
        if (*next_wake_ms == 0 || s_launch_expiry_ms < *next_wake_ms)
            *next_wake_ms = s_launch_expiry_ms;
    }
}

static void apply_target(const struct power_target *target,
                         struct power_target *applied,
                         bool force,
                         bool *have_applied) {
    char v[16];
    bool raising = target->boosted && (!(*have_applied) || !applied->boosted);
    bool all_ok = true;

    if (raising && (force || target->cpus != applied->cpus)) {
        snprintf(v, sizeof(v), "%d", target->cpus);
        if (sysfs_write(CORE_CTL_MIN_CPUS, v))
            applied->cpus = target->cpus;
        else
            all_ok = false;
    }

    if (force || target->freq != applied->freq) {
        snprintf(v, sizeof(v), "%d", target->freq);
        if (sysfs_write(CPU0_MIN_FREQ, v))
            applied->freq = target->freq;
        else
            all_ok = false;
    }

    if (!raising && (force || target->cpus != applied->cpus)) {
        snprintf(v, sizeof(v), "%d", target->cpus);
        if (sysfs_write(CORE_CTL_MIN_CPUS, v))
            applied->cpus = target->cpus;
        else
            all_ok = false;
    }

    if (force || target->stune != applied->stune) {
        snprintf(v, sizeof(v), "%d", target->stune);
        if (sysfs_write(TOP_APP_STUNE, v))
            applied->stune = target->stune;
        else
            all_ok = false;
    }

    if (target->gpu_freq > 0 && (force || target->gpu_freq != applied->gpu_freq)) {
        snprintf(v, sizeof(v), "%d", target->gpu_freq);
        if (sysfs_write(GPU_MIN_FREQ, v))
            applied->gpu_freq = target->gpu_freq;
        else
            all_ok = false;
    }

    applied->boosted = target->boosted;
    if (all_ok)
        *have_applied = true;
}

static void *boost_thread(void *unused) {
    (void)unused;
    struct power_target applied = {0, 0, 0, 0, false};
    bool have_applied = false;

    pthread_mutex_lock(&s_lock);
    for (;;) {
        if (!s_dirty && s_inter_expiry_ms == 0 && s_launch_expiry_ms == 0) {
            pthread_cond_wait(&s_cond, &s_lock);
            continue;
        }

        int64_t now = now_ms();
        struct power_target target;
        int64_t next_wake_ms = 0;

        compute_target_locked(now, &target, &next_wake_ms);

        bool force = s_force_sync || !have_applied ||
                     (target.boosted != applied.boosted);
        s_dirty = false;
        s_force_sync = false;
        uint32_t gen = s_state_gen;

        bool need_write = force ||
                          target.freq != applied.freq ||
                          target.cpus != applied.cpus ||
                          target.stune != applied.stune ||
                          target.gpu_freq != applied.gpu_freq;

        if (need_write) {
            pthread_mutex_unlock(&s_lock);
            apply_target(&target, &applied, force, &have_applied);
            pthread_mutex_lock(&s_lock);
            if (s_dirty || s_state_gen != gen)
                continue;
            now = now_ms();
            if (next_wake_ms > 0 && now >= next_wake_ms)
                continue;
        }

        if (next_wake_ms <= 0) {
            pthread_cond_wait(&s_cond, &s_lock);
        } else {
            struct timespec ts;
            ms_to_timespec(next_wake_ms, &ts);
            pthread_cond_timedwait(&s_cond, &s_lock, &ts);
        }
    }
    pthread_mutex_unlock(&s_lock);
    return NULL;
}

static void power_init(struct power_module *module) {
    (void)module;

    int v;
    if ((v = sysfs_read_int(CPUINFO_MIN_FREQ)) > 0)
        s_base_freq = v;
    if ((v = sysfs_read_int(CPUINFO_MAX_FREQ)) > 0)
        s_max_freq = v;

    s_inter_freq = INTERACTION_FREQ;
    if (s_inter_freq > s_max_freq)
        s_inter_freq = s_max_freq;
    if (s_inter_freq < s_base_freq)
        s_inter_freq = s_base_freq;

    sysfs_read_gpu_freqs(GPU_AVAIL_FREQS,
                         &s_gpu_min_freq, &s_gpu_base_freq, &s_gpu_max_freq);
    if (s_gpu_max_freq <= 0 && (v = sysfs_read_int(GPU_MAX_FREQ)) > 0)
        s_gpu_max_freq = v;
    if (s_gpu_base_freq <= 0 && (v = sysfs_read_int(GPU_MIN_FREQ)) > 0)
        s_gpu_base_freq = v;
    if (s_gpu_min_freq <= 0)
        s_gpu_min_freq = s_gpu_base_freq;
    if (s_gpu_max_freq <= 0)
        s_gpu_max_freq = s_gpu_base_freq;

    pthread_condattr_t attr;
    pthread_condattr_init(&attr);
    pthread_condattr_setclock(&attr, CLOCK_MONOTONIC);
    pthread_cond_init(&s_cond, &attr);
    pthread_condattr_destroy(&attr);

    int rc = pthread_create(&s_worker, NULL, boost_thread, NULL);
    if (rc == 0) {
        s_worker_started = true;
    } else {
        ALOGE("pthread_create failed: %s", strerror(rc));
    }

    ALOGI("msm8909 power HAL ready (floor=%d inter=%d max=%d base_min_cpus=%d gpu_min=%d gpu_floor=%d gpu_max=%d)",
          s_base_freq, s_inter_freq, s_max_freq, s_base_cpus,
          s_gpu_min_freq, s_gpu_base_freq, s_gpu_max_freq);
}

static void power_set_interactive(struct power_module *module, int on) {
    (void)module;
    if (!s_worker_started)
        return;

    pthread_mutex_lock(&s_lock);
    if (!on) {
        s_interactive      = false;
        s_inter_expiry_ms  = 0;
        s_launch_expiry_ms = 0;
        s_force_sync       = true;
        s_dirty            = true;
        s_state_gen++;
        pthread_cond_signal(&s_cond);
        pthread_mutex_unlock(&s_lock);
        return;
    }

    s_interactive = true;
    if (!s_low_power) {
        int64_t expiry = now_ms() + INTERACTION_MS;
        if (expiry > s_inter_expiry_ms)
            s_inter_expiry_ms = expiry;
    }
    s_force_sync = true;
    s_dirty      = true;
    s_state_gen++;
    pthread_cond_signal(&s_cond);
    pthread_mutex_unlock(&s_lock);
}

static void power_hint(struct power_module *module, power_hint_t hint, void *data) {
    (void)module;
    if (!s_worker_started)
        return;

    switch (hint) {
    case POWER_HINT_INTERACTION: {
        int duration = (data != NULL) ? *((int *)data) : 0;
        if (duration < INTERACTION_MS)
            duration = INTERACTION_MS;
        else if (duration > INTERACTION_MAX_MS)
            duration = INTERACTION_MAX_MS;

        pthread_mutex_lock(&s_lock);
        if (s_interactive && !s_low_power) {
            int64_t expiry = now_ms() + duration;
            if (expiry > s_inter_expiry_ms) {
                s_inter_expiry_ms = expiry;
                s_dirty = true;
                s_state_gen++;
                pthread_cond_signal(&s_cond);
            }
        }
        pthread_mutex_unlock(&s_lock);
        break;
    }
    case POWER_HINT_LAUNCH: {
        bool on = (data != NULL) && (*((int *)data) != 0);
        pthread_mutex_lock(&s_lock);
        if (on) {
            if (s_interactive && !s_low_power) {
                int64_t expiry = now_ms() + LAUNCH_MS;
                if (expiry > s_launch_expiry_ms) {
                    s_launch_expiry_ms = expiry;
                    s_dirty = true;
                    s_state_gen++;
                    pthread_cond_signal(&s_cond);
                }
            }
        } else if (s_launch_expiry_ms > 0) {
            s_launch_expiry_ms = 0;
            s_dirty = true;
            s_state_gen++;
            pthread_cond_signal(&s_cond);
        }
        pthread_mutex_unlock(&s_lock);
        break;
    }
    case POWER_HINT_SUSTAINED_PERFORMANCE: {
        bool enable = (data != NULL) && (*((int *)data) != 0);
        pthread_mutex_lock(&s_lock);
        if (enable != s_sustained) {
            s_sustained  = enable;
            s_force_sync = true;
            s_dirty      = true;
            s_state_gen++;
            pthread_cond_signal(&s_cond);
        }
        pthread_mutex_unlock(&s_lock);
        break;
    }
    case POWER_HINT_LOW_POWER: {
        bool enable = (data != NULL) && (*((int *)data) != 0);
        pthread_mutex_lock(&s_lock);
        if (enable != s_low_power) {
            s_low_power = enable;
            if (enable) {
                s_inter_expiry_ms  = 0;
                s_launch_expiry_ms = 0;
            }
            s_force_sync = true;
            s_dirty      = true;
            s_state_gen++;
            pthread_cond_signal(&s_cond);
        }
        pthread_mutex_unlock(&s_lock);
        break;
    }
    default:
        break;
    }
}

static void power_set_feature(struct power_module *module, feature_t feature, int state) {
    (void)module;

    switch (feature) {
    case POWER_FEATURE_DOUBLE_TAP_TO_WAKE:
        sysfs_write(tap_to_wake_node(), state ? "1" : "0");
        break;
    default:
        break;
    }
}

static struct hw_module_methods_t power_module_methods = {
    .open = NULL,
};

struct power_module HAL_MODULE_INFO_SYM = {
    .common = {
        .tag = HARDWARE_MODULE_TAG,
        .module_api_version = POWER_MODULE_API_VERSION_0_3,
        .hal_api_version = HARDWARE_HAL_API_VERSION,
        .id = POWER_HARDWARE_MODULE_ID,
        .name = "Snapdragon 210 Power HAL",
        .author = "The LineageOS Project",
        .methods = &power_module_methods,
    },
    .init = power_init,
    .setInteractive = power_set_interactive,
    .powerHint = power_hint,
    .setFeature = power_set_feature,
};
