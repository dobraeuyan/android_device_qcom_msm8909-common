#define LOG_TAG "android.hardware.vibrator@1.3-service.msm8909"

#include "Vibrator.h"

#include <android-base/file.h>
#include <android-base/logging.h>

#include <chrono>
#include <cmath>
#include <string>
#include <unistd.h>

namespace android {
namespace hardware {
namespace vibrator {
namespace V1_3 {
namespace implementation {

static constexpr const char* kLedsDurationPath = "/sys/class/leds/vibrator/duration";
static constexpr const char* kLedsActivatePath = "/sys/class/leds/vibrator/activate";
static constexpr const char* kTimedEnablePath = "/sys/class/timed_output/vibrator/enable";

static constexpr uint32_t kDoubleClickGapMs = 80;

static bool writeInt(const char* path, uint32_t value) {
    return android::base::WriteStringToFile(std::to_string(value), path);
}

static bool strengthScale(EffectStrength strength, float* outScale) {
    switch (strength) {
        case EffectStrength::LIGHT:
            *outScale = 0.70f;
            return true;
        case EffectStrength::MEDIUM:
            *outScale = 1.00f;
            return true;
        case EffectStrength::STRONG:
            *outScale = 1.35f;
            return true;
        default:
            return false;
    }
}

static uint32_t scaleDuration(uint32_t baseMs, float scale) {
    uint32_t scaled = static_cast<uint32_t>(std::lround(baseMs * scale));
    return scaled < 10 ? 10 : scaled;
}

Vibrator::Vibrator()
    : mUseLeds(access(kLedsActivatePath, F_OK) == 0),
      mStopWorker(false),
      mPendingSecond(false),
      mDelayMs(0),
      mSecondPulseMs(0),
      mSeq(0),
      mWorker(&Vibrator::workerLoop, this) {}

Vibrator::~Vibrator() {
    {
        std::lock_guard<std::mutex> lock(mLock);
        mStopWorker = true;
        mPendingSecond = false;
        ++mSeq;
    }
    mCv.notify_all();
    if (mWorker.joinable()) {
        mWorker.join();
    }
}

Status Vibrator::writeOnLocked(uint32_t timeoutMs) {
    if (mUseLeds) {
        if (!writeInt(kLedsDurationPath, timeoutMs) ||
            !writeInt(kLedsActivatePath, 1)) {
            return Status::UNKNOWN_ERROR;
        }
        return Status::OK;
    }
    return writeInt(kTimedEnablePath, timeoutMs) ? Status::OK : Status::UNKNOWN_ERROR;
}

Status Vibrator::writeOffLocked() {
    if (mUseLeds) {
        return writeInt(kLedsActivatePath, 0) ? Status::OK : Status::UNKNOWN_ERROR;
    }
    return writeInt(kTimedEnablePath, 0) ? Status::OK : Status::UNKNOWN_ERROR;
}

void Vibrator::workerLoop() {
    std::unique_lock<std::mutex> lock(mLock);
    while (!mStopWorker) {
        mCv.wait(lock, [this]() { return mStopWorker || mPendingSecond; });
        if (mStopWorker) {
            break;
        }
        uint64_t seq = mSeq;
        uint32_t delayMs = mDelayMs;
        uint32_t pulseMs = mSecondPulseMs;
        mPendingSecond = false;

        bool interrupted = mCv.wait_for(
            lock, std::chrono::milliseconds(delayMs),
            [this, seq]() { return mStopWorker || mSeq != seq; });
        if (!interrupted && !mStopWorker && mSeq == seq) {
            writeOnLocked(pulseMs);
        }
    }
}

Return<Status> Vibrator::on(uint32_t timeoutMs) {
    std::lock_guard<std::mutex> lock(mLock);
    ++mSeq;
    mPendingSecond = false;
    mCv.notify_all();
    return writeOnLocked(timeoutMs);
}

Return<Status> Vibrator::off() {
    std::lock_guard<std::mutex> lock(mLock);
    ++mSeq;
    mPendingSecond = false;
    mCv.notify_all();
    return writeOffLocked();
}

Return<bool> Vibrator::supportsAmplitudeControl() {
    return false;
}

Return<Status> Vibrator::setAmplitude(uint8_t) {
    return Status::UNSUPPORTED_OPERATION;
}

Return<bool> Vibrator::supportsExternalControl() {
    return false;
}

Return<Status> Vibrator::setExternalControl(bool) {
    return Status::UNSUPPORTED_OPERATION;
}

void Vibrator::performEffect(V1_3::Effect effect, EffectStrength strength,
                             const std::function<void(Status, uint32_t)>& cb) {
    float scale = 1.0f;
    if (!strengthScale(strength, &scale)) {
        cb(Status::UNSUPPORTED_OPERATION, 0);
        return;
    }

    if (effect == V1_3::Effect::DOUBLE_CLICK) {
        uint32_t pulseMs = scaleDuration(24, scale);
        uint32_t totalMs = pulseMs * 2 + kDoubleClickGapMs;
        Status st;
        {
            std::lock_guard<std::mutex> lock(mLock);
            ++mSeq;
            st = writeOnLocked(pulseMs);
            if (st == Status::OK) {
                mDelayMs = pulseMs + kDoubleClickGapMs;
                mSecondPulseMs = pulseMs;
                mPendingSecond = true;
            } else {
                mPendingSecond = false;
            }
        }
        mCv.notify_all();
        cb(st, st == Status::OK ? totalMs : 0);
        return;
    }

    uint32_t baseMs = 0;
    switch (effect) {
        case V1_3::Effect::CLICK:
            baseMs = 26;
            break;
        case V1_3::Effect::TICK:
            baseMs = 18;
            break;
        case V1_3::Effect::TEXTURE_TICK:
            baseMs = 15;
            break;
        case V1_3::Effect::POP:
            baseMs = 22;
            break;
        case V1_3::Effect::THUD:
            baseMs = 34;
            break;
        case V1_3::Effect::HEAVY_CLICK:
            baseMs = 40;
            break;
        default:
            cb(Status::UNSUPPORTED_OPERATION, 0);
            return;
    }

    uint32_t durationMs = scaleDuration(baseMs, scale);
    Status st = on(durationMs);
    cb(st, st == Status::OK ? durationMs : 0);
}

Return<void> Vibrator::perform(V1_0::Effect effect, EffectStrength strength,
                               perform_cb _hidl_cb) {
    performEffect(static_cast<V1_3::Effect>(effect), strength, _hidl_cb);
    return Void();
}

Return<void> Vibrator::perform_1_1(V1_1::Effect_1_1 effect, EffectStrength strength,
                                   perform_1_1_cb _hidl_cb) {
    performEffect(static_cast<V1_3::Effect>(effect), strength, _hidl_cb);
    return Void();
}

Return<void> Vibrator::perform_1_2(V1_2::Effect effect, EffectStrength strength,
                                   perform_1_2_cb _hidl_cb) {
    performEffect(static_cast<V1_3::Effect>(effect), strength, _hidl_cb);
    return Void();
}

Return<void> Vibrator::perform_1_3(V1_3::Effect effect, EffectStrength strength,
                                   perform_1_3_cb _hidl_cb) {
    performEffect(effect, strength, _hidl_cb);
    return Void();
}

}
}
}
}
}
