#include <BlueMagic32.h>

// Serial monitor commands (115200 baud, newline line ending):
//   s      scan for cameras
//   l      list stored cameras
//   p<n>   pair found camera n (number from the scan results)
//   c      connect to the last used camera
//   c<n>   connect to stored camera n (number from the stored list)
//   f<n>   forget stored camera n (number from the stored list)
//   r      toggle recording
//   d      disconnect
//   x      forget all cameras

const char *deviceName = "BlueMagic32";

uint32_t readPin(const String &cameraName, const String &cameraAddress) {
  Serial.printf("Enter the 6 digit PIN shown on %s (%s): ", cameraName.c_str(), cameraAddress.c_str());
  uint32_t pin = 0;
  uint8_t digits = 0;
  while (true) {
    while (!Serial.available()) {
      delay(1);
    }
    char ch = Serial.read();
    if (ch >= '0' && ch <= '9') {
      pin = pin * 10 + (ch - '0');
      digits++;
      Serial.print(ch);
    } else if ((ch == '\n' || ch == '\r') && digits > 0) {
      break;
    }
  }
  Serial.println();
  return pin;
}

void printHelp() {
  Serial.println("Commands:");
  Serial.println("  s     scan for cameras");
  Serial.println("  l     list stored cameras");
  Serial.println("  p<n>  pair found camera n (number from the scan results)");
  Serial.println("  c     connect to the last used camera");
  Serial.println("  c<n>  connect to stored camera n (number from the stored list)");
  Serial.println("  f<n>  forget stored camera n (number from the stored list)");
  Serial.println("  r     toggle recording");
  Serial.println("  d     disconnect");
  Serial.println("  x     forget all cameras");
}

void listStored() {
  Serial.printf("%d stored camera(s):\n", BMDConnection.cameraCount());
  for (int i = 0; i < BMDConnection.cameraCount(); i++) {
    Serial.printf("  %d: %s (%s)%s\n", i, BMDConnection.cameraName(i).c_str(), BMDConnection.cameraAddress(i).c_str(),
                  BMDConnection.connectedIndex() == i ? " - connected" : "");
  }
}

void scan() {
  Serial.println("Scanning...");
  int found = BMDConnection.scanForCameras(5);
  Serial.printf("%d camera(s) found:\n", found);
  for (int i = 0; i < found; i++) {
    Serial.printf("  %d: %s (%s) %d dBm", i, BMDConnection.foundCameraName(i).c_str(), BMDConnection.foundCameraAddress(i).c_str(),
                  BMDConnection.foundCameraRssi(i));
    int stored = BMDConnection.foundCameraStoredIndex(i);
    if (stored >= 0) {
      Serial.printf(" - stored as camera %d", stored);
    }
    Serial.println();
  }
}

void connecting(const String &cameraName, const String &cameraAddress) {
  Serial.printf("Connecting to %s (%s)...\n", cameraName.c_str(), cameraAddress.c_str());
}

void connectResult(const String &cameraName, const String &cameraAddress, BlueMagicConnectResult result) {
  if (result == BlueMagicConnectResult::CONNECTED) {
    Serial.printf("Connected to %s (stored camera %d)\n", cameraName.c_str(), BMDConnection.connectedIndex());
  } else {
    Serial.printf("Could not connect to %s: %s\n", cameraName.c_str(), BlueMagicConnectResultName(result));
  }
}

bool isFoundCamera(int index) {
  if (index >= 0 && index < BMDConnection.foundCameraCount()) {
    return true;
  }
  Serial.printf("No found camera %d (%d found, use s to scan)\n", index, BMDConnection.foundCameraCount());
  return false;
}

bool isStoredCamera(int index) {
  if (index >= 0 && index < BMDConnection.cameraCount()) {
    return true;
  }
  Serial.printf("No stored camera %d (%d stored, use l to list them)\n", index, BMDConnection.cameraCount());
  return false;
}

void remindCameraPairing() {
  Serial.printf("Also remove \"%s\" from the paired devices on the camera, otherwise pairing again fails.\n", deviceName);
}

void report(BlueMagicCameraController *control) {
  if (control != nullptr) {
    BMDControl = control;
  } else {
    Serial.println("No camera connected");
  }
}

void setup() {
  Serial.begin(115200);
  BMDConnection.setPinCodeCallback(readPin);
  BMDConnection.setConnectingCallback(connecting);
  BMDConnection.setConnectResultCallback(connectResult);
  BMDConnection.begin(deviceName);
  listStored();
  printHelp();
}

void loop() {
  if (!Serial.available()) {
    return;
  }

  String line = Serial.readStringUntil('\n');
  line.trim();
  if (line.length() == 0) {
    return;
  }
  char command = line.charAt(0);
  int index = line.substring(1).toInt();

  switch (command) {
    case 's':
      scan();
      break;
    case 'l':
      listStored();
      break;
    case 'p':
      if (isFoundCamera(index)) {
        report(BMDConnection.pair(index));
      }
      break;
    case 'c':
      if (line.length() == 1) {
        report(BMDConnection.connect());
      } else if (isStoredCamera(index)) {
        report(BMDConnection.connect(index));
      }
      break;
    case 'f':
      if (isStoredCamera(index)) {
        BMDConnection.forgetCamera(index);
        remindCameraPairing();
        listStored();
      }
      break;
    case 'r':
      if (BMDConnection.available()) {
        BMDControl->toggleRecording();
      } else {
        Serial.println("Not connected");
      }
      break;
    case 'd':
      BMDConnection.disconnect();
      Serial.println("Disconnected");
      break;
    case 'x':
      BMDConnection.clearPairing();
      remindCameraPairing();
      listStored();
      break;
    default:
      printHelp();
  }
}
