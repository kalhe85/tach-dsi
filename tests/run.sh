#!/bin/sh
# Chạy test lõi trên PC: tests/run.sh <ảnh bất kỳ> <thư mục ra>  (cần gcc + ffmpeg)
set -e; cd "$(dirname "$0")/.."; mkdir -p "$2"
ffmpeg -v error -y -i "$1" -vf "scale=640:480:force_original_aspect_ratio=increase,crop=640:480" -f rawvideo -pix_fmt rgb24 "$2/in.raw"
gcc -g -O1 -fsanitize=address,undefined -fno-sanitize-recover=undefined -Wall -Wextra -Wno-missing-field-initializers -Itests/stub -Isource tests/host_test.c source/gfx.c source/filters.c source/photo.c source/draw.c source/frames.c source/jpeg.c source/assets.c -lm -o "$2/host_test"
"$2/host_test" "$2/in.raw" "$2"
