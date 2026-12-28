#include "BlueMagicState.h"

#include <utility>

BlueMagicState *BlueMagicState::instance = nullptr;

BlueMagicState *BlueMagicState::getInstance() {
  if (instance == nullptr) {
    instance = new BlueMagicState();
  }

  return instance;
}

void BlueMagicState::reset() {
  portENTER_CRITICAL(&_mux);
  memcpy(_timecode, "00:00:00:00", sizeof(_timecode));
  _lensDistance[0] = '\0';
  _timecodeRaw = 0;
  _transportMode = 0;
  _status = 0;
  _aperture = 0;
  _focus = 0;
  _ois = true;
  _zoom = 0;
  _iso = 0;
  _shutter = 0;
  _shutterSpeed = 0;
  _codec = 0;
  _quality = 0;
  _frameRate = 0;
  _sensorFrameRate = 0;
  _frameWidth = 0;
  _frameHeight = 0;
  _flags = 0;
  _tint = 0;
  _whiteBalance = 0;
  _settingsLength = 0;
  _timecodeLength = 0;
  _statusLength = 0;
  _changed = false;
  _settingsChanged = false;
  _timecodeChanged = false;
  _statusChanged = false;
  portEXIT_CRITICAL(&_mux);
}

void BlueMagicState::setMessageCallback(MessageCallback callback) {
  _messageCallback = std::move(callback);
}

void BlueMagicState::announceMessage(BlueMagicMessage type, const uint8_t *data, size_t length) const {
  if (_messageCallback) {
    _messageCallback(type, data, length);
  }
}

void BlueMagicState::storeData(uint8_t *target, size_t *targetLength, volatile bool *changedFlag, bool changed, const uint8_t *data, size_t length) {
  if (length > BLUEMAGIC_MAX_DATA_LENGTH) {
    length = BLUEMAGIC_MAX_DATA_LENGTH;
  }
  portENTER_CRITICAL(&_mux);
  memcpy(target, data, length);
  *targetLength = length;
  *changedFlag = changed;
  portEXIT_CRITICAL(&_mux);
}

bool BlueMagicState::takeFlag(volatile bool *flag) {
  portENTER_CRITICAL(&_mux);
  bool value = *flag;
  *flag = false;
  portEXIT_CRITICAL(&_mux);
  return value;
}

void BlueMagicState::setChanged(bool changed) {
  _changed = changed;
}

bool BlueMagicState::changed() {
  return takeFlag(&_changed);
}

void BlueMagicState::settingsNotify(bool changed, const uint8_t *data, size_t length) {
  storeData(_settingsData, &_settingsLength, &_settingsChanged, changed, data, length);
}

bool BlueMagicState::settingsChanged() {
  return takeFlag(&_settingsChanged);
}

uint8_t *BlueMagicState::settingsData() {
  return _settingsData;
}

size_t BlueMagicState::settingsDataLength() const {
  return _settingsLength;
}

void BlueMagicState::timecodeNotify(bool changed, const uint8_t *data, size_t length) {
  storeData(_timecodeData, &_timecodeLength, &_timecodeChanged, changed, data, length);
}

bool BlueMagicState::timecodeChanged() {
  return takeFlag(&_timecodeChanged);
}

uint8_t *BlueMagicState::timecodeData() {
  return _timecodeData;
}

size_t BlueMagicState::timecodeDataLength() const {
  return _timecodeLength;
}

void BlueMagicState::statusNotify(bool changed, const uint8_t *data, size_t length) {
  storeData(_statusData, &_statusLength, &_statusChanged, changed, data, length);
}

bool BlueMagicState::statusChanged() {
  return takeFlag(&_statusChanged);
}

uint8_t *BlueMagicState::statusData() {
  return _statusData;
}

size_t BlueMagicState::statusDataLength() const {
  return _statusLength;
}

void BlueMagicState::setCameraStatus(uint8_t status) {
  _status = status;
}

uint8_t BlueMagicState::getCameraStatus() const {
  return _status;
}

void BlueMagicState::setTimecode(uint8_t H, uint8_t M, uint8_t S, uint8_t f) {
  H %= 100;
  M %= 100;
  S %= 100;
  f %= 100;
  char timecode[12];
  snprintf(timecode, sizeof(timecode), "%02d:%02d:%02d:%02d", H, M, S, f);
  uint32_t timecodeRaw = H * 1000000UL + M * 10000UL + S * 100UL + f;
  portENTER_CRITICAL(&_mux);
  memcpy(_timecode, timecode, sizeof(_timecode));
  _timecodeRaw = timecodeRaw;
  portEXIT_CRITICAL(&_mux);
}

String BlueMagicState::getTimecode() const {
  char timecode[12];
  portENTER_CRITICAL(&_mux);
  memcpy(timecode, _timecode, sizeof(timecode));
  portEXIT_CRITICAL(&_mux);
  return String(timecode);
}

uint32_t BlueMagicState::getTimecodeRaw() const {
  return _timecodeRaw;
}

void BlueMagicState::setTransportMode(int8_t mode) {
  _transportMode = mode;
}

int8_t BlueMagicState::getTransportMode() const {
  return _transportMode;
}

void BlueMagicState::setAperture(float aperture) {
  _aperture = aperture;
}

float BlueMagicState::getAperture() const {
  return _aperture;
}

void BlueMagicState::setFocus(float focus) {
  _focus = focus;
}

float BlueMagicState::getFocus() const {
  return _focus;
}

void BlueMagicState::setLensDistance(const uint8_t *text, size_t length) {
  if (length > BLUEMAGIC_LENS_DISTANCE_LENGTH) {
    length = BLUEMAGIC_LENS_DISTANCE_LENGTH;
  }
  portENTER_CRITICAL(&_mux);
  memcpy(_lensDistance, text, length);
  _lensDistance[length] = '\0';
  portEXIT_CRITICAL(&_mux);
}

String BlueMagicState::getLensDistance() const {
  char text[sizeof(_lensDistance)];
  portENTER_CRITICAL(&_mux);
  memcpy(text, _lensDistance, sizeof(text));
  portEXIT_CRITICAL(&_mux);
  return String(text);
}

void BlueMagicState::setOis(bool enabled) {
  _ois = enabled;
}

bool BlueMagicState::getOis() const {
  return _ois;
}

void BlueMagicState::setZoom(int16_t zoom) {
  _zoom = zoom;
}

int16_t BlueMagicState::getZoom() const {
  return _zoom;
}

void BlueMagicState::setIso(uint32_t iso) {
  _iso = iso;
}

int32_t BlueMagicState::getIso() const {
  return _iso;
}

void BlueMagicState::setShutter(int32_t shutter) {
  _shutter = shutter;
  _shutterSpeed = 0;
}

float BlueMagicState::getShutter() const {
  return _shutter;
}

void BlueMagicState::setShutterSpeed(int32_t speed) {
  _shutterSpeed = speed;
}

int32_t BlueMagicState::getShutterSpeed() const {
  return _shutterSpeed;
}

void BlueMagicState::setCodec(int8_t codec) {
  _codec = codec;
}

int8_t BlueMagicState::getCodec() const {
  return _codec;
}

void BlueMagicState::setQuality(int8_t quality) {
  _quality = quality;
}

int8_t BlueMagicState::getQuality() const {
  return _quality;
}

void BlueMagicState::setFrameRate(int16_t frameRate) {
  _frameRate = frameRate;
}

int16_t BlueMagicState::getFrameRate() const {
  return _frameRate;
}

void BlueMagicState::setSensorFrameRate(int16_t sensorFrameRate) {
  _sensorFrameRate = sensorFrameRate;
}

int16_t BlueMagicState::getSensorFrameRate() const {
  return _sensorFrameRate;
}

void BlueMagicState::setFrameWidth(int16_t width) {
  _frameWidth = width;
}

int16_t BlueMagicState::getFrameWidth() const {
  return _frameWidth;
}

void BlueMagicState::setFrameHeight(int16_t height) {
  _frameHeight = height;
}

int16_t BlueMagicState::getFrameHeight() const {
  return _frameHeight;
}

void BlueMagicState::setFormatFlags(int8_t flags) {
  _flags = flags;
}

int8_t BlueMagicState::getFormatFlags() const {
  return _flags;
}

void BlueMagicState::setWhiteBalance(int16_t whiteBalance) {
  _whiteBalance = whiteBalance;
}

int16_t BlueMagicState::getWhiteBalance() const {
  return _whiteBalance;
}

void BlueMagicState::setTint(int16_t tint) {
  _tint = tint;
}

int16_t BlueMagicState::getTint() const {
  return _tint;
}
