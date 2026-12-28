// The parts of Arduino that the message code needs, to test it on a computer
#ifndef TEST_ARDUINO_H
#define TEST_ARDUINO_H

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>

typedef int portMUX_TYPE;
#define portMUX_INITIALIZER_UNLOCKED 0
#define portENTER_CRITICAL(mux) (void)(mux)
#define portEXIT_CRITICAL(mux) (void)(mux)

class String : public std::string {
public:
  String(const char *text = "")
    : std::string(text) {}
};

#endif
