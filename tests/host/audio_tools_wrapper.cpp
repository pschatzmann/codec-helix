// Runs the arduino-audio-tools decoders (audio_tools::AACDecoderHelix and
// audio_tools::MP3DecoderHelix) on a file and writes the decoded PCM to a file.
//
//   AT_CODEC=aac|mp3 AT_MODE=whole|<chunk>|inactive AT_IN=input AT_OUT=out.pcm audio_tools_wrapper
//
//   (the parameters are environment variables: the Arduino emulator declares main() without arguments)
//
//   whole     : one write() with the whole file, then end()
//   <chunk>   : write() in pieces of this size, then end()
//   inactive  : write() before begin() and after end() must return 0 (no hang)
//
// Prints the bytes accepted, the audio info and "end" once done. Exit code 1 if
// write() did not accept all the data.
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

#include "AudioTools/AudioCodecs/CodecAACHelix.h"
#include "AudioTools/AudioCodecs/CodecMP3Helix.h"

using namespace audio_tools;

// Print that writes to a file (the decoder output)
struct FilePrint : public Print {
  FILE *f = nullptr;
  size_t write(uint8_t c) override { return fwrite(&c, 1, 1, f); }
  size_t write(const uint8_t *data, size_t len) override {
    return fwrite(data, 1, len, f);
  }
};

template <typename Dec>
static int run(Dec &dec, const std::vector<uint8_t> &in, const std::string &mode,
               FILE *out) {
  FilePrint sink;
  sink.f = out;
  dec.setOutput(sink);

  if (mode == "inactive") {
    uint8_t buf[64] = {0};
    int failures = 0;
    if (dec.write(buf, sizeof buf) != 0) failures++;  // before begin()
    dec.begin();
    dec.end();
    if (dec.write(buf, sizeof buf) != 0) failures++;  // after end()
    printf("inactive write: %s\n", failures ? "FAILED" : "ok");
    return failures ? 1 : 0;
  }

  if (!dec.begin()) {
    printf("begin() failed\n");
    return 1;
  }
  size_t accepted = 0;
  size_t chunk = mode == "whole" ? in.size() : (size_t)atoi(mode.c_str());
  if (chunk == 0) chunk = 1024;
  for (size_t pos = 0; pos < in.size();) {
    size_t n = in.size() - pos < chunk ? in.size() - pos : chunk;
    size_t w = dec.write(in.data() + pos, n);
    if (w == 0) break;  // not accepted: reported below
    accepted += w;
    pos += w;
  }
  AudioInfo info = dec.audioInfo();
  dec.end();  // decodes the last frame
  printf("accepted %zu/%zu bytes, channels %d, sample rate %d\n", accepted,
         in.size(), (int)info.channels, (int)info.sample_rate);
  printf("end\n");
  return accepted == in.size() ? 0 : 1;
}

static const char *env(const char *name) {
  const char *v = getenv(name);
  if (!v) fprintf(stderr, "%s not set\n", name);
  return v;
}

int main() {
  const char *codec_s = env("AT_CODEC"), *mode_s = env("AT_MODE");
  const char *in_s = env("AT_IN"), *out_s = env("AT_OUT");
  if (!codec_s || !mode_s || !in_s || !out_s) return 2;
  std::string codec = codec_s, mode = mode_s;

  std::vector<uint8_t> in;
  FILE *f = fopen(in_s, "rb");
  if (!f) {
    perror(in_s);
    return 2;
  }
  uint8_t buf[65536];
  size_t n;
  while ((n = fread(buf, 1, sizeof buf, f)) > 0) in.insert(in.end(), buf, buf + n);
  fclose(f);

  FILE *out = fopen(out_s, "wb");
  if (!out) {
    perror(out_s);
    return 2;
  }
  int rc;
  if (codec == "aac") {
    audio_tools::AACDecoderHelix dec;
    rc = run(dec, in, mode, out);
  } else {
    audio_tools::MP3DecoderHelix dec;
    rc = run(dec, in, mode, out);
  }
  fclose(out);
  return rc;
}
