#ifndef ANDROID_HARDWARE_VIBRATOR_V1_3_VIBRATOR_H
#define ANDROID_HARDWARE_VIBRATOR_V1_3_VIBRATOR_H

#include <android/hardware/vibrator/1.3/IVibrator.h>
#include <hidl/Status.h>

#include <condition_variable>
#include <cstdint>
#include <mutex>
#include <thread>

namespace android {
namespace hardware {
namespace vibrator {
namespace V1_3 {
namespace implementation {

using ::android::hardware::Return;
using ::android::hardware::Void;
using ::android::hardware::vibrator::V1_0::EffectStrength;
using ::android::hardware::vibrator::V1_0::Status;

class Vibrator : public IVibrator {
public:
    Vibrator();
    ~Vibrator() override;

    Return<Status> on(uint32_t timeoutMs) override;
    Return<Status> off() override;
    Return<bool> supportsAmplitudeControl() override;
    Return<Status> setAmplitude(uint8_t amplitude) override;
    Return<void> perform(V1_0::Effect effect, EffectStrength strength,
                         perform_cb _hidl_cb) override;
    Return<void> perform_1_1(V1_1::Effect_1_1 effect, EffectStrength strength,
                             perform_1_1_cb _hidl_cb) override;
    Return<void> perform_1_2(V1_2::Effect effect, EffectStrength strength,
                             perform_1_2_cb _hidl_cb) override;
    Return<bool> supportsExternalControl() override;
    Return<Status> setExternalControl(bool enabled) override;
    Return<void> perform_1_3(V1_3::Effect effect, EffectStrength strength,
                             perform_1_3_cb _hidl_cb) override;

private:
    Status writeOnLocked(uint32_t timeoutMs);
    Status writeOffLocked();
    void performEffect(V1_3::Effect effect, EffectStrength strength,
                       const std::function<void(Status, uint32_t)>& cb);
    void workerLoop();

    bool mUseLeds;
    std::mutex mLock;
    std::condition_variable mCv;
    bool mStopWorker;
    bool mPendingSecond;
    uint32_t mDelayMs;
    uint32_t mSecondPulseMs;
    uint64_t mSeq;
    std::thread mWorker;
};

}
}
}
}
}

#endif
