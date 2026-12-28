#include "BlueMagicMessages.h"

#include "BlueMagicState.h"

void BlueMagicMessages::readStatus(const uint8_t *pData, size_t length) {
  BlueMagicState::getInstance()->announceMessage(BlueMagicMessage::STATUS, pData, length);
  if (length < 1) {
    return;
  }
  BlueMagicState *blu = BlueMagicState::getInstance();
  blu->statusNotify(true, pData, length);
  blu->setCameraStatus(pData[0]);
}

void BlueMagicMessages::readTimecode(const uint8_t *pData, size_t length) {
  BlueMagicState::getInstance()->announceMessage(BlueMagicMessage::TIMECODE, pData, length);
  if (length < 12) {
    return;
  }
  BlueMagicState *blu = BlueMagicState::getInstance();
  blu->timecodeNotify(true, pData, length);
  // timecode
  uint8_t H, M, S, f;
  H = (pData[11] / 16 * 10) + (pData[11] % 16);
  M = (pData[10] / 16 * 10) + (pData[10] % 16);
  S = (pData[9] / 16 * 10) + (pData[9] % 16);
  f = (pData[8] / 16 * 10) + (pData[8] % 16);
  blu->setTimecode(H, M, S, f);
}

void BlueMagicMessages::readSettings(const uint8_t *pData, size_t length) {
  BlueMagicState::getInstance()->announceMessage(BlueMagicMessage::SETTINGS, pData, length);
  BlueMagicState *blu = BlueMagicState::getInstance();
  blu->settingsNotify(true, pData, length);
  bool changed = false;

  if (length < 8 || pData[0] != 255) {
    return;
  }

  // lens distance (text, empty when the lens does not report it)
  if (pData[4] == 12 && pData[5] == 12 && pData[6] == 5) {
    blu->setLensDistance(&pData[8], length - 8);
    blu->setChanged(true);
    return;
  }

  if (length < 9) {
    return;
  }

  // transport mode, followed by the speed, flags and one byte per storage slot
  if (pData[4] == 10 && pData[5] == 1) {
    changed = true;
    int8_t transportMode = pData[8];
    blu->setTransportMode(transportMode);
  }

  // codec
  if (length >= 10 && pData[4] == 10 && pData[5] == 0) {
    changed = true;
    int8_t codec = pData[8];
    int8_t quality = pData[9];
    blu->setCodec(codec);
    blu->setQuality(quality);
  }

  // resolution + framerate
  if (length >= 17 && pData[4] == 1 && pData[5] == 9) {

    changed = true;
    int16_t frL = pData[8];
    int16_t frH = pData[9] << 8;
    int16_t frameRate = frL + frH;

    int16_t sfrL = pData[10];
    int16_t sfrH = pData[11] << 8;
    int16_t sensorRate = sfrL + sfrH;

    int16_t wL = pData[12];
    int16_t wH = pData[13] << 8;
    int16_t width = wL + wH;

    int16_t hL = pData[14];
    int16_t hH = pData[15] << 8;
    int16_t height = hL + hH;

    int8_t flags = pData[16];

    blu->setFrameRate(frameRate);
    blu->setSensorFrameRate(sensorRate);
    blu->setFrameWidth(width);
    blu->setFrameHeight(height);
    blu->setFormatFlags(flags);
  }

  // white balance
  if (length >= 12 && pData[4] == 1 && pData[5] == 2) {
    changed = true;
    int16_t wbL = pData[8];
    int16_t wbH = pData[9] << 8;
    int16_t whiteBalance = wbL + wbH;

    int16_t tintL = pData[10];
    int16_t tintH = pData[11] << 8;
    int16_t tint = tintL + tintH;

    blu->setWhiteBalance(whiteBalance);
    blu->setTint(tint);
  }

  // zoom
  if (length >= 10 && pData[4] == 0 && pData[5] == 7) {
    changed = true;
    int16_t zL = pData[8];
    int16_t zH = pData[9] << 8;
    int16_t zoom = zL + zH;
    blu->setZoom(zoom);
  }

  // focus (fixed-point 5.11: 0.0 is near, 1.0 is far)
  if (length >= 10 && pData[4] == 0 && pData[5] == 0 && pData[6] == 128) {
    changed = true;
    int16_t focus = (int16_t)(pData[8] | (pData[9] << 8));
    blu->setFocus(focus / 2048.0f);
  }

  // optical image stabilization (boolean)
  if (pData[4] == 0 && pData[5] == 6 && pData[6] == 0) {
    changed = true;
    blu->setOis(pData[8] != 0);
  }

  // aperture
  if (length >= 10 && pData[4] == 0 && pData[5] == 2) {
    changed = true;
    // negative for lenses wider than f/1.0
    int16_t value = pData[8] | (pData[9] << 8);
    float aperture = sqrtf(powf(2, value / 2048.0f));
    blu->setAperture(aperture);
  }

  // iso
  if (length >= 12 && pData[4] == 1 && pData[5] == 14) {
    changed = true;
    uint32_t iso = pData[8] | (pData[9] << 8) | (pData[10] << 16) | (static_cast<uint32_t>(pData[11]) << 24);
    blu->setIso(iso);
  }

  // shutter
  if (length >= 10 && pData[4] == 1 && pData[5] == 11) {
    changed = true;
    uint16_t low = pData[8];
    uint16_t high = pData[9] << 8;
    int32_t shutter = low + high;
    blu->setShutter(shutter);
  }

  // shutter speed, sent instead of the angle when the camera is set to show the speed
  if (length >= 12 && pData[4] == 1 && pData[5] == 12) {
    changed = true;
    int32_t speed = pData[8] | (pData[9] << 8);
    blu->setShutterSpeed(speed);
  }

  if (changed) {
    blu->setChanged(true);
  }
}
