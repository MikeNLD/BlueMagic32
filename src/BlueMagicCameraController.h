#ifndef BlueMagicCameraController_h

#define BlueMagicCameraController_h

#include <BLEDevice.h>
#include "BlueMagicState.h"

enum CODEC_TYPE {
  RAW = 0,
  DNXHD = 1,
  PRORES = 2,
  BRAW = 3
};

enum CODEC_QUALITY {
  RAW_U = 0,
  RAW_31 = 1,
  RAW_41 = 2,
  PRORES_HQ = 0,
  PRORES_422 = 1,
  PRORES_LT = 2,
  PRORES_PROXY = 3,
  PRORES_444 = 4,
  PRORES_444XQ = 5,
  BRAW_Q0 = 0,
  BRAW_Q1 = 7,
  BRAW_Q3 = 8,
  BRAW_Q5 = 1,
  BRAW_31 = 2,
  BRAW_51 = 3,
  BRAW_81 = 4,
  BRAW_121 = 5
};

class BlueMagicCameraController {
public:
  ~BlueMagicCameraController() = default;
  BlueMagicCameraController(const BlueMagicCameraController &) = delete;
  BlueMagicCameraController &operator=(const BlueMagicCameraController &) = delete;
  BlueMagicCameraController(BlueMagicCameraController &&) = delete;
  BlueMagicCameraController &operator=(BlueMagicCameraController &&) = delete;

  bool changed();

  bool settingsChanged();
  uint8_t *settingsData();
  size_t settingsDataLength() const;

  bool timecodeChanged();
  uint8_t *timecodeData();
  size_t timecodeDataLength() const;

  bool statusChanged();
  uint8_t *statusData();
  size_t statusDataLength() const;

  void setCamera(uint8_t index);
  void custom(uint8_t *data, size_t len);

  uint8_t getCameraStatus() const;

  int8_t getTransportMode() const;

  void record(bool recording);
  void toggleRecording();
  bool isRecording() const;

  void play(bool play);
  bool isPlaying() const;

  void preview(bool preview);
  bool isPreviewing() const;

  void codec(CODEC_TYPE c, CODEC_QUALITY q);
  int8_t getCodecType() const;
  int8_t getCodecQuality() const;

  void focus(float value);
  bool offsetFocus(float offset);
  float getFocus() const;
  String getLensDistance() const;
  void instantAutoFocus();

  void ois(bool enabled);
  bool getOis() const;

  void zoom(float value);
  float getZoom() const;

  void aperture(float value);
  void autoAperture();
  float getAperture() const;

  void autoExposureMode(int value);

  void iso(int32_t iso);
  int32_t getIso() const;

  void shutterSpeed(int32_t value);
  void shutterAngle(float value);
  float getShutter() const;
  float getShutterSpeed() const;

  void whiteBalance(int16_t whiteBalance, int16_t tint);
  void autoWhiteBalance();
  int16_t getWhiteBalance() const;
  int16_t getTint() const;

  void frameRate(int16_t frameRate);
  int16_t getFrameRate() const;

  void sensorFrameRate(int16_t sensorFrameRate);
  int16_t getSensorFrameRate() const;

  void resolution(int16_t width, int16_t height);
  int16_t getFrameWidth() const;
  int16_t getFrameHeight() const;

  int8_t getFormatFlags() const;

  String timecode() const;
  uint32_t timecodeRaw() const;

private:
  friend class BlueMagicCameraConnection;
  explicit BlueMagicCameraController(BLERemoteCharacteristic *outgoingCameraControl);
  BLERemoteCharacteristic *volatile _cameraControl;
  BlueMagicState *_state = BlueMagicState::getInstance();
  uint8_t _cameraIndex = 255;
  static uint32_t mapFloat(float value);
  bool write(uint8_t *data, size_t len, bool fast = false);
  bool send(uint8_t *data, size_t len, bool fast = false);
  int16_t recordedFrameRate() const;
  bool videoMode(int16_t frameRate, int16_t sensorFrameRate, int16_t width, int16_t height, int16_t flags);
};

#endif
