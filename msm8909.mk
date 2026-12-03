DEVICE_PATH := device/qcom/msm8909-common

DEVICE_PACKAGE_OVERLAYS += $(DEVICE_PATH)/overlay

PRODUCT_AAPT_CONFIG := normal large xlarge mdpi hdpi xhdpi

PRODUCT_ART_TARGET_INCLUDE_DEBUG_BUILD := false
PRODUCT_DEX_PREOPT_BOOT_IMAGE_PROFILE_LOCATION := frameworks/base/config/boot-image-profile.txt
PRODUCT_MINIMIZE_JAVA_DEBUG_INFO := true
PRODUCT_USE_PROFILE_FOR_BOOT_IMAGE := true

PRODUCT_DEXPREOPT_SPEED_APPS += \
    Contacts \
    DeskClock \
    Dialer \
    DocumentsUI \
    Eleven \
    Etar \
    ExactCalculator \
    ExtServices \
    Gallery2 \
    LatinIME \
    LineageParts \
    LineageSettingsProvider \
    MediaProvider \
    PackageInstaller \
    PermissionController \
    Settings \
    Snap \
    TeleService \
    messaging \
    webview

PRODUCT_PROPERTY_OVERRIDES += \
    dalvik.vm.dex2oat-Xmx=256m \
    ro.logd.size=64K \
    ro.statsd.enable=false

PRODUCT_PACKAGES += \
    InProcessNetworkStack \
    RemovePackages

PRODUCT_PACKAGES += \
    vendor.qti.hardware.alarm@1.0-impl \
    vendor.qti.hardware.alarm@1.0-service

PRODUCT_PACKAGES += \
    android.hardware.audio@2.0-service \
    android.hardware.audio@4.0-impl \
    android.hardware.audio.effect@4.0-impl \
    audio.primary.msm8909 \
    audio.a2dp.default \
    audio.r_submix.default \
    audio.usb.default \
    libqcomvisualizer \
    libqcompostprocbundle \
    libqcomvoiceprocessing \
    libaudioroute \
    libaudio-resampler \
    tinymix \
    tinyplay

PRODUCT_COPY_FILES += \
    $(DEVICE_PATH)/configs/audio_effects.xml:$(TARGET_COPY_OUT_VENDOR)/etc/audio_effects.xml \
    $(DEVICE_PATH)/configs/audio_output_policy.conf:$(TARGET_COPY_OUT_VENDOR)/etc/audio_output_policy.conf

PRODUCT_PACKAGES += \
    android.hardware.camera.provider@2.4-impl \
    android.hardware.camera.provider@2.4-service \
    libxml2 \
    Snap

PRODUCT_PACKAGES += \
    android.hardware.configstore@1.1-service

PRODUCT_PACKAGES += \
    android.hardware.bluetooth@1.0-service.msm8909 \
    libbt-vendor

PRODUCT_PACKAGES += \
    android.hardware.graphics.allocator@2.0-impl \
    android.hardware.graphics.allocator@2.0-service \
    android.hardware.graphics.composer@2.1-impl \
    android.hardware.graphics.composer@2.1-service \
    android.hardware.graphics.mapper@2.0-impl \
    android.hardware.renderscript@1.0-impl \
    gralloc.msm8909 \
    hwcomposer.msm8909 \
    libgenlock \
    libtinyxml

TARGET_HAS_FM_RADIO ?= true

ifeq ($(TARGET_HAS_FM_RADIO),true)
PRODUCT_PACKAGES += \
    FMRadio \
    libfmjni \
    vendor.qti.hardware.fm@1.0
endif

TARGET_HAS_NFC ?= false

ifneq ($(TARGET_HAS_NFC),true)
PRODUCT_COPY_FILES += \
    $(DEVICE_PATH)/permissions/android.software.nfc.beam.unavailable.xml:$(TARGET_COPY_OUT_VENDOR)/etc/permissions/android.software.nfc.beam.unavailable.xml
endif

PRODUCT_PACKAGES += \
    android.hardware.gatekeeper@1.0-service

PRODUCT_PACKAGES += \
    android.hardware.gnss@1.0-service \
    libizatapi_shim \
    libperipheral_client \
    libslim_shim \
    libwpa_client

PRODUCT_PACKAGES += \
    android.hardware.health@2.0-service \
    android.hardware.health@2.0-impl \
    android.hardware.health@2.0-impl.recovery \
    charger_res_images

PRODUCT_PACKAGES += \
    android.hardware.light@2.0-impl \
    android.hardware.light@2.0-service \
    lights.msm8909

PRODUCT_PACKAGES += \
    android.hardware.thermal@2.0-service.msm8909 \
    libthermalclient

PRODUCT_PACKAGES += \
    vendor.lineage.livedisplay@2.0-service-msm8909

PRODUCT_PACKAGES += \
    android.hardware.cas@1.0 \
    android.hardware.cas@1.1-service-lazy \
    android.hardware.drm@1.0-impl \
    android.hardware.drm@1.0-service-lazy \
    android.hardware.drm@1.2-service-lazy.clearkey \
    android.hardware.drm@1.2-service.widevine \
    android.hardware.media.omx@1.0-service \
    libwvbs \
    libc2dcolorconvert \
    libOmxAacEnc \
    libOmxAmrEnc \
    libOmxCore \
    libOmxEvrcEnc \
    libOmxQcelp13Enc \
    libOmxVdec \
    libOmxVenc \
    libstagefrighthw

PRODUCT_COPY_FILES += \
    frameworks/av/media/libstagefright/data/media_codecs_google_audio.xml:$(TARGET_COPY_OUT_VENDOR)/etc/media_codecs_google_audio.xml \
    frameworks/av/media/libstagefright/data/media_codecs_google_telephony.xml:$(TARGET_COPY_OUT_VENDOR)/etc/media_codecs_google_telephony.xml \
    frameworks/av/media/libstagefright/data/media_codecs_google_video.xml:$(TARGET_COPY_OUT_VENDOR)/etc/media_codecs_google_video.xml \
    frameworks/av/media/libstagefright/data/media_codecs_google_video_le.xml:$(TARGET_COPY_OUT_VENDOR)/etc/media_codecs_google_video_le.xml

PRODUCT_PACKAGES += \
    android.hardware.memtrack@1.0-impl \
    android.hardware.memtrack@1.0-service \
    memtrack.msm8909

PRODUCT_PACKAGES += \
    android.hardware.power@1.0-impl \
    android.hardware.power@1.0-service \
    power.qcom

PRODUCT_PACKAGES += \
    init.bt_bdaddr.sh \
    init.msm.usb.configfs.rc \
    init.qcom.post_boot.sh \
    init.qcom.rc \
    init.qcom.usb.rc \
    init.qcom.usb.sh \
    init.recovery.qcom.rc \
    ueventd.rc

PRODUCT_PACKAGES += \
    android.hardware.sensors@1.0-impl \
    android.hardware.sensors@1.0-service

$(call inherit-product-if-exists, build/make/target/product/product_launched_with_o_mr1.mk)

PRODUCT_PACKAGES += \
    timekeep \
    TimeKeep

PRODUCT_PACKAGES += \
    vendor.lineage.trust@1.0-service

PRODUCT_PACKAGES += \
    android.hardware.usb@1.0 \
    android.hardware.usb@1.0-service.basic

PRODUCT_PACKAGES += \
    android.hardware.vibrator@1.3-service.msm8909

PRODUCT_PACKAGES += \
    android.hardware.wifi@1.0-service \
    android.hardware.wifi@1.1 \
    android.hardware.wifi.supplicant@1.0 \
    hostapd \
    libcurl \
    libkeystore-wifi-hidl \
    libkeystore-engine-wifi-hidl \
    wpa_supplicant \
    wpa_supplicant.conf

PRODUCT_PACKAGES += \
    WfdProvider

$(call inherit-product, vendor/qcom/msm8909-common/msm8909-vendor.mk)
