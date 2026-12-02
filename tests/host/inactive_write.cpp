// write() before begin() and after end() must return instead of looping forever.
// ctest runs this with a timeout, so a regression shows up as a timed-out test.
#include <cstdio>
#include <cstring>
#include "AACDecoderHelix.h"
#include "MP3DecoderHelix.h"

int main() {
  unsigned char buf[1024];
  memset(buf, 0x11, sizeof buf);
  int failures = 0;

  {
    libhelix::AACDecoderHelix d;  // never started
    if (d.write(buf, sizeof buf) != 0) failures++;
  }
  {
    libhelix::AACDecoderHelix d;
    d.begin();
    d.end();
    if (d.write(buf, sizeof buf) != 0) failures++;
  }
  {
    libhelix::MP3DecoderHelix d;  // never started
    if (d.write(buf, sizeof buf) != 0) failures++;
  }
  {
    libhelix::MP3DecoderHelix d;
    d.begin();
    d.end();
    if (d.write(buf, sizeof buf) != 0) failures++;
  }

  printf("inactive write: %s\n", failures ? "FAILED" : "ok");
  return failures ? 1 : 0;
}
