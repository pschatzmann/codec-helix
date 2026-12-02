// Random payloads after valid-looking ADTS headers must never make write()
// accept 0 bytes. Exit status 1 if any trial stalls.
#include <cstdio>
#include <cstdlib>
#include <vector>
#include "AACDecoderHelix.h"
using namespace libhelix;
int main() {
  srand(42);
  int stalled = 0;
  const int trials = 300;
  for (int t = 0; t < trials; t++) {
    AACDecoderHelix dec([](_AACFrameInfo &, short *, size_t, void *) {});
    dec.begin();
    bool got_zero = false;
    for (int f = 0; f < 40 && !got_zero; f++) {
      int len = 200 + rand() % 2500;
      uint8_t h[7] = {0xFF, 0xF1, 0x50, 0x80, 0, 0, 0xFC};
      h[3] |= (len >> 11) & 3;
      h[4] = (len >> 3) & 0xFF;
      h[5] |= (len & 7) << 5;
      std::vector<uint8_t> buf(h, h + 7);
      for (int i = 7; i < len; i++) buf.push_back(rand() & 0xFF);
      size_t off = 0;
      while (off < buf.size()) {
        size_t n = dec.write(buf.data() + off, std::min((size_t)1024, buf.size() - off));
        if (n == 0) { got_zero = true; break; }
        off += n;
      }
    }
    if (got_zero) stalled++;
  }
  printf("trials with write()==0: %d / %d -> %s\n", stalled, trials,
         stalled == 0 ? "PASS" : "FAIL");
  return stalled ? 1 : 0;
}
