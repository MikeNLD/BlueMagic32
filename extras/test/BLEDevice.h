// Stores the commands of the library instead of sending them to a camera
#ifndef TEST_BLE_DEVICE_H
#define TEST_BLE_DEVICE_H

#include <vector>

#include "Arduino.h"

class BLERemoteCharacteristic {
public:
  bool canWriteNoResponse() {
    return false;
  }
  bool writeValue(uint8_t *data, size_t length, bool response) {
    sent.assign(data, data + length);
    return true;
  }

  std::vector<uint8_t> sent;
};

#endif
