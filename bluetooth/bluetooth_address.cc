//
// Copyright 2016 The Android Open Source Project
//
// Licensed under the Apache License, Version 2.0 (the "License");
// you may not use this file except in compliance with the License.
// You may obtain a copy of the License at
//
// http://www.apache.org/licenses/LICENSE-2.0
//
// Unless required by applicable law or agreed to in writing, software
// distributed under the License is distributed on an "AS IS" BASIS,
// WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
// See the License for the specific language governing permissions and
// limitations under the License.

#include "bluetooth_address.h"

#include <cutils/properties.h>
#include <errno.h>
#include <fcntl.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <unistd.h>
#include <utils/Log.h>

namespace android {
namespace hardware {
namespace bluetooth {
namespace V1_0 {
namespace implementation {

void BluetoothAddress::bytes_to_string(const uint8_t* addr, char* addr_str) {
  sprintf(addr_str, "%02x:%02x:%02x:%02x:%02x:%02x", addr[0], addr[1], addr[2],
          addr[3], addr[4], addr[5]);
}

bool BluetoothAddress::string_to_bytes(const char* addr_str, uint8_t* addr) {
  if (addr_str == NULL) return false;
  if (strnlen(addr_str, kStringLength) != kStringLength) return false;
  unsigned char trailing_char = '\0';

  return (sscanf(addr_str, "%02hhx:%02hhx:%02hhx:%02hhx:%02hhx:%02hhx%1c",
                 &addr[0], &addr[1], &addr[2], &addr[3], &addr[4], &addr[5],
                 &trailing_char) == kBytes);
}

static bool get_address_from_nv(uint8_t* addr) {
  static const char* const kNvPaths[] = {
      "/mnt/vendor/persist/bluetooth/.bt_nv.bin",
      "/mnt/vendor/persist/.bt_nv.bin",
  };
  int fd = -1;
  for (const char* path : kNvPaths) {
    fd = open(path, O_RDONLY);
    if (fd != -1) break;
  }
  if (fd == -1) return false;

  uint8_t nv[9] = {0};
  int n = read(fd, nv, sizeof(nv));
  close(fd);
  if (n != static_cast<int>(sizeof(nv))) return false;
  if (nv[0] != 0x01 || (nv[1] != 0x01 && nv[1] != 0x00) || nv[2] != 0x06)
    return false;

  for (size_t i = 0; i < BluetoothAddress::kBytes; i++) addr[i] = nv[8 - i];

  const uint8_t zero_bdaddr[BluetoothAddress::kBytes] = {0, 0, 0, 0, 0, 0};
  if (memcmp(addr, zero_bdaddr, BluetoothAddress::kBytes) == 0) return false;

  static char device[PROPERTY_VALUE_MAX] = {0};
  static bool device_loaded = false;

  if (!device_loaded) {
    property_get("ro.product.device", device, "");
    device_loaded = true;
  }

  if (strncmp(device, "a16", 3) == 0) {
    if (addr[0] == 0 && addr[1] == 0 && addr[2] == 0) {
      ALOGW("%s: NV blob has a null OUI (%02x:%02x:%02x:%02x:%02x:%02x) - "
            "treating it as unprogrammed for a16", __func__, addr[0], addr[1], addr[2],
            addr[3], addr[4], addr[5]);
      return false;
    }
  }
  return true;
}

static bool get_soc_serial(uint32_t* serial_out) {
  int fd = open("/sys/devices/soc0/serial_number", O_RDONLY);
  if (fd == -1) {
    return false;
  }
  char buf[32] = {0};
  ssize_t n = read(fd, buf, sizeof(buf) - 1);
  close(fd);
  if (n <= 0) {
    return false;
  }
  buf[n] = '\0';
  char* endptr = nullptr;
  unsigned long val = strtoul(buf, &endptr, 10);
  if (val == 0 || val > 0xFFFFFFFFUL) {
    return false;
  }
  *serial_out = static_cast<uint32_t>(val);
  return true;
}

static bool write_address_to_nv(const uint8_t* addr) {
  static const char* const kNvWritePaths[] = {
      "/mnt/vendor/persist/bluetooth/.bt_nv.bin",
      "/mnt/vendor/persist/.bt_nv.bin",
  };
  uint8_t nv[9];
  nv[0] = 0x01;
  nv[1] = 0x00;
  nv[2] = 0x06;
  for (size_t i = 0; i < BluetoothAddress::kBytes; i++) {
    nv[8 - i] = addr[i];
  }
  for (const char* path : kNvWritePaths) {
    int fd = open(path, O_WRONLY | O_CREAT | O_TRUNC, 0660);
    if (fd != -1) {
      ssize_t written = write(fd, nv, sizeof(nv));
      close(fd);
      if (written == sizeof(nv)) {
        ALOGI("%s: Successfully persisted BD_ADDR to %s", __func__, path);
        return true;
      }
    }
  }
  return false;
}

static uint32_t crc32_ieee(const uint8_t* data, size_t len) {
  uint32_t crc = 0xFFFFFFFFU;
  for (size_t i = 0; i < len; i++) {
    crc ^= data[i];
    for (int b = 0; b < 8; b++) {
      crc = (crc >> 1) ^ ((crc & 1U) ? 0xEDB88320U : 0U);
    }
  }
  return ~crc;
}

static void get_brand_oui(uint8_t oui[3]) {
  char mfg[PROPERTY_VALUE_MAX] = {0};
  if (property_get("ro.product.vendor.manufacturer", mfg, "") <= 0) {
    property_get("ro.product.manufacturer", mfg, "");
  }
  if (strncasecmp(mfg, "lenovo", 6) == 0) {
    oui[0] = 0x94;
    oui[1] = 0xbe;
    oui[2] = 0x46;
  } else if (strncasecmp(mfg, "htc", 3) == 0) {
    oui[0] = 0xac;
    oui[1] = 0x37;
    oui[2] = 0x43;
  } else {
    oui[0] = 0x02;
    oui[1] = 0x89;
    oui[2] = 0x09;
  }
}

bool BluetoothAddress::get_local_address(uint8_t* local_addr) {
  char property[PROPERTY_VALUE_MAX] = {0};

  if (get_address_from_nv(local_addr)) {
    ALOGI("%s: Got factory BDA from NV blob", __func__);
    return true;
  }

  if (property_get(PROPERTY_BT_BDADDR_PATH, property, NULL)) {
    ALOGD("%s: Trying %s", __func__, property);

    int addr_fd = open(property, O_RDONLY);
    if (addr_fd != -1) {
      char address[kStringLength + 1] = {0};
      int bytes_read = read(addr_fd, address, kStringLength);
      if (bytes_read == -1) {
        ALOGE("%s: Error reading address from %s: %s", __func__, property,
              strerror(errno));
      }
      close(addr_fd);

      address[kStringLength] = '\0';

      const uint8_t zero_bdaddr[kBytes] = {0, 0, 0, 0, 0, 0};
      if ((string_to_bytes(address, local_addr)) &&
          (memcmp(local_addr, zero_bdaddr, kBytes) != 0)) {
        ALOGD("%s: Got Factory BDA %s", __func__, address);
        return true;
      } else {
        ALOGE("%s: Got Invalid BDA '%s' from %s", __func__, address, property);
      }
    }
  }

  if (property_get(FACTORY_BDADDR_PROPERTY, property, NULL) &&
      string_to_bytes(property, local_addr)) {
    return true;
  }

  if (property_get(PERSIST_BDADDR_PROPERTY, property, NULL) &&
      string_to_bytes(property, local_addr)) {
    return true;
  }

  uint32_t soc_serial = 0;
  if (get_soc_serial(&soc_serial)) {
    uint8_t oui[3];
    uint8_t seed[6] = {
        'B',
        'T',
        static_cast<uint8_t>(soc_serial & 0xFF),
        static_cast<uint8_t>((soc_serial >> 8) & 0xFF),
        static_cast<uint8_t>((soc_serial >> 16) & 0xFF),
        static_cast<uint8_t>((soc_serial >> 24) & 0xFF),
    };
    uint32_t hash = crc32_ieee(seed, sizeof(seed));
    get_brand_oui(oui);
    local_addr[0] = oui[0];
    local_addr[1] = oui[1];
    local_addr[2] = oui[2];
    local_addr[3] = (hash >> 16) & 0xFF;
    local_addr[4] = (hash >> 8) & 0xFF;
    local_addr[5] = hash & 0xFF;
    ALOGI("%s: Autogenerated deterministic BD_ADDR from SoC serial %u: "
          "%02x:%02x:%02x:%02x:%02x:%02x",
          __func__, soc_serial, local_addr[0], local_addr[1], local_addr[2],
          local_addr[3], local_addr[4], local_addr[5]);
  } else {
    arc4random_buf(local_addr, kBytes);
    local_addr[0] &= 0xFE;
    local_addr[0] |= 0x02;
    ALOGW("%s: SoC serial unavailable; generated random IEEE LAA BD_ADDR: "
          "%02x:%02x:%02x:%02x:%02x:%02x",
          __func__, local_addr[0], local_addr[1], local_addr[2],
          local_addr[3], local_addr[4], local_addr[5]);
  }

  char addr_str[kStringLength + 1] = {0};
  bytes_to_string(local_addr, addr_str);

  write_address_to_nv(local_addr);
  property_set(PERSIST_BDADDR_PROPERTY, addr_str);

  return true;
}

}
}
}
}
}
