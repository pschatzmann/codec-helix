// findSynchWord(offset) must return an absolute position in the buffer.
#include <cstdio>
#include "AACDecoderHelix.h"
using namespace libhelix;
class Probe : public AACDecoderHelix {
 public:
  void load(const uint8_t *d, int n) {
    frame_buffer.resize(4096);
    frame_buffer.writeArray(d, n);
  }
  int find(int off) { return findSynchWord(off); }
};
static int check(const char *name, int got, int want) {
  printf("%s: got %d want %d -> %s\n", name, got, want, got == want ? "PASS" : "FAIL");
  return got == want ? 0 : 1;
}
int main() {
  int fails = 0;
  {
    Probe p; p.begin();
    uint8_t d[64] = {0};
    for (int i = 0; i < 20; i++) d[i] = 0x11;
    d[20] = 0xFF; d[21] = 0xF1;
    p.load(d, 40);
    fails += check("sync at 20, offset 5", p.find(5), 20);
  }
  {
    Probe p; p.begin();
    uint8_t d[64] = {0};
    for (int i = 0; i < 5; i++) d[i] = 0x11;
    d[5] = 0xFF; d[6] = 0xF1;
    p.load(d, 30);
    fails += check("sync at 5, offset 5", p.find(5), 5);
  }
  return fails ? 1 : 0;
}
