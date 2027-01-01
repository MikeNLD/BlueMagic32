#ifndef BlueMagicCameraConnection_h

#define BlueMagicCameraConnection_h

#include "Arduino.h"
#include <BLEDevice.h>
#include <Preferences.h>
#include <functional>
#include "BlueMagicState.h"
#include "BlueMagicCameraController.h"

enum CONNECTION_STATE {
  CAMERA_CONNECTED = 1,
  CAMERA_DISCONNECTED = 2,
  CAMERA_CONNECTING = 3
};

#ifndef BLUEMAGIC_MAX_CAMERAS
#if defined(CONFIG_NIMBLE_ENABLED) && defined(CONFIG_BT_NIMBLE_MAX_BONDS)
#define BLUEMAGIC_MAX_CAMERAS CONFIG_BT_NIMBLE_MAX_BONDS
#elif defined(CONFIG_NIMBLE_ENABLED)
#define BLUEMAGIC_MAX_CAMERAS 3
#else
#define BLUEMAGIC_MAX_CAMERAS 8
#endif
#endif

#ifndef BLUEMAGIC_MTU
#define BLUEMAGIC_MTU 256
#endif

#define BLUEMAGIC_CAMERA_NAME_LENGTH 32
#define BLUEMAGIC_MAX_FOUND_CAMERAS 8

struct BlueMagicCameraRecord {
  char address[18];
  uint8_t addressType;
  char name[BLUEMAGIC_CAMERA_NAME_LENGTH + 1];
  uint32_t lastUsed;
};

enum class BlueMagicConnectResult : uint8_t {
  CONNECTED,
  NO_CAMERA,
  UNREACHABLE,
  NOT_A_CAMERA,
  PAIRING_FAILED,
  DISCONNECTED
};

const char *BlueMagicConnectResultName(BlueMagicConnectResult result);

using PinCodeCallback = std::function<uint32_t()>;
using CameraPinCodeCallback = std::function<uint32_t(const String &cameraName, const String &cameraAddress)>;
using ConnectingCallback = std::function<void(const String &cameraName, const String &cameraAddress)>;
using ConnectResultCallback = std::function<void(const String &cameraName, const String &cameraAddress, bool connected)>;
using ConnectResultReasonCallback = std::function<void(const String &cameraName, const String &cameraAddress, BlueMagicConnectResult result)>;

class BlueMagicClientCallbacks;

class BlueMagicCameraConnection {

public:
  BlueMagicCameraConnection() = default;
  ~BlueMagicCameraConnection();
  BlueMagicCameraConnection(const BlueMagicCameraConnection &) = delete;
  BlueMagicCameraConnection &operator=(const BlueMagicCameraConnection &) = delete;
  BlueMagicCameraConnection(BlueMagicCameraConnection &&) = delete;
  BlueMagicCameraConnection &operator=(BlueMagicCameraConnection &&) = delete;

  void begin();
  void begin(const String &name);
  void begin(const String &name, Preferences &pref);
  void setStorageName(const String &name);

  bool scan(bool active, int duration);

  int scanForCameras(uint32_t seconds = 5);
  uint8_t foundCameraCount() const;
  String foundCameraName(uint8_t index) const;
  String foundCameraAddress(uint8_t index) const;
  int foundCameraRssi(uint8_t index) const;
  bool foundCameraIsStored(uint8_t index) const;
  int foundCameraStoredIndex(uint8_t index) const;

  BlueMagicCameraController *pair(uint8_t foundIndex);

  BlueMagicCameraController *connect();
  BlueMagicCameraController *connect(uint8_t index);

  void disconnect();

  bool clearPairing();

  uint8_t cameraCount() const;
  String cameraName(uint8_t index) const;
  String cameraAddress(uint8_t index) const;
  int lastUsedCamera() const;
  bool renameCamera(uint8_t index, const String &name);
  void forgetCamera(uint8_t index);

  bool available() const;
  BlueMagicConnectResult lastConnectResult() const;
  int connectedIndex() const;
  int connectedRssi() const;

  void setPinCodeCallback(PinCodeCallback callback);
  void setPinCodeCallback(CameraPinCodeCallback callback);
  void setConnectingCallback(ConnectingCallback callback);
  void setConnectResultCallback(ConnectResultCallback callback);
  void setConnectResultCallback(ConnectResultReasonCallback callback);
  static void setMessageCallback(MessageCallback callback);
  void setConnectTimeout(uint32_t milliseconds);
  void setMaxAuthFailures(uint8_t failures);
  void setFallbackToOtherCameras(bool enabled);
  void setConnectionInterval(uint16_t milliseconds);

private:
  friend class BlueMagicClientCallbacks;
  friend class MyAdvertisedDeviceCallbacks;
  friend class MySecurity;

  struct FoundCamera {
    BLEAddress address;
    char name[BLUEMAGIC_CAMERA_NAME_LENGTH + 1] = {};
    int rssi = 0;
  };

  String _name;
  String _storageName;
  Preferences *_pref = nullptr;
  bool _ownsPref = false;
  bool _init = false;

  volatile int _connected = CAMERA_DISCONNECTED;

  BLEClient *_client = nullptr;
  BlueMagicClientCallbacks *_clientCallbacks = nullptr;

  BlueMagicCameraRecord _cameras[BLUEMAGIC_MAX_CAMERAS] = {};
  uint8_t _cameraCount = 0;
  uint32_t _useCounter = 0;
  int _connectedIndex = -1;
  uint32_t _connectTimeout = 10000;
  uint8_t _maxAuthFailures = 3;
  bool _fallbackToOtherCameras = false;
  uint16_t _connectionInterval = 0;
  BlueMagicConnectResult _lastConnectResult = BlueMagicConnectResult::NO_CAMERA;
  volatile uint8_t _authFailures[BLUEMAGIC_MAX_CAMERAS] = { 0 };
  volatile int _pendingIndex = -1;

  enum AuthenticationState : uint8_t {
    AUTHENTICATION_PENDING,
    AUTHENTICATION_SUCCEEDED,
    AUTHENTICATION_FAILED
  };
  volatile AuthenticationState _authenticationState = AUTHENTICATION_PENDING;

  BLERemoteCharacteristic *_outgoingCameraControl = nullptr;

  FoundCamera _foundCameras[BLUEMAGIC_MAX_FOUND_CAMERAS];
  volatile uint8_t _foundCount = 0;
  bool _stopAtFirstCamera = false;

  PinCodeCallback _pinCodeCallback = nullptr;
  CameraPinCodeCallback _cameraPinCodeCallback = nullptr;
  ConnectingCallback _connectingCallback = nullptr;
  ConnectResultCallback _connectResultCallback = nullptr;
  ConnectResultReasonCallback _connectResultReasonCallback = nullptr;
  String _pendingCameraName;
  String _pendingCameraAddress;

  BlueMagicCameraController *_cameraControl = nullptr;

  bool connectClient(BLEAddress address);
  bool connectToServer(BLEAddress address);
  static BLERemoteCharacteristic *findCharacteristic(BLERemoteService *service, BLEUUID uuid);
  bool abortConnection(BlueMagicConnectResult result);
  void onCameraDisconnected();

  int connected() const;

  void setController();

  void setState(CONNECTION_STATE state);

  void openPreferences();
  void loadCameras();
  void saveCameras();
  void migrateLegacyPairing();
  BLEAddress cameraBLEAddress(uint8_t index) const;
  int findCamera(BLEAddress address) const;
  int addCamera(BLEAddress address, const String &name);
  void markUsed(uint8_t index);
  void removeBond(uint8_t index);
  int leastRecentlyUsedCamera() const;
  bool connectToCamera(uint8_t index);
  String readCameraName();
  void announceConnecting(const String &name, const String &address);
  void announceResult(const String &name, const String &address);
  void onAuthenticationResult(bool success, int reason, bool keyMissing);
  bool waitForAuthentication();
  void applyConnectionInterval();
  bool runScan(bool active, uint32_t seconds, bool stopAtFirstCamera);
  void onAdvertisedDevice(BLEAdvertisedDevice &advertisedDevice);
  static void updateFoundCamera(FoundCamera &camera, BLEAdvertisedDevice &advertisedDevice);
  uint32_t requestPinCode();
};

#endif
