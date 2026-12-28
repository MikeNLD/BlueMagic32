#include "BlueMagicCameraController.h"

// Flags of the recording format
static constexpr int16_t FLAG_SENSOR_M_RATE = 1 << 1;
static constexpr int16_t FLAG_OFF_SPEED = 1 << 2;

static double mapf(double val, double in_min, double in_max, double out_min, double out_max) {
  return (val - in_min) * (out_max - out_min) / (in_max - in_min) + out_min;
}

BlueMagicCameraController::BlueMagicCameraController(BLERemoteCharacteristic *outgoingCameraControl) {
  _cameraControl = outgoingCameraControl;
}

bool BlueMagicCameraController::changed() {
  return _state->changed();
}

bool BlueMagicCameraController::settingsChanged() {
  return _state->settingsChanged();
}

uint8_t *BlueMagicCameraController::settingsData() {
  return _state->settingsData();
}

size_t BlueMagicCameraController::settingsDataLength() const {
  return _state->settingsDataLength();
}

bool BlueMagicCameraController::timecodeChanged() {
  return _state->timecodeChanged();
}

uint8_t *BlueMagicCameraController::timecodeData() {
  return _state->timecodeData();
}

size_t BlueMagicCameraController::timecodeDataLength() const {
  return _state->timecodeDataLength();
}

bool BlueMagicCameraController::statusChanged() {
  return _state->statusChanged();
}

uint8_t *BlueMagicCameraController::statusData() {
  return _state->statusData();
}

size_t BlueMagicCameraController::statusDataLength() const {
  return _state->statusDataLength();
}

uint32_t BlueMagicCameraController::mapFloat(float value) {
  return (uint32_t)mapf(value, 0, 1.0, 0, 2047.0);
}

void BlueMagicCameraController::setCamera(uint8_t index) {
  _cameraIndex = index;
}

bool BlueMagicCameraController::write(uint8_t *data, size_t len, bool fast) {
  data[0] = _cameraIndex;
  return send(data, len, fast);
}

bool BlueMagicCameraController::send(uint8_t *data, size_t len, bool fast) {
  BLERemoteCharacteristic *characteristic = _cameraControl;
  if (characteristic == nullptr) {
    return false;
  }
  // A fast command does not wait for the answer of the camera, if the camera allows that
  bool response = !fast || !characteristic->canWriteNoResponse();
  _state->announceMessage(BlueMagicMessage::COMMAND, data, len);
  if (!characteristic->writeValue(data, len, response)) {
    _state->announceMessage(BlueMagicMessage::COMMAND_FAILED, data, len);
    return false;
  }
  return true;
}

void BlueMagicCameraController::custom(uint8_t *data, size_t len) {
  send(data, len);
}

uint8_t BlueMagicCameraController::getCameraStatus() const {
  return _state->getCameraStatus();
}

int8_t BlueMagicCameraController::getTransportMode() const {
  return _state->getTransportMode();
}

void BlueMagicCameraController::record(bool recording) {
  uint8_t data[12] = { 255, 5, 0, 0, 10, 1, 1, 0, 0, 0, 0, 0 };
  if (recording) {
    data[8] = 2;
  }
  write(data, 12);
}

void BlueMagicCameraController::toggleRecording() {
  bool rec = isRecording();
  uint8_t data[12] = { 255, 5, 0, 0, 10, 1, 1, 0, 0, 0, 0, 0 };
  if (!rec) {
    data[8] = 2;
  }
  write(data, 12);
}

bool BlueMagicCameraController::isRecording() const {
  return getTransportMode() == 2;
}

void BlueMagicCameraController::play(bool play) {
  uint8_t data[12] = { 255, 5, 0, 0, 10, 1, 1, 0, 0, 0, 0, 0 };
  if (play) {
    data[8] = 1;
  }
  write(data, 12);
}

bool BlueMagicCameraController::isPlaying() const {
  return getTransportMode() == 1;
}

void BlueMagicCameraController::preview(bool preview) {
  if (!preview) {
    return;
  }

  uint8_t data[12] = { 255, 5, 0, 0, 10, 1, 1, 0, 0, 0, 0, 0 };
  write(data, 12);
}

bool BlueMagicCameraController::isPreviewing() const {
  return getTransportMode() == 0;
}

void BlueMagicCameraController::ois(bool enabled) {
  uint8_t data[12] = { 255, 5, 0, 0, 0, 6, 0, 0, 0, 0, 0, 0 };
  if (enabled) {
    data[8] = 1;
  }
  if (write(data, 12)) {
    _state->setOis(enabled);
  }
}

bool BlueMagicCameraController::getOis() const {
  return _state->getOis();
}

void BlueMagicCameraController::codec(CODEC_TYPE c, CODEC_QUALITY q) {
  uint8_t data[12] = { 255, 6, 0, 0, 10, 0, 1, 0, 0, 0, 0, 0 };
  data[8] = c;
  data[9] = q;
  write(data, 12);
}

int8_t BlueMagicCameraController::getCodecType() const {
  return _state->getCodec();
}

int8_t BlueMagicCameraController::getCodecQuality() const {
  return _state->getQuality();
}

void BlueMagicCameraController::focus(float value) {
  if (value < 0 || value > 1) {
    return;
  }

  uint16_t val = mapFloat(value);

  uint8_t xlow = val & 0xff;
  uint8_t xhigh = (val >> 8);

  uint8_t data[12] = { 255, 6, 0, 0, 0, 0, 128, 0, xlow, xhigh, 0, 0 };
  write(data, 12);
}

bool BlueMagicCameraController::offsetFocus(float offset) {
  if (offset < -1 || offset > 1) {
    return false;
  }

  int16_t val = lroundf(offset * 2048);

  uint8_t xlow = val & 0xff;
  uint8_t xhigh = (static_cast<uint16_t>(val) >> 8) & 0xff;

  // operation type 1: add the value to the current one
  uint8_t data[12] = { 255, 6, 0, 0, 0, 0, 128, 1, xlow, xhigh, 0, 0 };
  return write(data, 12, true);
}

void BlueMagicCameraController::instantAutoFocus() {
  uint8_t data[8] = { 255, 4, 0, 0, 0, 1, 0, 0 };
  write(data, 8);
}

float BlueMagicCameraController::getFocus() const {
  return _state->getFocus();
}

String BlueMagicCameraController::getLensDistance() const {
  return _state->getLensDistance();
}

void BlueMagicCameraController::zoom(float value) {
  if (value < 0 || value > 1) {
    return;
  }

  uint16_t val = mapFloat(value);

  uint8_t xlow = val & 0xff;
  uint8_t xhigh = (val >> 8);

  uint8_t data[12] = { 255, 6, 0, 0, 0, 8, 128, 0, xlow, xhigh, 0, 0 };
  write(data, 12);
}

float BlueMagicCameraController::getZoom() const {
  return _state->getZoom();
}

void BlueMagicCameraController::aperture(float value) {
  if (value < 0 || value > 1) {
    return;
  }

  uint16_t val = mapFloat(value);

  uint8_t xlow = val & 0xff;
  uint8_t xhigh = (val >> 8);

  uint8_t data[12] = { 255, 6, 0, 0, 0, 3, 128, 0, xlow, xhigh, 0, 0 };

  write(data, 12);
}

void BlueMagicCameraController::autoAperture() {
  uint8_t data[8] = { 255, 4, 0, 0, 0, 5, 0, 0 };
  write(data, 8);
}

void BlueMagicCameraController::autoExposureMode(int value) {
  if (value < 0 || value > 4) {
    return;
  }

  uint8_t data[12] = { 255, 5, 0, 0, 1, 10, 1, 0, (uint8_t)value, 0, 0, 0 };
  write(data, 12);
}

float BlueMagicCameraController::getAperture() const {
  return _state->getAperture();
}

void BlueMagicCameraController::iso(int32_t iso) {

  if (iso < 0) {
    return;
  }

  uint8_t data[12] = { 255, 8, 0, 0, 1, 14, 3, 0 };
  for (uint8_t i = 0; i < 4; i++) {
    data[8 + i] = (iso >> (8 * i)) & 0xff;
  }

  write(data, 12);
}

int32_t BlueMagicCameraController::getIso() const {
  return _state->getIso();
}

void BlueMagicCameraController::shutterAngle(float value) {
  if (value < 1 || value > 360) {
    return;
  }

  value = value * 100;

  uint8_t l = int(value) & 0xff;
  uint8_t h = (int(value) >> 8);

  uint8_t data[12] = { 255, 8, 0, 0, 1, 11, 3, 0, l, h, 0, 0 };
  write(data, 12);
}

void BlueMagicCameraController::shutterSpeed(int32_t value) {
  if (value < 24 || value > 5000) {
    return;
  }

  uint8_t l = value & 0xff;
  uint8_t h = (value >> 8);

  uint8_t data[12] = { 255, 8, 0, 0, 1, 12, 3, 0, l, h, 0, 0 };
  write(data, 12);
}

// The camera reports the shutter as angle or as speed, depending on its settings. The other one follows from the
// frame rate.
float BlueMagicCameraController::getShutter() const {
  int32_t speed = _state->getShutterSpeed();
  if (speed > 0) {
    return 360.0f * recordedFrameRate() / speed;
  }
  return _state->getShutter() / 100;
}

float BlueMagicCameraController::getShutterSpeed() const {
  int32_t speed = _state->getShutterSpeed();
  if (speed > 0) {
    return speed;
  }
  float angle = _state->getShutter() / 100;
  return angle > 0 ? 360.0f * recordedFrameRate() / angle : 0;
}

int16_t BlueMagicCameraController::recordedFrameRate() const {
  bool offSpeed = _state->getFormatFlags() & FLAG_OFF_SPEED;
  return offSpeed ? _state->getSensorFrameRate() : _state->getFrameRate();
}

void BlueMagicCameraController::whiteBalance(int16_t whiteBalance, int16_t tint) {
  if (whiteBalance < 2500 || whiteBalance > 10000) {
    return;
  }
  if (tint < -50 || tint > 50) {
    return;
  }

  uint8_t wbL = whiteBalance & 0xff;
  uint8_t wbH = (static_cast<uint16_t>(whiteBalance) >> 8) & 0xff;

  uint8_t tL = tint & 0xff;
  uint8_t tH = (static_cast<uint16_t>(tint) >> 8) & 0xff;

  uint8_t data[12] = { 255, 8, 0, 0, 1, 2, 2, 0, wbL, wbH, tL, tH };
  write(data, 12);
}

void BlueMagicCameraController::autoWhiteBalance() {
  uint8_t data[8] = { 255, 4, 0, 0, 1, 3, 0, 0 };
  write(data, 8);
}

int16_t BlueMagicCameraController::getWhiteBalance() const {
  return _state->getWhiteBalance();
}

int16_t BlueMagicCameraController::getTint() const {
  return _state->getTint();
}

bool BlueMagicCameraController::videoMode(int16_t frameRate, int16_t sensorFrameRate, int16_t width, int16_t height, int16_t flags) {
  if (frameRate <= 0 || sensorFrameRate < 0 || width <= 0 || height <= 0) {
    return false;
  }
  const int16_t values[5] = { frameRate, sensorFrameRate, width, height, flags };
  uint8_t data[20] = { 255, 14, 0, 0, 1, 9, 2, 0 };
  for (uint8_t i = 0; i < 5; i++) {
    data[8 + i * 2] = values[i] & 0xff;
    data[9 + i * 2] = (static_cast<uint16_t>(values[i]) >> 8) & 0xff;
  }
  return write(data, 20);
}

void BlueMagicCameraController::frameRate(int16_t frameRate) {
  videoMode(frameRate, _state->getSensorFrameRate(), _state->getFrameWidth(), _state->getFrameHeight(), _state->getFormatFlags());
}

int16_t BlueMagicCameraController::getFrameRate() const {
  return _state->getFrameRate();
}

void BlueMagicCameraController::sensorFrameRate(int16_t sensorFrameRate) {
  // The camera only uses the sensor frame rate when off-speed recording is on
  int16_t flags = _state->getFormatFlags() & ~(FLAG_OFF_SPEED | FLAG_SENSOR_M_RATE);
  if (sensorFrameRate != _state->getFrameRate()) {
    flags |= FLAG_OFF_SPEED;
  }
  videoMode(_state->getFrameRate(), sensorFrameRate, _state->getFrameWidth(), _state->getFrameHeight(), flags);
}

int16_t BlueMagicCameraController::getSensorFrameRate() const {
  return _state->getSensorFrameRate();
}

void BlueMagicCameraController::resolution(int16_t width, int16_t height) {
  videoMode(_state->getFrameRate(), _state->getSensorFrameRate(), width, height, _state->getFormatFlags());
}

int16_t BlueMagicCameraController::getFrameWidth() const {
  return _state->getFrameWidth();
}

int16_t BlueMagicCameraController::getFrameHeight() const {
  return _state->getFrameHeight();
}

int8_t BlueMagicCameraController::getFormatFlags() const {
  return _state->getFormatFlags();
}

String BlueMagicCameraController::timecode() const {
  return _state->getTimecode();
}

uint32_t BlueMagicCameraController::timecodeRaw() const {
  return _state->getTimecodeRaw();
}
