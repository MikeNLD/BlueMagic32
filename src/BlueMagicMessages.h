#ifndef BlueMagicMessages_h

#define BlueMagicMessages_h

#include "Arduino.h"

// Reads the messages of the camera and stores their values in BlueMagicState
class BlueMagicMessages {
public:
  static void readStatus(const uint8_t *pData, size_t length);
  static void readTimecode(const uint8_t *pData, size_t length);
  static void readSettings(const uint8_t *pData, size_t length);
};

#endif
