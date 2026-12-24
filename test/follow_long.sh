#!/bin/sh
# A client's copy of a long track keeps the host's place: see test/follow_long.c.
set -eu
mkdir -p build
root=$(mktemp -d build/follow-long.XXXXXX)
export SDL_VIDEODRIVER=dummy
flags=""
if [ "$(uname -s)" = Darwin ]; then flags="-framework CoreMIDI -framework CoreFoundation"; fi
cc -O1 -g -std=gnu11 ${CHECK_CFLAGS:-} -I"$(sdl2-config --prefix)/include" $(sdl2-config --cflags) test/follow_long.c \
    $(make -s print-src | sed 's@src/main.c @@') -o "$root/check" $(sdl2-config --libs) $flags -lm -lpthread
cd "$root"
ffmpeg -loglevel error -f lavfi -i 'sine=frequency=440:duration=1200' -b:a 64k tone.mp3
./check tone.mp3
