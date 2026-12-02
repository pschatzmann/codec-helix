// Standalone driver for the fuzz target, used when clang/libFuzzer is not
// available. It runs LLVMFuzzerTestOneInput() on
//   - the files given on the command line (as they are),
//   - random buffers and
//   - mutations of both (bit flips, byte edits, ADTS/MP3-like sync bytes,
//     truncation, insertion and deletion).
//
//   fuzz_driver [-runs=N] [-seed=S] [file ...]
//
// The run is reproducible for a given seed. Any crash or sanitizer report stops
// the process with a non-zero exit code.
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <random>
#include <string>
#include <vector>

extern "C" int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

namespace {

const uint8_t kSync[] = {0xFF, 0xF1, 0xFF, 0xFB, 0xFF, 0xF9};

std::vector<uint8_t> readFile(const char *path) {
  std::vector<uint8_t> out;
  FILE *f = fopen(path, "rb");
  if (!f) {
    fprintf(stderr, "cannot open %s\n", path);
    return out;
  }
  uint8_t buf[4096];
  size_t n;
  while ((n = fread(buf, 1, sizeof buf, f)) > 0) out.insert(out.end(), buf, buf + n);
  fclose(f);
  return out;
}

std::vector<uint8_t> mutate(std::vector<uint8_t> in, std::mt19937 &rng) {
  int edits = 1 + (int)(rng() % 8);
  for (int i = 0; i < edits; i++) {
    switch (rng() % 6) {
      case 0:  // flip a bit
        if (!in.empty()) in[rng() % in.size()] ^= (uint8_t)(1u << (rng() % 8));
        break;
      case 1:  // random byte
        if (!in.empty()) in[rng() % in.size()] = (uint8_t)rng();
        break;
      case 2: {  // plant a sync pattern
        if (in.size() > 8) {
          size_t p = rng() % (in.size() - 8);
          size_t k = rng() % sizeof kSync;
          in[p] = kSync[k];
        }
        break;
      }
      case 3:  // truncate
        if (!in.empty()) in.resize(rng() % in.size());
        break;
      case 4: {  // insert random bytes
        size_t p = in.empty() ? 0 : rng() % in.size();
        size_t n = 1 + rng() % 64;
        std::vector<uint8_t> add(n);
        for (auto &b : add) b = (uint8_t)rng();
        in.insert(in.begin() + p, add.begin(), add.end());
        break;
      }
      case 5: {  // delete a range
        if (!in.empty()) {
          size_t p = rng() % in.size();
          size_t n = 1 + rng() % 64;
          size_t end = p + n < in.size() ? p + n : in.size();
          in.erase(in.begin() + p, in.begin() + end);
        }
        break;
      }
    }
  }
  return in;
}

}  // namespace

int main(int argc, char **argv) {
  long runs = 2000;
  unsigned seed = 1;
  std::vector<std::vector<uint8_t>> corpus;

  for (int i = 1; i < argc; i++) {
    if (strncmp(argv[i], "-runs=", 6) == 0) {
      runs = atol(argv[i] + 6);
    } else if (strncmp(argv[i], "-seed=", 6) == 0) {
      seed = (unsigned)strtoul(argv[i] + 6, nullptr, 10);
    } else {
      corpus.push_back(readFile(argv[i]));
    }
  }

  std::mt19937 rng(seed);
  long executed = 0;

  // the corpus as it is
  for (auto &c : corpus) {
    LLVMFuzzerTestOneInput(c.data(), c.size());
    executed++;
  }

  // random inputs and mutations of the corpus
  for (long r = 0; r < runs; r++) {
    std::vector<uint8_t> input;
    if (!corpus.empty() && rng() % 4 != 0) {
      input = mutate(corpus[rng() % corpus.size()], rng);
    } else {
      size_t n = 3 + rng() % 8192;
      input.resize(n);
      for (auto &b : input) b = (uint8_t)rng();
    }
    LLVMFuzzerTestOneInput(input.data(), input.size());
    executed++;
  }

  printf("fuzz_driver: %ld inputs executed (seed %u), no failures\n", executed, seed);
  return 0;
}
