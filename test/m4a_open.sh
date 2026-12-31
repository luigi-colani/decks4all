#!/bin/sh
# Opening long M4A files and reading their length is quick (see test/m4a_open.c)
set -eu
base=$(mktemp -d build/m4a-open.XXXXXX)
ff() { ffmpeg -nostdin -loglevel error "$@"; }
ff -f lavfi -i "sine=f=300:r=44100:d=60" -ac 2 -c:a aac -b:a 64k "$base/s.m4a"
ff -f lavfi -i "sine=f=300:r=44100:d=60" -ac 2 -c:a alac "$base/a.m4a"
ff -stream_loop 119 -i "$base/s.m4a" -c copy "$base/long.m4a"                         # 2 h, table at the end
ff -stream_loop 119 -i "$base/s.m4a" -c copy -movflags +faststart "$base/front.m4a"   # and at the start
ff -f lavfi -i "color=s=64x64:r=5:d=20" -i "$base/s.m4a" -map 0:v -map 1:a -c:v mpeg4 -c:a copy -f mp4 "$base/video-first.m4a"
ff -f lavfi -i "color=s=64x64:r=5:d=20" -c:v mpeg4 -f mp4 "$base/video-only.m4a"
head -c 3000 /dev/urandom > "$base/noise.m4a"
head -c 300000 "$base/s.m4a" > "$base/cut.m4a"                                        # its table is missing
cc -O1 -std=gnu11 $(sdl2-config --cflags) test/m4a_open.c src/decoder.c src/third.c src/m4a.c \
   third_party/faad2/libfaad/*.c third_party/alac/*.c -Wl,--wrap=fseeko -o build/m4a_open $(sdl2-config --libs) -lm
build/m4a_open "$base/s.m4a" "$base/a.m4a" "$base/long.m4a" "$base/front.m4a" "$base/video-first.m4a" -- \
  "$base/video-only.m4a" "$base/noise.m4a" "$base/cut.m4a"
rm -rf "$base"
