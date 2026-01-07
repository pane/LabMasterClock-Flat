
#include "logbuf.h"
#include <cstdarg>  // add this include

namespace logbuf {
volatile size_t widx = 0;
size_t ridx = 0;
char buf[CAP] = {0};

void init() { widx = ridx = 0; }

void push(const char* s) {
  while (*s) {
    size_t next = (widx + 1) % CAP;
    if (next == ridx) break; // full
    buf[widx] = *s++;
    widx = next;
  }
}

void pushf(const char* fmt, ...) {
  char tmp[160];
  va_list ap; va_start(ap, fmt);
  vsnprintf(tmp, sizeof(tmp), fmt, ap);
  va_end(ap);
  push(tmp);
}

void flushSerial(HardwareSerial& S) {
  while (ridx != widx) {
    S.write((uint8_t)buf[ridx]);
    ridx = (ridx + 1) % CAP;
  }
}
}
