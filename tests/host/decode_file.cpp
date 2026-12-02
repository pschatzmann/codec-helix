// Decodes an AAC (ADTS) or MP3 file with the libhelix wrappers on the host.
//
//   decode_file aac|mp3 whole|<chunk>|frame input out.pcm
//
//   whole   : decode every frame directly with AACDecode() (reference, AAC only)
//   <chunk> : write() the file in pieces of this size (like a streaming caller)
//   frame   : one write() per ADTS frame (AAC only)
//
// Prints: consumed bytes, number of PCM callbacks, and whether write() ever
// accepted 0 bytes (which would make a caller spin forever).
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>
#include "AACDecoderHelix.h"
#include "MP3DecoderHelix.h"

static FILE *out = nullptr;
static size_t callbacks = 0;

static void onAAC(_AACFrameInfo &, short *pcm, size_t n, void *) {
  callbacks++;
  fwrite(pcm, sizeof(short), n, out);
}
static void onMP3(MP3FrameInfo &, short *pcm, size_t n, void *) {
  callbacks++;
  fwrite(pcm, sizeof(short), n, out);
}

static int adtsLen(const uint8_t *h) {
  return ((h[3] & 3) << 11) | (h[4] << 3) | (h[5] >> 5);
}

// Whole-frame reference: AACDecode() directly on each ADTS frame.
static int decodeWhole(const std::vector<uint8_t> &in) {
  HAACDecoder d = AACInitDecoder();
  static short pcm[8192];
  size_t pos = 0;
  while (pos + 7 <= in.size()) {
    int len = adtsLen(&in[pos]);
    if (len < 7 || pos + len > in.size()) break;
    unsigned char *p = const_cast<uint8_t *>(&in[pos]);
    int left = len;
    if (AACDecode(d, &p, &left, pcm) == 0) {
      AACFrameInfo fi;
      AACGetLastFrameInfo(d, &fi);
      fwrite(pcm, sizeof(short), fi.outputSamps, out);
      callbacks++;
    }
    pos += len;
  }
  AACFreeDecoder(d);
  return 0;
}

template <typename Dec>
static int decodeStreaming(Dec &dec, const std::vector<uint8_t> &in,
                           const std::string &mode) {
  dec.begin();
  bool stalled = false;
  size_t consumed = 0;
  auto put = [&](const uint8_t *p, size_t n) {
    size_t done = 0;
    while (done < n) {
      size_t w = dec.write(p + done, n - done);
      if (w == 0) { stalled = true; return; }
      done += w;
    }
  };
  if (mode == "frame") {
    std::vector<size_t> starts;
    size_t pos = 0;
    while (pos + 7 <= in.size()) {
      int len = adtsLen(&in[pos]);
      if (len < 7) break;
      starts.push_back(pos);
      pos += std::min<size_t>(len, in.size() - pos);
    }
    for (size_t i = 0; i < starts.size() && !stalled; i++) {
      size_t end = (i + 1 < starts.size()) ? starts[i + 1] : in.size();
      put(&in[starts[i]], end - starts[i]);
      consumed = end;
    }
  } else {
    size_t chunk = (size_t)atoi(mode.c_str());
    for (size_t i = 0; i < in.size() && !stalled; i += chunk) {
      put(&in[i], std::min(chunk, in.size() - i));
      consumed = std::min(in.size(), i + chunk);
    }
  }
  dec.flush();
  dec.end();
  printf("consumed %zu/%zu bytes, callbacks %zu, write-stalled=%s\n",
         stalled ? consumed : in.size(), in.size(), callbacks,
         stalled ? "yes" : "no");
  return stalled ? 1 : 0;
}

int main(int argc, char **argv) {
  if (argc != 5) {
    fprintf(stderr, "usage: %s aac|mp3 whole|<chunk>|frame input out.pcm\n", argv[0]);
    return 2;
  }
  std::string codec = argv[1], mode = argv[2];
  FILE *f = fopen(argv[3], "rb");
  if (!f) { perror(argv[3]); return 2; }
  std::vector<uint8_t> in;
  uint8_t buf[65536];
  size_t n;
  while ((n = fread(buf, 1, sizeof buf, f)) > 0) in.insert(in.end(), buf, buf + n);
  fclose(f);
  out = fopen(argv[4], "wb");
  if (!out) { perror(argv[4]); return 2; }

  int rc = 0;
  if (codec == "aac") {
    if (mode == "whole") {
      rc = decodeWhole(in);
    } else {
      libhelix::AACDecoderHelix dec(onAAC);
      rc = decodeStreaming(dec, in, mode);
    }
  } else {
    libhelix::MP3DecoderHelix dec(onMP3);
    rc = decodeStreaming(dec, in, mode);
  }
  fclose(out);
  return rc;
}
