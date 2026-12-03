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

#define LOG_TAG "vendor.lineage.livedisplay@2.0-service-msm8909"

#include <android-base/logging.h>
#include <hidl/HidlTransportSupport.h>
#include <livedisplay/sysfs/DisplayColorCalibration.h>
#include <livedisplay/sysfs/SimpleMode.h>

#include "PictureAdjustment.h"

using ::android::OK;
using ::android::sp;
using ::android::status_t;
using ::android::hardware::configureRpcThreadpool;
using ::android::hardware::joinRpcThreadpool;

using ::device::qcom::msm8909::livedisplay::PictureAdjustment;
using ::vendor::lineage::livedisplay::V2_0::sysfs::DisplayColorCalibration;
using ::vendor::lineage::livedisplay::V2_0::sysfs::ReadingEnhancement;

static status_t registerServices() {
    status_t status = OK;

    if (DisplayColorCalibration::isSupported()) {
        sp<DisplayColorCalibration> dcc = new DisplayColorCalibration();
        status = dcc->registerAsService();
        if (status != OK) {
            LOG(ERROR) << "Could not register IDisplayColorCalibration (" << status << ")";
            return status;
        }
    }

    if (ReadingEnhancement::isSupported()) {
        sp<ReadingEnhancement> re = new ReadingEnhancement();
        status = re->registerAsService();
        if (status != OK) {
            LOG(ERROR) << "Could not register IReadingEnhancement (" << status << ")";
            return status;
        }
    }

    if (PictureAdjustment::isSupported()) {
        sp<PictureAdjustment> pa = new PictureAdjustment();
        status = pa->registerAsService();
        if (status != OK) {
            LOG(ERROR) << "Could not register IPictureAdjustment (" << status << ")";
            return status;
        }
    }

    return OK;
}

int main() {
    LOG(DEBUG) << "LiveDisplay HAL service is starting.";

    configureRpcThreadpool(1, true);

    if (registerServices() == OK) {
        LOG(DEBUG) << "LiveDisplay HAL service is ready.";
        joinRpcThreadpool();
    } else {
        LOG(ERROR) << "Could not register LiveDisplay HAL services.";
    }

    LOG(ERROR) << "LiveDisplay HAL service is shutting down.";
    return 1;
}
