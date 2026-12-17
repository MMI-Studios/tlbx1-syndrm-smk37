#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-only
# Convert assets/samples/**.wav to 22050 Hz, 16-bit, mono masters in
# assets/samples-22k16/, keeping the folder structure and file names.
# soxr resampling (precision 28), a uniform -4 dB so no file clips (many
# originals are already clipped, and resampling their flat tops overshoots by up
# to 3.8 dB), triangular dither to 16 bits, metadata dropped. Originals are only
# read. Needs ffmpeg built with libsoxr.
# Run from syndrm-firmware: tools/convert_samples.sh
set -euo pipefail
src=assets/samples
dst=assets/samples-22k16
find "$src" -type f -iname '*.wav' -print0 | sort -z | while IFS= read -r -d '' f; do
  o="$dst/${f#"$src"/}"
  mkdir -p "$(dirname "$o")"
  ffmpeg -nostdin -hide_banner -loglevel error -y -i "$f" -map_metadata -1 -fflags +bitexact \
    -af "aresample=22050:resampler=soxr:precision=28,volume=-4dB:precision=double,aresample=22050:resampler=soxr:dither_method=triangular" \
    -ac 1 -ar 22050 -c:a pcm_s16le -flags +bitexact "$o"
done
echo "Converted $(find "$dst" -type f -iname '*.wav' | wc -l) files into $dst"
