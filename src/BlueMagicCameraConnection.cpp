#include "BlueMagicCameraConnection.h"

#include <nvs.h>
#include <utility>
#include <vector>

#if defined(CONFIG_NIMBLE_ENABLED)
#include <host/ble_store.h>
#endif

static BLEUUID OutgoingCameraControl("5DD3465F-1AEE-4299-8493-D2ECA2F8E1BB");
static BLEUUID IncomingCameraControl("B864E140-76A0-416A-BF30-5876504537D9");
static BLEUUID Timecode("6D8F2110-86F1-41BF-9AFB-451D87E976C8");
static BLEUUID CameraStatus("7FE8691D-95DC-4FC5-8ABD-CA74339B51B9");
static BLEUUID DeviceName("FFAC0C52-C9FB-41A0-B063-CC76282EB89C");

static BLEUUID BmdCameraService("291D567A-6D75-11E6-8B77-86F30CA893D3");

static void cameraStatusNotify(BLERemoteCharacteristic *pBLERemoteCharacteristic, uint8_t *pData, size_t length, bool isNotify) {
  BlueMagicState::getInstance()->announceMessage(BlueMagicMessage::STATUS, pData, length);
  if (length < 1) {
    return;
  }
  BlueMagicState *blu = BlueMagicState::getInstance();
  blu->statusNotify(true, pData, length);
  blu->setCameraStatus(pData[0]);
}

static void timeCodeNotify(BLERemoteCharacteristic *pBLERemoteCharacteristic, uint8_t *pData, size_t length, bool isNotify) {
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

static void controlNotify(BLERemoteCharacteristic *pBLERemoteCharacteristic, uint8_t *pData, size_t length, bool isNotify) {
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

  if (changed) {
    blu->setChanged(true);
  }
}

static BlueMagicCameraConnection *activeConnection = nullptr;

class MyAdvertisedDeviceCallbacks : public BLEAdvertisedDeviceCallbacks {
  void onResult(BLEAdvertisedDevice advertisedDevice) override {
    if (activeConnection != nullptr) {
      activeConnection->onAdvertisedDevice(advertisedDevice);
    }
  }
};

static MyAdvertisedDeviceCallbacks advertisedDeviceCallbacks;

class BlueMagicClientCallbacks : public BLEClientCallbacks {
public:
  explicit BlueMagicClientCallbacks(BlueMagicCameraConnection *connection)
    : _connection(connection) {
  }

  void onConnect(BLEClient *client) override {
  }

  void onDisconnect(BLEClient *client) override {
    if (client == _connection->_client) {
      _connection->onCameraDisconnected();
    }
  }

private:
  BlueMagicCameraConnection *_connection;
};

class MySecurity : public BLESecurityCallbacks {
  uint32_t onPassKeyRequest() override {
    return activeConnection != nullptr ? activeConnection->requestPinCode() : 0;
  }

  bool onConfirmPIN(uint32_t pin) override {
    return true;
  }

  bool onSecurityRequest() override {
    return true;
  }

#if defined(CONFIG_BLUEDROID_ENABLED)
  void onAuthenticationComplete(esp_ble_auth_cmpl_t result) override {
    if (activeConnection != nullptr) {
      bool keyMissing = !result.success && (result.fail_reason == ESP_AUTH_SMP_ENC_FAIL || result.fail_reason == 0x06);
      activeConnection->onAuthenticationResult(result.success, result.fail_reason, keyMissing);
    }
  }
#else
  void onAuthenticationComplete(ble_gap_conn_desc *desc, int status) override {
    if (activeConnection != nullptr) {
      bool keyMissing = status == BLE_HS_ERR_HCI_BASE + BLE_ERR_PINKEY_MISSING;
      activeConnection->onAuthenticationResult(status == 0, status, keyMissing);
    }
  }
#endif
};

static MySecurity securityCallbacks;

BlueMagicCameraConnection::~BlueMagicCameraConnection() {
  delete _client;
  delete _clientCallbacks;
  delete _cameraControl;
  if (_ownsPref) {
    delete _pref;
  }
  if (_init) {
    BLEDevice::deinit(true);
  }
  _init = false;
}

void BlueMagicCameraConnection::begin() {
  begin("BlueMagic32");
}

void BlueMagicCameraConnection::begin(const String &name, Preferences &pref) {
  _pref = &pref;
  begin(name);
}

void BlueMagicCameraConnection::begin(const String &name) {

  if (_init) {
    return;
  }

  _name = name;
  setState(CAMERA_DISCONNECTED);

  if (_pref == nullptr) {
    _pref = new Preferences();
    _ownsPref = true;
  }

  activeConnection = this;
  loadCameras();
  migrateLegacyPairing();

  BLEDevice::init(_name);
  BLEDevice::setPower(ESP_PWR_LVL_P9);
  BLEDevice::setMTU(BLUEMAGIC_MTU);
#if defined(CONFIG_BLUEDROID_ENABLED)
  BLESecurity::setEncryptionLevel(ESP_BLE_SEC_ENCRYPT);
#endif
  BLEDevice::setSecurityCallbacks(&securityCallbacks);

  BLESecurity::setKeySize();
  BLESecurity::setInitEncryptionKey(ESP_BLE_ENC_KEY_MASK | ESP_BLE_ID_KEY_MASK);
  BLESecurity::setRespEncryptionKey(ESP_BLE_ENC_KEY_MASK | ESP_BLE_ID_KEY_MASK);
  BLESecurity::setAuthenticationMode(ESP_LE_AUTH_REQ_SC_BOND);
  BLESecurity::setCapability(ESP_IO_CAP_IN);

  _init = true;
}

bool BlueMagicCameraConnection::scan(bool active, int duration) {
  if (_cameraCount > 0) {
    return false;
  }
  return runScan(active, duration, true);
}

int BlueMagicCameraConnection::scanForCameras(uint32_t seconds) {
  runScan(true, seconds, false);
  return _foundCount;
}

bool BlueMagicCameraConnection::runScan(bool active, uint32_t seconds, bool stopAtFirstCamera) {
  _foundCount = 0;
  if (!_init) {
    log_w("ignored, call begin() first");
    return false;
  }
  _stopAtFirstCamera = stopAtFirstCamera;
  BLEScan *bleScan = BLEDevice::getScan();
  bleScan->clearResults();
  bleScan->setAdvertisedDeviceCallbacks(&advertisedDeviceCallbacks);
  bleScan->setActiveScan(active);
  bleScan->start(seconds);
  bleScan->clearResults();

  for (uint8_t i = 1; i < _foundCount; i++) {
    FoundCamera camera = _foundCameras[i];
    uint8_t j = i;
    while (j > 0 && _foundCameras[j - 1].rssi < camera.rssi) {
      _foundCameras[j] = _foundCameras[j - 1];
      j--;
    }
    _foundCameras[j] = camera;
  }

  bool namesChanged = false;
  for (uint8_t i = 0; i < _foundCount; i++) {
    int stored = findCamera(_foundCameras[i].address);
    if (stored >= 0 && _cameras[stored].name[0] == '\0' && _foundCameras[i].name[0] != '\0') {
      strncpy(_cameras[stored].name, _foundCameras[i].name, BLUEMAGIC_CAMERA_NAME_LENGTH);
      namesChanged = true;
    }
  }
  if (namesChanged) {
    saveCameras();
  }
  return true;
}

void BlueMagicCameraConnection::onAdvertisedDevice(BLEAdvertisedDevice &advertisedDevice) {
  BLEAddress address = advertisedDevice.getAddress();
  for (uint8_t i = 0; i < _foundCount; i++) {
    if (_foundCameras[i].address == address) {
      updateFoundCamera(_foundCameras[i], advertisedDevice);
      return;
    }
  }

  if (!advertisedDevice.haveServiceUUID() || !advertisedDevice.isAdvertisingService(BmdCameraService) || _foundCount >= BLUEMAGIC_MAX_FOUND_CAMERAS) {
    return;
  }

  FoundCamera &camera = _foundCameras[_foundCount];
  _foundCount = _foundCount + 1;
  camera.address = address;
  camera.name[0] = '\0';
  camera.rssi = -127;
  updateFoundCamera(camera, advertisedDevice);

  if (_stopAtFirstCamera) {
    advertisedDevice.getScan()->stop();
  }
}

void BlueMagicCameraConnection::updateFoundCamera(FoundCamera &camera, BLEAdvertisedDevice &advertisedDevice) {
  if (advertisedDevice.haveRSSI()) {
    camera.rssi = advertisedDevice.getRSSI();
  }
  if (advertisedDevice.haveName() && advertisedDevice.getName().length() > 0) {
    strncpy(camera.name, advertisedDevice.getName().c_str(), BLUEMAGIC_CAMERA_NAME_LENGTH);
    camera.name[BLUEMAGIC_CAMERA_NAME_LENGTH] = '\0';
  }
}

uint32_t BlueMagicCameraConnection::requestPinCode() {
  if (_cameraPinCodeCallback) {
    return _cameraPinCodeCallback(_pendingCameraName, _pendingCameraAddress);
  }
  if (_pinCodeCallback) {
    return _pinCodeCallback();
  }

  // based on a code snippet from jeppo7745 https://www.instructables.com/id/Magic-Button-4k-the-20USD-BMPCC4k-Remote/
  Serial.println("---> PLEASE ENTER 6 DIGIT PIN (end with ENTER) : ");
  uint32_t pinCode = 0;
  uint8_t digits = 0;
  while (true) {
    while (!Serial.available()) {
      vTaskDelay(1);
    }
    char ch = Serial.read();
    if (ch >= '0' && ch <= '9') {
      pinCode = pinCode * 10 + (ch - '0');
      digits++;
      Serial.print(ch);
    } else if ((ch == '\n' || ch == '\r') && digits > 0) {
      break;
    }
  }
  Serial.println();
  return pinCode;
}

uint8_t BlueMagicCameraConnection::foundCameraCount() const {
  return _foundCount;
}

String BlueMagicCameraConnection::foundCameraName(uint8_t index) const {
  if (index >= _foundCount) {
    return "";
  }
  if (_foundCameras[index].name[0] != '\0') {
    return String(_foundCameras[index].name);
  }
  int stored = findCamera(_foundCameras[index].address);
  if (stored >= 0) {
    return cameraName(stored);
  }
  return _foundCameras[index].address.toString();
}

String BlueMagicCameraConnection::foundCameraAddress(uint8_t index) const {
  return index < _foundCount ? _foundCameras[index].address.toString() : String("");
}

int BlueMagicCameraConnection::foundCameraRssi(uint8_t index) const {
  return index < _foundCount ? _foundCameras[index].rssi : 0;
}

bool BlueMagicCameraConnection::foundCameraIsStored(uint8_t index) const {
  return foundCameraStoredIndex(index) >= 0;
}

int BlueMagicCameraConnection::foundCameraStoredIndex(uint8_t index) const {
  return index < _foundCount ? findCamera(_foundCameras[index].address) : -1;
}

int BlueMagicCameraConnection::connected() const {
  return _connected;
}

bool BlueMagicCameraConnection::available() const {
  return connected() == CAMERA_CONNECTED && (_cameraControl != nullptr);
}

int BlueMagicCameraConnection::connectedIndex() const {
  return available() ? _connectedIndex : -1;
}

void BlueMagicCameraConnection::setPinCodeCallback(PinCodeCallback callback) {
  _pinCodeCallback = std::move(callback);
  _cameraPinCodeCallback = nullptr;
}

void BlueMagicCameraConnection::setPinCodeCallback(CameraPinCodeCallback callback) {
  _cameraPinCodeCallback = std::move(callback);
  _pinCodeCallback = nullptr;
}

void BlueMagicCameraConnection::setConnectingCallback(ConnectingCallback callback) {
  _connectingCallback = std::move(callback);
}

bool BlueMagicCameraConnection::waitForAuthentication() {
  unsigned long start = millis();
  while (_authenticationState == AUTHENTICATION_PENDING && _client != nullptr && _client->isConnected() && millis() - start < 35000) {
    delay(10);
  }
  bool linkUp = _client != nullptr && _client->isConnected();
  if (_authenticationState == AUTHENTICATION_SUCCEEDED && linkUp) {
    _lastConnectResult = BlueMagicConnectResult::CONNECTED;
    applyConnectionInterval();
    return true;
  }
  _lastConnectResult = (_authenticationState == AUTHENTICATION_FAILED || linkUp) ? BlueMagicConnectResult::PAIRING_FAILED : BlueMagicConnectResult::DISCONNECTED;
  return false;
}

void BlueMagicCameraConnection::setConnectResultCallback(ConnectResultCallback callback) {
  _connectResultCallback = std::move(callback);
  _connectResultReasonCallback = nullptr;
}

void BlueMagicCameraConnection::setConnectResultCallback(ConnectResultReasonCallback callback) {
  _connectResultReasonCallback = std::move(callback);
  _connectResultCallback = nullptr;
}

const char *BlueMagicConnectResultName(BlueMagicConnectResult result) {
  switch (result) {
    case BlueMagicConnectResult::CONNECTED:
      return "connected";
    case BlueMagicConnectResult::NO_CAMERA:
      return "no camera to connect to";
    case BlueMagicConnectResult::UNREACHABLE:
      return "camera not reachable";
    case BlueMagicConnectResult::NOT_A_CAMERA:
      return "not a Blackmagic camera";
    case BlueMagicConnectResult::PAIRING_FAILED:
      return "pairing failed";
    case BlueMagicConnectResult::DISCONNECTED:
      return "disconnected while connecting";
  }
  return "unknown";
}

BlueMagicConnectResult BlueMagicCameraConnection::lastConnectResult() const {
  return _lastConnectResult;
}

void BlueMagicCameraConnection::announceResult(const String &name, const String &address) {
  if (_connectResultReasonCallback) {
    _connectResultReasonCallback(name, address, _lastConnectResult);
  } else if (_connectResultCallback) {
    _connectResultCallback(name, address, _lastConnectResult == BlueMagicConnectResult::CONNECTED);
  }
}

void BlueMagicCameraConnection::announceConnecting(const String &name, const String &address) {
  _pendingCameraName = name;
  _pendingCameraAddress = address;
  if (_connectingCallback) {
    _connectingCallback(name, address);
  }
}

void BlueMagicCameraConnection::setMessageCallback(MessageCallback callback) {
  BlueMagicState::getInstance()->setMessageCallback(std::move(callback));
}

void BlueMagicCameraConnection::setConnectTimeout(uint32_t milliseconds) {
  _connectTimeout = milliseconds;
}

void BlueMagicCameraConnection::setMaxAuthFailures(uint8_t failures) {
  _maxAuthFailures = failures;
}

void BlueMagicCameraConnection::setFallbackToOtherCameras(bool enabled) {
  _fallbackToOtherCameras = enabled;
}

void BlueMagicCameraConnection::setConnectionInterval(uint16_t milliseconds) {
  _connectionInterval = milliseconds;
}

void BlueMagicCameraConnection::applyConnectionInterval() {
  if (_connectionInterval == 0) {
    return;
  }
  // units of 1.25 ms, and a supervision timeout of 4 seconds
  uint16_t interval = max(6, _connectionInterval * 4 / 5);
  _client->updateConnParams(interval, interval, 0, 400);
}

void BlueMagicCameraConnection::onAuthenticationResult(bool success, int reason, bool keyMissing) {
  _authenticationState = success ? AUTHENTICATION_SUCCEEDED : AUTHENTICATION_FAILED;
  if (!success) {
    Serial.printf("Pairing with %s failed (reason %d, 0x%x)%s.\n", _pendingCameraName.c_str(), reason, reason,
                  keyMissing ? ": the pairing keys no longer match" : "");
    Serial.printf("If the camera still lists \"%s\" as a paired device, remove it there and pair again.\n", _name.c_str());
  }

  int index = _pendingIndex;
  if (index < 0 || index >= _cameraCount) {
    return;
  }
  if (success) {
    _authFailures[index] = 0;
    return;
  }
  if (keyMissing && _authFailures[index] < 255) {
    _authFailures[index] = _authFailures[index] + 1;
  }
}

void BlueMagicCameraConnection::onCameraDisconnected() {
  setState(CAMERA_DISCONNECTED);
  _connectedIndex = -1;
  _outgoingCameraControl = nullptr;
  if (_cameraControl != nullptr) {
    _cameraControl->_cameraControl = nullptr;
  }
}

bool BlueMagicCameraConnection::connectToServer(BLEAddress address) {
  if (_client != nullptr) {
    delete _client;
  }
  if (_clientCallbacks == nullptr) {
    _clientCallbacks = new BlueMagicClientCallbacks(this);
  }
  _client = BLEDevice::createClient();
  _client->setClientCallbacks(_clientCallbacks);
  setState(CAMERA_CONNECTING);
  if (!_client->connect(address, 0xFF, _connectTimeout)) {
    Serial.println("Failed to connect to camera");
    _lastConnectResult = BlueMagicConnectResult::UNREACHABLE;
    setState(CAMERA_DISCONNECTED);
    return false;
  }

  BLERemoteService *pRemoteService = _client->getService(BmdCameraService);
  if (pRemoteService == nullptr) {
    Serial.print("Failed to find our service UUID: ");
    Serial.println(BmdCameraService.toString().c_str());
    return abortConnection(BlueMagicConnectResult::NOT_A_CAMERA);
  }

  BLERemoteCharacteristic *deviceName = pRemoteService->getCharacteristic(DeviceName);
  if (deviceName != nullptr) {
    deviceName->writeValue(_name, true);
  }

  _outgoingCameraControl = findCharacteristic(pRemoteService, OutgoingCameraControl);
  BLERemoteCharacteristic *incomingCameraControl = findCharacteristic(pRemoteService, IncomingCameraControl);
  BLERemoteCharacteristic *timecode = findCharacteristic(pRemoteService, Timecode);
  BLERemoteCharacteristic *cameraStatus = findCharacteristic(pRemoteService, CameraStatus);
  if (_outgoingCameraControl == nullptr || incomingCameraControl == nullptr || timecode == nullptr || cameraStatus == nullptr) {
    return abortConnection(BlueMagicConnectResult::NOT_A_CAMERA);
  }

  incomingCameraControl->registerForNotify(controlNotify, false);
  timecode->registerForNotify(timeCodeNotify);
  cameraStatus->registerForNotify(cameraStatusNotify);

  setState(CAMERA_CONNECTED);
  setController();
  return true;
}

BLERemoteCharacteristic *BlueMagicCameraConnection::findCharacteristic(BLERemoteService *service, BLEUUID uuid) {
  BLERemoteCharacteristic *characteristic = service->getCharacteristic(uuid);
  if (characteristic == nullptr) {
    Serial.print("Failed to find our characteristic UUID: ");
    Serial.println(uuid.toString().c_str());
  }
  return characteristic;
}

bool BlueMagicCameraConnection::abortConnection(BlueMagicConnectResult result) {
  _lastConnectResult = result;
  _client->disconnect();
  setState(CAMERA_DISCONNECTED);
  return false;
}

void BlueMagicCameraConnection::setController() {
  if (_cameraControl == nullptr) {
    _cameraControl = new BlueMagicCameraController(_outgoingCameraControl);
  } else {
    _cameraControl->_cameraControl = _outgoingCameraControl;
  }
}

void BlueMagicCameraConnection::setState(CONNECTION_STATE state) {
  _connected = state;
}

void BlueMagicCameraConnection::openPreferences() {
  _pref->begin(_name.substring(0, NVS_NS_NAME_MAX_SIZE - 1).c_str(), false);
}

void BlueMagicCameraConnection::loadCameras() {
  _cameraCount = 0;
  _useCounter = 0;
  openPreferences();
  uint8_t count = _pref->getUChar("camcount", 0);
  if (_pref->getUChar("camversion", 0) == 1 && count <= BLUEMAGIC_MAX_CAMERAS && _pref->getBytesLength("cameras") == count * sizeof(BlueMagicCameraRecord)) {
    _pref->getBytes("cameras", _cameras, count * sizeof(BlueMagicCameraRecord));
    _cameraCount = count;
    _useCounter = _pref->getULong("camuse", 0);
  }
  _pref->end();
}

void BlueMagicCameraConnection::saveCameras() {
  openPreferences();
  _pref->putUChar("camversion", 1);
  _pref->putUChar("camcount", _cameraCount);
  _pref->putULong("camuse", _useCounter);
  if (_cameraCount > 0) {
    _pref->putBytes("cameras", _cameras, _cameraCount * sizeof(BlueMagicCameraRecord));
  } else {
    _pref->remove("cameras");
  }
  _pref->end();
}

void BlueMagicCameraConnection::migrateLegacyPairing() {
  openPreferences();
  bool hasLegacy = _pref->isKey("cameraAddress") || _pref->isKey("authenticated");
  String address = _pref->getString("cameraAddress", "");
  bool authenticated = _pref->getBool("authenticated", false);
  if (hasLegacy) {
    _pref->remove("cameraAddress");
    _pref->remove("authenticated");
  }
  _pref->end();

  if (hasLegacy && authenticated && address.length() == 17 && _cameraCount == 0) {
    addCamera(BLEAddress(address), "");
  }
}

BLEAddress BlueMagicCameraConnection::cameraBLEAddress(uint8_t index) const {
  return BLEAddress(String(_cameras[index].address), _cameras[index].addressType);
}

int BlueMagicCameraConnection::findCamera(BLEAddress address) const {
  String text = address.toString();
  for (uint8_t i = 0; i < _cameraCount; i++) {
    if (text.equalsIgnoreCase(_cameras[i].address)) {
      return i;
    }
  }
  return -1;
}

int BlueMagicCameraConnection::lastUsedCamera() const {
  int result = -1;
  for (uint8_t i = 0; i < _cameraCount; i++) {
    if (result < 0 || _cameras[i].lastUsed > _cameras[result].lastUsed) {
      result = i;
    }
  }
  return result;
}

int BlueMagicCameraConnection::addCamera(BLEAddress address, const String &name) {
  int index = findCamera(address);
  if (index < 0) {
    if (_cameraCount >= BLUEMAGIC_MAX_CAMERAS) {
      return -1;
    }
    index = _cameraCount++;
    BlueMagicCameraRecord &record = _cameras[index];
    memset(&record, 0, sizeof(record));
    strncpy(record.address, address.toString().c_str(), sizeof(record.address) - 1);
    record.addressType = address.getType();
    strncpy(record.name, name.c_str(), BLUEMAGIC_CAMERA_NAME_LENGTH);
  }
  markUsed(index);
  return index;
}

void BlueMagicCameraConnection::markUsed(uint8_t index) {
  if (_cameras[index].lastUsed != 0 && _cameras[index].lastUsed == _useCounter) {
    return;
  }
  _cameras[index].lastUsed = ++_useCounter;
  saveCameras();
}

BlueMagicCameraController *BlueMagicCameraConnection::connect() {
  if (available()) {
    _lastConnectResult = BlueMagicConnectResult::CONNECTED;
    return _cameraControl;
  }

  if (_cameraCount == 0) {
    scan(true, 5);
    if (_foundCount == 0) {
      _lastConnectResult = BlueMagicConnectResult::NO_CAMERA;
      return nullptr;
    }
    return pair(0);
  }

  int last = lastUsedCamera();
  if (!_fallbackToOtherCameras || _cameraCount < 2) {
    return connectToCamera(last) ? _cameraControl : nullptr;
  }

  runScan(true, 3, false);
  bool lastInRange = false;
  bool storedInRange = false;
  for (uint8_t i = 0; i < _foundCount; i++) {
    int stored = findCamera(_foundCameras[i].address);
    lastInRange |= stored == last;
    storedInRange |= stored >= 0;
  }

  if ((lastInRange || !storedInRange) && connectToCamera(last)) {
    return _cameraControl;
  }

  for (uint8_t i = 0; i < _foundCount; i++) {
    int stored = findCamera(_foundCameras[i].address);
    if (stored >= 0 && stored != last && connectToCamera(stored)) {
      return _cameraControl;
    }
  }

  return nullptr;
}

BlueMagicCameraController *BlueMagicCameraConnection::connect(uint8_t index) {
  if (index >= _cameraCount) {
    _lastConnectResult = BlueMagicConnectResult::NO_CAMERA;
    return nullptr;
  }
  if (available() && _connectedIndex == index) {
    _lastConnectResult = BlueMagicConnectResult::CONNECTED;
    return _cameraControl;
  }
  return connectToCamera(index) ? _cameraControl : nullptr;
}

void BlueMagicCameraConnection::disconnect() {
  if (_client != nullptr && _client->isConnected()) {
    _client->disconnect();
    unsigned long start = millis();
    while (_client->isConnected() && millis() - start < 2000) {
      delay(10);
    }
  }
  onCameraDisconnected();
}

BlueMagicCameraController *BlueMagicCameraConnection::pair(uint8_t foundIndex) {
  if (foundIndex >= _foundCount) {
    _lastConnectResult = BlueMagicConnectResult::NO_CAMERA;
    return nullptr;
  }
  FoundCamera camera = _foundCameras[foundIndex];

  int stored = findCamera(camera.address);
  if (stored >= 0) {
    return connectToCamera(stored) ? _cameraControl : nullptr;
  }

  if (connected() != CAMERA_DISCONNECTED) {
    disconnect();
  }

  if (_cameraCount >= BLUEMAGIC_MAX_CAMERAS) {
    int oldest = leastRecentlyUsedCamera();
    Serial.print("Camera list full, forgetting: ");
    Serial.println(cameraName(oldest));
    forgetCamera(oldest);
  }

  BlueMagicState::getInstance()->reset();
  _pendingIndex = -1;
  announceConnecting(camera.name[0] != '\0' ? String(camera.name) : camera.address.toString(), camera.address.toString());
  _authenticationState = AUTHENTICATION_PENDING;
  if (!connectToServer(camera.address) || !waitForAuthentication()) {
    disconnect();
    announceResult(_pendingCameraName, _pendingCameraAddress);
    return nullptr;
  }

  String name = String(camera.name);
  if (name.length() == 0) {
    name = readCameraName();
  }
  _connectedIndex = addCamera(camera.address, name);
  if (_connectedIndex >= 0) {
    _authFailures[_connectedIndex] = 0;
  }
  _pendingIndex = _connectedIndex;
  announceResult(_connectedIndex >= 0 ? cameraName(_connectedIndex) : _pendingCameraName, _pendingCameraAddress);
  return _cameraControl;
}

bool BlueMagicCameraConnection::connectToCamera(uint8_t index) {
  if (index >= _cameraCount) {
    _lastConnectResult = BlueMagicConnectResult::NO_CAMERA;
    return false;
  }
  if (connected() != CAMERA_DISCONNECTED) {
    disconnect();
  }
  if (_maxAuthFailures > 0 && _authFailures[index] >= _maxAuthFailures) {
    Serial.print("Pairing again with camera: ");
    Serial.println(cameraName(index));
    removeBond(index);
    _authFailures[index] = 0;
  }
  BlueMagicState::getInstance()->reset();
  _pendingIndex = index;
  announceConnecting(cameraName(index), cameraAddress(index));
  _authenticationState = AUTHENTICATION_PENDING;
  if (!connectToServer(cameraBLEAddress(index)) || !waitForAuthentication()) {
    disconnect();
    announceResult(_pendingCameraName, _pendingCameraAddress);
    return false;
  }
  if (_cameras[index].name[0] == '\0') {
    String name = readCameraName();
    if (name.length() > 0) {
      strncpy(_cameras[index].name, name.c_str(), BLUEMAGIC_CAMERA_NAME_LENGTH);
      saveCameras();
    }
  }
  _connectedIndex = index;
  markUsed(index);
  announceResult(cameraName(index), cameraAddress(index));
  return true;
}

String BlueMagicCameraConnection::readCameraName() {
  if (_client == nullptr || !_client->isConnected()) {
    return "";
  }
  BLERemoteService *service = _client->getService(BLEUUID((uint16_t)0x1800));
  if (service == nullptr) {
    return "";
  }
  BLERemoteCharacteristic *characteristic = service->getCharacteristic(BLEUUID((uint16_t)0x2A00));
  if (characteristic == nullptr || !characteristic->canRead()) {
    return "";
  }
  String name = characteristic->readValue();
  name.trim();
  return name;
}

int BlueMagicCameraConnection::leastRecentlyUsedCamera() const {
  int result = -1;
  for (uint8_t i = 0; i < _cameraCount; i++) {
    if (i != _connectedIndex && (result < 0 || _cameras[i].lastUsed < _cameras[result].lastUsed)) {
      result = i;
    }
  }
  return result < 0 ? 0 : result;
}

uint8_t BlueMagicCameraConnection::cameraCount() const {
  return _cameraCount;
}

String BlueMagicCameraConnection::cameraName(uint8_t index) const {
  if (index >= _cameraCount) {
    return "";
  }
  if (_cameras[index].name[0] != '\0') {
    return String(_cameras[index].name);
  }
  return String(_cameras[index].address);
}

String BlueMagicCameraConnection::cameraAddress(uint8_t index) const {
  return index < _cameraCount ? String(_cameras[index].address) : String("");
}

bool BlueMagicCameraConnection::renameCamera(uint8_t index, const String &name) {
  if (index >= _cameraCount) {
    return false;
  }
  memset(_cameras[index].name, 0, sizeof(_cameras[index].name));
  strncpy(_cameras[index].name, name.c_str(), BLUEMAGIC_CAMERA_NAME_LENGTH);
  saveCameras();
  return true;
}

void BlueMagicCameraConnection::forgetCamera(uint8_t index) {
  if (index >= _cameraCount) {
    return;
  }
  if (_connectedIndex == index) {
    disconnect();
  }
  removeBond(index);

  for (uint8_t i = index; i + 1 < _cameraCount; i++) {
    _cameras[i] = _cameras[i + 1];
    _authFailures[i] = _authFailures[i + 1];
  }
  _cameraCount--;
  _authFailures[_cameraCount] = 0;
  _pendingIndex = -1;
  if (_connectedIndex > index) {
    _connectedIndex--;
  }
  saveCameras();
}

void BlueMagicCameraConnection::removeBond(uint8_t index) {
  BLEAddress address = cameraBLEAddress(index);
#if defined(CONFIG_BLUEDROID_ENABLED)
  esp_ble_remove_bond_device(address.getNative());
#else
  ble_addr_t peer;
  peer.type = _cameras[index].addressType;
  memcpy(peer.val, address.getNative(), sizeof(peer.val));
  ble_store_util_delete_peer(&peer);
#endif
}

bool BlueMagicCameraConnection::clearPairing() {
  if (!_init) {
    log_w("ignored, call begin() first");
    return false;
  }
  if (connected() != CAMERA_DISCONNECTED) {
    disconnect();
  }
#if defined(CONFIG_BLUEDROID_ENABLED)
  int dev_num = esp_ble_get_bond_device_num();
  if (dev_num > 0) {
    std::vector<esp_ble_bond_dev_t> dev_list(dev_num);
    esp_ble_get_bond_device_list(&dev_num, dev_list.data());
    for (int i = 0; i < dev_num; i++) {
      esp_ble_remove_bond_device(dev_list[i].bd_addr);
    }
  }
#else
  ble_store_clear();
#endif
  _cameraCount = 0;
  for (uint8_t i = 0; i < BLUEMAGIC_MAX_CAMERAS; i++) {
    _authFailures[i] = 0;
  }
  _pendingIndex = -1;
  saveCameras();
  return true;
}
