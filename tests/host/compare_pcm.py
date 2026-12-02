"""Compare two 16-bit little-endian interleaved PCM files.

  compare_pcm.py ref.pcm out.pcm channels min_snr_db [--rate HZ] [--identical-prefix]

The output is aligned to the reference by cross-correlation (decoder delay
and encoder padding differ between decoders). Exit 0 if the worst 1-second
block is at least min_snr_db, or, with --identical-prefix, if the common
part is bit-identical. Prints the lag, the overall SNR and the worst block.
"""
import sys
import numpy as np

def main():
    ref_path, out_path, ch, min_snr = sys.argv[1], sys.argv[2], int(sys.argv[3]), float(sys.argv[4])
    identical = "--identical-prefix" in sys.argv
    ref = np.fromfile(ref_path, dtype="<i2").astype(np.float64)[0::ch]
    out = np.fromfile(out_path, dtype="<i2").astype(np.float64)[0::ch]
    rate = int(sys.argv[sys.argv.index("--rate") + 1]) if "--rate" in sys.argv else 44100
    seg = slice(min(len(ref), 5 * rate), min(len(ref), 5 * rate) + 4096)
    best = None
    for lag in range(-4096, 4097):
        a = ref[seg.start + lag:seg.stop + lag] if seg.start + lag >= 0 else None
        b = out[seg]
        if a is None or len(a) != len(b) or len(b) == 0:
            continue
        e = np.mean((a - b) ** 2)
        if best is None or e < best[0]:
            best = (e, lag)
    lag = best[1] if best else 0
    # out[i] lines up with ref[i + lag]
    a = ref[max(0, lag):]
    b = out[max(0, -lag):]
    m = min(len(a), len(b))
    a, b = a[:m], b[:m]
    if identical:
        same = np.array_equal(a, b)
        print(f"lag {lag}, common {m} samples, identical={same}")
        return 0 if same else 1
    worst = 99.0
    for s in range(0, m - rate + 1, rate):
        x, y = a[s:s + rate], b[s:s + rate]
        snr = 10 * np.log10((np.sum(x * x) + 1e-9) / (np.sum((x - y) ** 2) + 1e-9))
        worst = min(worst, snr)
    overall = 10 * np.log10((np.sum(a * a) + 1e-9) / (np.sum((a - b) ** 2) + 1e-9))
    print(f"lag {lag}, overall SNR {overall:.1f} dB, worst 1 s block {worst:.1f} dB")
    return 0 if worst >= min_snr else 1

if __name__ == "__main__":
    sys.exit(main())
