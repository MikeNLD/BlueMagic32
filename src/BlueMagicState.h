#ifndef BlueMagicState_h

#define BlueMagicState_h
#include "Arduino.h"
#include <functional>

#define BLUEMAGIC_MAX_DATA_LENGTH 64
#define BLUEMAGIC_LENS_DISTANCE_LENGTH 50

enum class BlueMagicMessage : uint8_t {
  SETTINGS,
  TIMECODE,
  STATUS,
  COMMAND,
  COMMAND_FAILED
};

using MessageCallback = std::function<void(BlueMagicMessage type, const uint8_t *data, size_t length)>;

class BlueMagicState {
private:
  static BlueMagicState *instance;
  BlueMagicState() = default;
  char _timecode[12] = "00:00:00:00";
  char _lensDistance[BLUEMAGIC_LENS_DISTANCE_LENGTH + 1] = "";
  volatile uint32_t _timecodeRaw = 0;

  // bool _recording = false;
  int8_t _transportMode = 0;
  uint8_t _status = 0;

  float _aperture = 0;
  float _focus = 0;
  bool _ois = true;
  int16_t _zoom = 0;

  int32_t _iso = 0;
  int32_t _shutter = 0;
  int32_t _shutterSpeed = 0;

  int8_t _codec = 0;
  int8_t _quality = 0;
  int16_t _frameRate = 0;
  int16_t _sensorFrameRate = 0;
  int16_t _frameWidth = 0;
  int16_t _frameHeight = 0;
  int8_t _flags = 0;

  int16_t _tint = 0;
  int16_t _whiteBalance = 0;

  volatile bool _changed = false;

  uint8_t _settingsData[BLUEMAGIC_MAX_DATA_LENGTH] = { 0 };
  uint8_t _timecodeData[BLUEMAGIC_MAX_DATA_LENGTH] = { 0 };
  uint8_t _statusData[BLUEMAGIC_MAX_DATA_LENGTH] = { 0 };

  size_t _settingsLength = 0;
  size_t _timecodeLength = 0;
  size_t _statusLength = 0;

  volatile bool _settingsChanged = false;
  volatile bool _timecodeChanged = false;
  volatile bool _statusChanged = false;

  MessageCallback _messageCallback = nullptr;

  mutable portMUX_TYPE _mux = portMUX_INITIALIZER_UNLOCKED;

  void storeData(uint8_t *target, size_t *targetLength, volatile bool *changedFlag, bool changed, const uint8_t *data, size_t length);
  bool takeFlag(volatile bool *flag);

public:
  static BlueMagicState *getInstance();

  void reset();

  void setMessageCallback(MessageCallback callback);
  void announceMessage(BlueMagicMessage type, const uint8_t *data, size_t length) const;

  void setChanged(bool changed);
  bool changed();

  void settingsNotify(bool changed, const uint8_t *data, size_t length);
  bool settingsChanged();
  uint8_t *settingsData();
  size_t settingsDataLength() const;

  void timecodeNotify(bool changed, const uint8_t *data, size_t length);
  bool timecodeChanged();
  uint8_t *timecodeData();
  size_t timecodeDataLength() const;

  void statusNotify(bool changed, const uint8_t *data, size_t length);
  bool statusChanged();
  uint8_t *statusData();
  size_t statusDataLength() const;

  void setCameraStatus(uint8_t status);
  uint8_t getCameraStatus() const;

  void setTimecode(uint8_t H, uint8_t M, uint8_t S, uint8_t f);
  String getTimecode() const;
  uint32_t getTimecodeRaw() const;

  void setTransportMode(int8_t mode);
  int8_t getTransportMode() const;

  void setAperture(float aperture);
  float getAperture() const;

  void setFocus(float focus);
  float getFocus() const;

  void setLensDistance(const uint8_t *text, size_t length);
  String getLensDistance() const;

  void setOis(bool enabled);
  bool getOis() const;

  void setZoom(int16_t zoom);
  int16_t getZoom() const;

  void setIso(uint32_t iso);
  int32_t getIso() const;

  void setShutter(int32_t shutter);
  float getShutter() const;

  void setShutterSpeed(int32_t speed);
  int32_t getShutterSpeed() const;

  void setCodec(int8_t codec);
  int8_t getCodec() const;

  void setQuality(int8_t quality);
  int8_t getQuality() const;

  void setFrameRate(int16_t frameRate);
  int16_t getFrameRate() const;

  void setSensorFrameRate(int16_t sensorFrameRate);
  int16_t getSensorFrameRate() const;

  void setFrameWidth(int16_t width);
  int16_t getFrameWidth() const;

  void setFrameHeight(int16_t height);
  int16_t getFrameHeight() const;

  void setFormatFlags(int8_t flags);
  int8_t getFormatFlags() const;

  void setWhiteBalance(int16_t whiteBalance);
  int16_t getWhiteBalance() const;

  void setTint(int16_t tint);
  int16_t getTint() const;
};

#endif
