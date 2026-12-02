#!/bin/bash
# Runs the fuzz target on valid AAC/MP3 seeds (mutated by the driver).
#
#   tests/fuzz/run_fuzz.sh <helix_fuzz binary> [runs] [seed]
#
# Each run of the fuzz target decodes a whole stream, so the sanitizer build is
# slow: use a few hundred runs for a quick check and more for a longer session.
set -eu
bin=${1:?usage: run_fuzz.sh <helix_fuzz> [runs] [seed]}
runs=${2:-300}
seed=${3:-1}
here=$(cd "$(dirname "$0")" && pwd)
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
bash "$here/make_corpus.sh" "$work/corpus" >/dev/null
"$bin" -runs="$runs" -seed="$seed" "$work"/corpus/*
