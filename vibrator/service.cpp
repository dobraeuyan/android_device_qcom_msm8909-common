#define LOG_TAG "android.hardware.vibrator@1.3-service.msm8909"

#include <android-base/logging.h>
#include <hidl/HidlTransportSupport.h>

#include "Vibrator.h"

using ::android::OK;
using ::android::status_t;
using ::android::hardware::configureRpcThreadpool;
using ::android::hardware::joinRpcThreadpool;
using ::android::hardware::vibrator::V1_3::IVibrator;
using ::android::hardware::vibrator::V1_3::implementation::Vibrator;

int main() {
    android::sp<IVibrator> service = new Vibrator();
    if (service == nullptr) {
        LOG(ERROR) << "Failed to create Vibrator HAL instance";
        return 1;
    }

    configureRpcThreadpool(1, true);

    status_t status = service->registerAsService();
    if (status != OK) {
        LOG(ERROR) << "Failed to register Vibrator HAL: " << status;
        return 1;
    }

    joinRpcThreadpool();
    return 1;
}
