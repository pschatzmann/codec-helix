#!/bin/bash
# Creates fuzz seeds (valid AAC and MP3 streams with the 2-byte selector header
# that fuzz_decode.cpp expects) in the given directory.
#
#   tests/fuzz/make_corpus.sh <outdir>
#
# Needs ffmpeg with the built-in aac encoder and libmp3lame.
set -eu
out=${1:?usage: make_corpus.sh <outdir>}
mkdir -p "$out"
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT

# AAC (ADTS), 1 s stereo; selector byte 0 = AAC, second byte = write() size
ffmpeg -v error -y -f lavfi -i "anoisesrc=d=1:c=pink:a=0.5:seed=1" -ac 2 -ar 44100 \
  -c:a aac -b:a 128k -f adts "$tmp/aac.adts"
ffmpeg -v error -y -f lavfi -i "sine=frequency=440:d=1" -ac 1 -ar 22050 \
  -c:a aac -b:a 32k -f adts "$tmp/aac_mono.adts"
# MP3, 1 s stereo; selector byte 1 = MP3
ffmpeg -v error -y -f lavfi -i "anoisesrc=d=1:c=pink:a=0.5:seed=1" -ac 2 -ar 44100 \
  -c:a libmp3lame -b:a 128k -f mp3 "$tmp/mp3.mp3"

# each seed is written with a different write() size (the second byte)
printf '\x00\x3f' > "$out/aac_chunk64.bin";   cat "$tmp/aac.adts"      >> "$out/aac_chunk64.bin"
printf '\x00\xff' > "$out/aac_chunk256.bin";  cat "$tmp/aac_mono.adts" >> "$out/aac_chunk256.bin"
printf '\x01\x1f' > "$out/mp3_chunk32.bin";   cat "$tmp/mp3.mp3"       >> "$out/mp3_chunk32.bin"
echo "wrote $(ls "$out" | wc -l) seeds to $out"
