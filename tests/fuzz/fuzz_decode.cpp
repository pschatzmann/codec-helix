// Fuzz target for the libhelix AAC and MP3 wrappers.
//
// Input format (the first two bytes select the codec and the write() size):
//   byte 0 : bit 0 = 0 -> AAC (ADTS), 1 -> MP3
//   byte 1 : write() chunk size = 1 + (byte % 2048)
//   rest   : the compressed stream, fed to write() in chunks and then flushed
//
// The target aborts if write() stops accepting data (a stall) and relies on the
// sanitizers (ASan/UBSan) to catch memory errors and undefined behaviour.
//
// With clang this is a libFuzzer target (LLVMFuzzerTestOneInput). Without clang
// the standalone driver fuzz_main.cpp runs it on mutated inputs instead.
#include <cstddef>
#include <cstdint>
#include <cstdlib>

#include "AACDecoderHelix.h"
#include "MP3DecoderHelix.h"

namespace {

void sinkAAC(_AACFrameInfo &, short *, size_t, void *) {}
void sinkMP3(MP3FrameInfo &, short *, size_t, void *) {}

template <typename Dec>
void feed(Dec &dec, const uint8_t *data, size_t size, size_t chunk) {
  dec.begin();
  size_t pos = 0;
  while (pos < size) {
    size_t n = size - pos < chunk ? size - pos : chunk;
    size_t w = dec.write(data + pos, n);
    // write() must make progress as long as the decoder is active
    if (w == 0) {
      if (dec.operator bool()) abort();
      break;
    }
    if (w > n) abort();  // never claim more than was offered
    pos += w;
  }
  dec.flush();
  dec.end();
}

}  // namespace

extern "C" int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
  if (size < 3) return 0;
  bool is_mp3 = (data[0] & 1) != 0;
  size_t chunk = 1 + (data[1] % 2048);
  data += 2;
  size -= 2;

  if (is_mp3) {
    libhelix::MP3DecoderHelix dec;
    dec.setDataCallback(sinkMP3);
    feed(dec, data, size, chunk);
  } else {
    libhelix::AACDecoderHelix dec;
    dec.setDataCallback(sinkAAC);
    feed(dec, data, size, chunk);
  }
  return 0;
}
