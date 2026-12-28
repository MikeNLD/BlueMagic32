// Tests reading and sending messages with the logs of real cameras in the folder messages.
//
// Every line of a log has a time in ms, a type (C = settings, T = timecode, S = status, > = sent) and the bytes.
// The test decodes the messages without the library and compares the result with the library after every message.
//
// Run it in this folder:
//   g++ -std=c++17 -fsanitize=address,undefined -I. -I../../src test_messages.cpp ../../src/BlueMagicMessages.cpp
//     ../../src/BlueMagicState.cpp ../../src/BlueMagicCameraController.cpp -o test_messages
//   ./test_messages messages/*.txt

#include <cstdlib>
#include <fstream>
#include <functional>
#include <map>
#include <sstream>

#include "BLEDevice.h"

// The controller is normally created by the connection
class BlueMagicCameraConnection;
#define private public
#include "BlueMagicCameraController.h"
#undef private
#include "BlueMagicMessages.h"

using Bytes = std::vector<uint8_t>;

static int failures = 0;
static int checks = 0;

static void check(const std::string &name, double value, double expected, double tolerance = 0.011) {
  checks++;
  if (std::fabs(value - expected) > tolerance) {
    failures++;
    printf("FAIL %s: %g instead of %g\n", name.c_str(), value, expected);
  }
}

static Bytes fromHex(const std::string &text) {
  Bytes bytes;
  for (size_t i = 0; i + 1 < text.length(); i += 2) {
    bytes.push_back(strtol(text.substr(i, 2).c_str(), nullptr, 16));
  }
  return bytes;
}

static std::string toHex(const Bytes &bytes) {
  std::string text;
  char hex[3];
  for (uint8_t byte : bytes) {
    snprintf(hex, sizeof(hex), "%02X", byte);
    text += hex;
  }
  return text;
}

static void read(char type, const Bytes &message) {
  if (type == 'C') {
    BlueMagicMessages::readSettings(message.data(), message.size());
  } else if (type == 'T') {
    BlueMagicMessages::readTimecode(message.data(), message.size());
  } else if (type == 'S') {
    BlueMagicMessages::readStatus(message.data(), message.size());
  }
}

// ===================== Decoding without the library =====================

// Last values of every setting, by category and parameter
static std::map<std::pair<int, int>, std::vector<double>> camera;

static std::vector<double> decode(const Bytes &message) {
  std::vector<double> values;
  int type = message[6];
  size_t size = type == 2 || type == 128 ? 2 : type == 3 ? 4
                                                         : 1;
  for (size_t i = 8; i + size <= message.size(); i += size) {
    int32_t value = 0;
    for (size_t b = 0; b < size; b++) {
      value |= message[i + b] << (8 * b);
    }
    if (size < 4) {
      int shift = 32 - 8 * size;
      value = static_cast<int32_t>(static_cast<uint32_t>(value) << shift) >> shift;
    }
    values.push_back(type == 128 ? value / 2048.0 : value);
  }
  return values;
}

static double cameraValue(int category, int parameter, size_t index = 0) {
  auto entry = camera.find({ category, parameter });
  return entry == camera.end() || entry->second.size() <= index ? 0 : entry->second[index];
}

static void compareWithCamera(const BlueMagicCameraController &control, const std::string &message) {
  auto compare = [&](const char *name, double value, double expected) {
    check(std::string(name) + " after " + message, value, expected);
  };
  if (camera.count({ 0, 2 })) {
    compare("getAperture", control.getAperture(), std::sqrt(std::pow(2, cameraValue(0, 2))));
  }
  compare("getZoom", control.getZoom(), cameraValue(0, 7));
  compare("getWhiteBalance", control.getWhiteBalance(), cameraValue(1, 2, 0));
  compare("getTint", control.getTint(), cameraValue(1, 2, 1));
  compare("getFrameRate", control.getFrameRate(), cameraValue(1, 9, 0));
  compare("getSensorFrameRate", control.getSensorFrameRate(), cameraValue(1, 9, 1));
  compare("getFrameWidth", control.getFrameWidth(), cameraValue(1, 9, 2));
  compare("getFrameHeight", control.getFrameHeight(), cameraValue(1, 9, 3));
  compare("getFormatFlags", control.getFormatFlags(), cameraValue(1, 9, 4));
  compare("getIso", control.getIso(), cameraValue(1, 14));
  compare("getCodecType", control.getCodecType(), cameraValue(10, 0, 0));
  compare("getCodecQuality", control.getCodecQuality(), cameraValue(10, 0, 1));
  compare("getTransportMode", control.getTransportMode(), cameraValue(10, 1));
  compare("isRecording", control.isRecording(), cameraValue(10, 1) == 2);
  compare("isPlaying", control.isPlaying(), cameraValue(10, 1) == 1);

  // The camera sends the shutter as angle (1.11) or as speed (1.12), the last one counts
  bool offSpeed = static_cast<int>(cameraValue(1, 9, 4)) & 4;
  double frameRate = cameraValue(1, 9, offSpeed ? 1 : 0);
  double angle = cameraValue(1, 11) / 100;
  double speed = cameraValue(1, 12);
  if (frameRate > 0 && (angle > 0 || speed > 0)) {
    compare("getShutter", control.getShutter(), speed > 0 ? 360 * frameRate / speed : angle);
    compare("getShutterSpeed", control.getShutterSpeed(), speed > 0 ? speed : 360 * frameRate / angle);
  }
}

// ===================== Tests =====================

static void replay(const char *file, BlueMagicCameraController &control) {
  std::ifstream log(file);
  std::string line;
  std::map<char, int> count;
  int recordings = 0;
  bool wasRecording = false;
  BlueMagicState::getInstance()->reset();
  camera.clear();

  while (std::getline(log, line)) {
    std::istringstream fields(line);
    long time;
    char type;
    std::string hex;
    if (!(fields >> time >> type >> hex)) {
      continue;
    }
    Bytes message = fromHex(hex);
    count[type]++;
    if (type == 'C' && message.size() >= 8) {
      std::pair<int, int> setting(message[4], message[5]);
      camera[setting] = decode(message);
      if (setting == std::make_pair(1, 11)) {
        camera.erase({ 1, 12 });
      }
    }
    read(type, message);
    if (type == 'C') {
      compareWithCamera(control, hex);
      if (message[4] == 12 && message[5] == 12) {
        checks++;
        std::string distance(message.begin() + 8, message.end());
        if (control.getLensDistance() != distance.c_str()) {
          failures++;
          printf("FAIL getLensDistance: %s instead of %s\n", control.getLensDistance().c_str(), distance.c_str());
        }
      }
      recordings += control.isRecording() && !wasRecording;
      wasRecording = control.isRecording();
    } else if (type == 'T') {
      const uint8_t *end = message.data() + message.size();
      char text[12];
      snprintf(text, sizeof(text), "%02X:%02X:%02X:%02X", end[-1], end[-2], end[-3], end[-4]);
      checks++;
      if (control.timecode() != text) {
        failures++;
        printf("FAIL timecode: %s instead of %s\n", control.timecode().c_str(), text);
      }
    } else if (type == 'S') {
      check("getCameraStatus", control.getCameraStatus(), message[0]);
    }
  }
  check(std::string("The log has messages: ") + file, count['C'] > 0, 1);
  printf("%s: %d settings, %d timecodes, %d recordings\n", file, count['C'], count['T'], recordings);
}

// These bytes were accepted by a real camera, see the lines with > in the logs
static void testCommands(BlueMagicCameraController &control, BLERemoteCharacteristic &characteristic) {
  auto expect = [&](const char *name, const std::function<void()> &send, const std::string &expected) {
    characteristic.sent.clear();
    send();
    checks++;
    if (toHex(characteristic.sent) != expected) {
      failures++;
      printf("FAIL %s: sent %s instead of %s\n", name, toHex(characteristic.sent).c_str(), expected.c_str());
    }
  };
  BlueMagicState::getInstance()->reset();
  read('C', fromHex("FF0E00000109020219001900A017500D1000"));  // 25 fps, 6048 x 3408

  expect("iso", [&] {
    control.iso(2000);
  },
         "FF080000010E0300D0070000");
  expect("whiteBalance", [&] {
    control.whiteBalance(7500, -20);
  },
         "FF080000010202004C1DECFF");
  expect("autoWhiteBalance", [&] {
    control.autoWhiteBalance();
  },
         "FF04000001030000");
  expect("shutterAngle", [&] {
    control.shutterAngle(172.8);
  },
         "FF080000010B030080430000");
  expect("shutterSpeed", [&] {
    control.shutterSpeed(100);
  },
         "FF080000010C030064000000");
  expect("autoExposureMode", [&] {
    control.autoExposureMode(3);
  },
         "FF050000010A010003000000");
  expect("aperture", [&] {
    control.aperture(0.5);
  },
         "FF06000000038000FF030000");
  expect("autoAperture", [&] {
    control.autoAperture();
  },
         "FF04000000050000");
  expect("focus", [&] {
    control.focus(0.6);
  },
         "FF06000000008000CC040000");
  expect("offsetFocus forward", [&] {
    control.offsetFocus(0.1);
  },
         "FF06000000008001CD000000");
  expect("offsetFocus back", [&] {
    control.offsetFocus(-0.1);
  },
         "FF0600000000800133FF0000");
  expect("instantAutoFocus", [&] {
    control.instantAutoFocus();
  },
         "FF04000000010000");
  expect("codec", [&] {
    control.codec(BRAW, BRAW_Q3);
  },
         "FF0600000A00010003080000");
  expect("frameRate", [&] {
    control.frameRate(24);
  },
         "FF0E00000109020018001900A017500D10000000");
  expect("resolution", [&] {
    control.resolution(6048, 2520);
  },
         "FF0E00000109020019001900A017D80910000000");
  expect("record", [&] {
    control.record(true);
  },
         "FF0500000A01010002000000");
  expect("play", [&] {
    control.play(true);
  },
         "FF0500000A01010001000000");
  expect("preview", [&] {
    control.preview(true);
  },
         "FF0500000A01010000000000");
  expect("setCamera", [&] {
    control.setCamera(1);
    control.iso(1000);
    control.setCamera(255);
  },
         "01080000010E0300E8030000");

  // The camera needs the off-speed flag (4) for another sensor frame rate
  expect("sensorFrameRate", [&] {
    control.sensorFrameRate(48);
  },
         "FF0E00000109020019003000A017500D14000000");
  expect("sensorFrameRate of the project", [&] {
    control.sensorFrameRate(25);
  },
         "FF0E00000109020019001900A017500D10000000");

  // toggleRecording() depends on what the camera reports, also with one or three storage slots
  read('C', fromHex("FF0A00000A010102020010000003"));
  expect("toggleRecording stops", [&] {
    control.toggleRecording();
  },
         "FF0500000A01010000000000");
  read('C', fromHex("FF0800000A01010200000001"));
  expect("toggleRecording starts", [&] {
    control.toggleRecording();
  },
         "FF0500000A01010002000000");
}

static void testSpecialValues(BlueMagicCameraController &control) {
  BlueMagicState::getInstance()->reset();
  read('C', fromHex("FF06000000028002D1FE"));
  check("aperture f/0.95", control.getAperture(), 0.95);
  read('C', fromHex("FF080000010E030200900100"));
  check("ISO 102400", control.getIso(), 102400);
  read('C', fromHex("FF0500000006000200"));
  check("OIS off", control.getOis(), 0);
  read('C', fromHex("FF06000000008002CC04"));
  check("focus 0.6", control.getFocus(), 0.6);

  control.changed();
  check("changed() is reset by reading it", control.changed(), 0);
  read('C', fromHex("FF080000010E030290010000"));
  read('C', fromHex("FF0A000009000202942E37000300"));
  check("changed() stays set after a message without settings", control.changed(), 1);
}

// Damaged messages must not read outside the message, which the address sanitizer checks
static void testRandomMessages() {
  srand(1);
  for (int i = 0; i < 500000; i++) {
    Bytes message(1 + rand() % 70);
    for (uint8_t &byte : message) {
      byte = rand();
    }
    if (message.size() > 6 && rand() % 4 > 0) {
      message[0] = 255;
      message[4] = rand() % 13;
      message[5] = rand() % 17;
    }
    read("CTS"[i % 3], message);
  }
}

int main(int argc, char **argv) {
  BLERemoteCharacteristic characteristic;
  BlueMagicCameraController control(&characteristic);
  for (int i = 1; i < argc; i++) {
    replay(argv[i], control);
  }
  testCommands(control, characteristic);
  testSpecialValues(control);
  testRandomMessages();
  printf("%d checks, %d failed\n", checks, failures);
  return failures > 0 || argc < 2;
}
