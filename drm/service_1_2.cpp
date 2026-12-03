/*
 * Copyright (C) 2026 The LineageOS Project
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *      http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */

#define LOG_TAG "android.hardware.drm@1.2-service.widevine"

#include "WvDrmFactoryProxy.h"

#include <android/hardware/drm/1.0/IDrmFactory.h>

#include <android-base/logging.h>
#include <hidl/HidlLazyUtils.h>
#include <hidl/HidlTransportSupport.h>
#include <utils/Errors.h>

using ::android::OK;
using ::android::sp;
using ::android::hardware::LazyServiceRegistrar;
using ::android::hardware::configureRpcThreadpool;
using ::android::hardware::joinRpcThreadpool;

using ::android::hardware::drm::widevine::WvDrmFactoryProxy;

typedef ::android::hardware::drm::V1_0::IDrmFactory IDrmFactory_V1_0;

int main(int , char** ) {
    sp<IDrmFactory_V1_0> delegate = IDrmFactory_V1_0::getService("widevine");
    if (delegate == nullptr) {
        LOG(FATAL) << "Failed to get @1.0::IDrmFactory/widevine delegate; "
                   << "the proprietary @1.0-service.widevine must be running";
        return 1;
    }

    sp<WvDrmFactoryProxy> factory = new WvDrmFactoryProxy(delegate);

    configureRpcThreadpool(8, true );

    LazyServiceRegistrar serviceRegistrar;
    if (serviceRegistrar.registerService(factory, "widevine") != OK) {
        LOG(FATAL) << "Failed to register @1.2::IDrmFactory/widevine";
        return 1;
    }

    joinRpcThreadpool();
    return 1;
}
