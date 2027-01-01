# BlueMagic32

![](https://img.shields.io/badge/Version-1.2.0-green.svg) ![](https://img.shields.io/badge/BlackmagicCameraControl-1.3-green.svg) ![](https://img.shields.io/badge/arduino--esp32-3.x-green.svg)

Arduino ESP32 Library for connecting to Blackmagic Cameras using Bluetooth Low Energy.

Control/Read camera parameters like Recording, Focus, Aperture, Shutter Angle, White balance, etc...

#### Tested With Blackmagic Pocket Cinema Camera 4K, Pocket Cinema Camera 6K and PYXIS 6K

# Background

[This project's roots start way back in January 2019](https://forum.blackmagicdesign.com/viewtopic.php?f=2&t=82040#p473595)

Bluetooth Camera control apps are great! but whether you need a physical/tactile button as a record trigger to use on your rig or you're creating your own custom camera control solution, apps can have their limits. But no more!

ESP32 is a micro-controller from Espressif that can be found in lots of low-cost / pre-made designs and has features like WiFi and Bluetooth!

This library should work with virtually any ESP32 device, but for those stepping into the scene for the first time I would highly recommend the [M5StickC](https://m5stack.com/products/stick-c) as this development device comes with a builtin display, buttons, battery and lots more!

[![Early Demo](https://i.vimeocdn.com/video/835307994-15ec876a9098c07fe9444ae9f01e86f0136dbbaa29adf732a05264fbdab01533-d?mw=1700&mh=956&q=70)](https://vimeo.com/376290054)


![esp32](docs/devices.jpg)

# Getting Started

## Installation

### Video

Demonstration of how to install all the required software components and simple real world demo.

[![Install + Usage Demo](https://i.vimeocdn.com/video/848581621-28580adffc5412a29420a32fc0070ae7e90a2ceac4e7a4f7e02ae12443ba31c1-d?mw=1700&mh=956&q=70)](https://vimeo.com/386151760)


### Prerequisites

You will need to install these software packages first. Get the latest version of the Arduino IDE ( version 1.8 or later ) and the ESP32 Arduino library ( version 3.0 or later ). Boards with Bluetooth Low Energy are supported: ESP32, ESP32-S3, ESP32-C3, ESP32-C5, ESP32-C6 and ESP32-H2. Below are download links / guides on how to install them.

- [Arduino IDE](https://www.arduino.cc/en/main/software)

- [ESP32 Arduino Library](https://github.com/espressif/arduino-esp32/blob/master/docs/arduino-ide/boards_manager.md)

If using an M5StickC you also need to install their library:

- [M5StickC Library](https://github.com/m5stack/M5StickC)

### Installing BlueMagic32

Download this repository as a .zip file and add it to the Arduino Library.

In the Arduino IDE in the toolbar go to:

- _Sketch > Include Library > Add .ZIP Library_

## Usage

#### Setup & First Connection

Include the library in your sketch

```
#include <BlueMagic32.h>
```

Create a connection with a device name ( here we use "BlueMagic32" it will show up as the device connected to the camera.) and get the controller object, this should be done in your setup(). We also start Serial here for later use.

```
void setup() {

    Serial.begin(115200);
    BMDConnection.begin("BlueMagic32");
    BMDControl = BMDConnection.connect();

}
```

Upon your first connection, you will need to enter the passcode displayed on your camera. To do this we will open the built in Serial Monitor by going to:

- _Tools > Serial Monitor_

Make sure the baud rate is the same as what we have declared in the setup(), which in this case is: 115200

- _115200 baud_

Now also make sure line ending is set to: Newline

- _Newline_

When the camera displays the passcode, enter that code into the input box at the top and click send. Afterwards the ESP32 and the camera should now be bonded and will remember each other, so when you reboot/ power cycle your ESP32 it will autoconnect to the camera.

#### Write Settings

Upon successful connection, we can now use the controller like this:

we use the **available()** method to make sure we only read/write when a successful connection is established. Any calls to BMDControl should be wrapped in this method to make sure it is safe to call.

```
if (BMDConnection.available()) {

    // Starts recording
    BMDControl->record(true);

    // Sets ISO to 1250
    BMDControl->iso(1250);

    // Sets absolute focus, 0.0 near -> 1.0 far
    BMDControl->focus(0.5);

    // Moves the focus 0.1 farther from where it is now, also after autofocus
    BMDControl->offsetFocus(0.1);

    // Sets the aperture, 0.0 is wide open -> 1.0 is the smallest opening
    BMDControl->aperture(0.0);

    // Sets white balance to 5600k and tint to 0
    BMDControl->whiteBalance(5600, 0);

}
```

#### Read Settings

To read camera settings live, we can use the **changed()** method to only update our variables when the camera settings change:

```
if(BMDControl->changed()){

    // Get recording state
    bool recording = BMDControl->isRecording();

    // Get the current shutter setting ( as shutter angle ), getShutterSpeed() gives 50 for 1/50
    float shutter = BMDControl->getShutter();

    // Get the current frame rate setting
    int frameRate = BMDControl->getFrameRate();

    // Get the focus distance of the lens as text, for example "1848mm", "510mm to 540mm" or "Inf".
    // Not every lens reports it.
    String distance = BMDControl->getLensDistance();

    // Get the current iso setting
    int iso = BMDControl->getIso();

}
```

#### Timecode

To get live timecode:

```
// Get the current timecode as a string
String tc = BMDControl->timecode();

// Get the current timecode as a number
long tc = BMDControl->timecodeRaw();
```

#### Custom Commands

For advanced users, you can use the **custom()** method to send your own data array for camera control:

```
// send the start recording command
uint8_t data[12] = {255, 5, 0, 0, 10, 1, 1, 0, 2, 0, 0, 0};
BMDControl->custom(data, 12);
```

The first byte of a command is the destination camera number; 255 addresses all cameras. The built-in commands use 255 unless you set another number with `BMDControl->setCamera(n)`. Data sent with **custom()** is sent unchanged.

To see every message, also those the library does not use, set a callback before `connect()`. It receives the messages of the camera (`SETTINGS`, `TIMECODE`, `STATUS`) and the commands that are sent (`COMMAND`, `COMMAND_FAILED`):

```
BMDConnection.setMessageCallback([](BlueMagicMessage type, const uint8_t *data, size_t length) {
    // called from the Bluetooth task: store the data and return quickly
});
```

#### Connection Management

`connect()` pairs the first camera it finds the first time and afterwards reconnects to the most recently used camera. To also try the other stored cameras in range when that camera is not reachable, enable the fallback:

```
BMDConnection.setFallbackToOtherCameras(true);
```

With the fallback enabled, `connect()` first scans for 3 seconds. A camera that is not in range is skipped, so a switched-off camera does not cost a full connection timeout; if no stored camera is found, the most recently used one is tried anyway.

`setConnectTimeout(ms)` limits how long the ESP32 waits for a camera that does not answer, 10 seconds by default.

`setConnectionInterval(ms)` sets how often the ESP32 and the camera exchange messages. Most commands wait for two exchanges, so a short interval makes continuous adjustments smoother, at the cost of some power. The shortest interval is 7.5 ms; use 8 for that. Call it before `connect()`. By default the core chooses it, 30 to 50 ms with NimBLE.

#### Multiple Cameras

Several cameras can be stored: 3 on ESP32-S3/C3/C5/C6/H2 and 8 on the original ESP32. When the list is full, pairing a new camera forgets the least recently used one.

```
int found = BMDConnection.scanForCameras(5);      // scan for 5 seconds
for (int i = 0; i < found; i++) {
    Serial.println(BMDConnection.foundCameraName(i));
}
BMDControl = BMDConnection.pair(0);                // pair and store found camera 0

BMDControl = BMDConnection.connect(1);             // connect to stored camera 1
BMDConnection.forgetCamera(1);                     // forget stored camera 1
```

The controller object stays the same when switching cameras.

The cameras are stored under the name that you pass to `begin()`, so they are gone after choosing another name. To keep them, give the storage its own name of at most 15 characters before `begin()`:

```
BMDConnection.setStorageName("MyCameras");
BMDConnection.begin("My Remote");
```

To show which camera asks for its PIN, for example on a display, set a callback before `begin()`:

```
BMDConnection.setPinCodeCallback([](const String &name, const String &address) -> uint32_t {
    return readPinFromButtons(name);
});
```

To show which camera the ESP32 is connecting to, also while `connect()` tries the other stored cameras, set a connecting callback:

```
BMDConnection.setConnectingCallback([](const String &name, const String &address) {
    Serial.printf("Connecting to %s...\n", name.c_str());
});
```

To report whether each attempt succeeded, set a connect result callback:

```
BMDConnection.setConnectResultCallback([](const String &name, const String &address, bool connected) {
    Serial.printf("%s %s\n", connected ? "Connected to" : "Could not connect to", name.c_str());
});
```

To know why an attempt failed, use the variant that passes the result, or call `lastConnectResult()` after `connect()`, `connect(index)` or `pair()`:

```
BMDConnection.setConnectResultCallback([](const String &name, const String &address, BlueMagicConnectResult result) {
    Serial.printf("%s: %s\n", name.c_str(), BlueMagicConnectResultName(result));
});
```

| Result | Meaning |
| --- | --- |
| `CONNECTED` | Connected and paired |
| `NO_CAMERA` | No stored or found camera to connect to |
| `UNREACHABLE` | The camera did not answer: switched off, out of range or connected to another device |
| `NOT_A_CAMERA` | The device has no Blackmagic camera service |
| `PAIRING_FAILED` | Pairing or encryption failed or did not finish, for example because the camera still has an old pairing |
| `DISCONNECTED` | The connection dropped while connecting |

When a camera no longer knows the ESP32 (its pairing was removed on the camera), the ESP32 pairs again after 3 failed attempts. Change this with `setMaxAuthFailures(n)`; 0 disables it.

To forget all cameras call `BMDConnection.clearPairing();` and clear the paired devices on your cameras.

## API Reference

#### Connection Methods

```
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
  int connectedRssi() const; // signal strength in dBm, 0 when it is not known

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
```

#### Controller Methods

```
  bool changed();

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


  // for advanced users looking to see raw data streaming from the ble characteristics, use these methods:

  bool settingsChanged();
  uint8_t *settingsData();
  size_t settingsDataLength() const;

  bool timecodeChanged();
  uint8_t *timecodeData();
  size_t timecodeDataLength() const;

  bool statusChanged();
  uint8_t *statusData();
  size_t statusDataLength() const;

```

## Examples

Included in the library are a couple of basic examples to get you up and running. These are located in the examples folder and can be found in the Arduino IDE by going to:

- _File > Examples > BlueMagic32_

Open them, adjust your board settings and upload!

### Basic Remote Trigger

Start/Stop recording using the built-in boot button.

![basic-trigger](docs/basic.jpg)

### Multi Camera

Scan, pair, switch between and forget cameras from the Serial Monitor.

### M5StickC Trigger with Timecode

Start/Stop recording using the builtin button with live timecode display.

![timecode-trigger](docs/timecode.jpg)

### M5StickC Settings Display

Display live camera settings on the builtin screen.

![settings](docs/settings.jpg)

# Donation

If this project helped you and you want support more cool projects like it:

[![paypal](https://www.paypalobjects.com/en_US/i/btn/btn_donateCC_LG.gif)](https://www.paypal.com/cgi-bin/webscr?cmd=_s-xclick&hosted_button_id=ZDU59MDJ3VXF6&source=url)

# Acknowledgments

- BlackMagic Design's awesome [SDK](https://www.blackmagicdesign.com/developer/product/camera)!
- [nkolban](https://github.com/nkolban/esp32-snippets/tree/master/cpp_utils/tests/BLETests/Arduino) BLE examples
