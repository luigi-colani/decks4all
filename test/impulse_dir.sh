#!/bin/sh
# Settings > Effect settings > IMP-RESPONSE > Sound folder: the folder with the
# user's own WAV files, chosen with the recording's folder chooser.
. test/rec_lib.sh
S="$base/data/settings.conf"; def="$base/data/impulses"
sweet="$base/media/USB-STICK/Sounds"
mkdir -p "$sweet" "$base/music/Empty" "$base/music/Fixed" "$def"
wav() { ffmpeg -loglevel error -y -f lavfi -i "sine=frequency=$2:duration=0.3" -ac 1 -ar 44100 "$1"; }
wav "$def/bell.wav" 600; wav "$sweet/hall.wav" 300; wav "$sweet/stairs.wav" 400; wav "$base/music/Fixed/tin.wav" 500
cp -p "$def/bell.wav" "$sweet/bell.wav"                 # the very same file in both
chmod 555 "$base/music/Fixed"
start() { printf '%b' "fx_au = 14\n$1" >"$S"; }
line() { grep '] fxsound:' "$base/$1.log" | sed -n "$2p"; }
want() { case "$(line "$1" "$2")" in *"$3"*) ;; *) echo "FAIL $1: fxsound line $2: want '$3', got '$(line "$1" "$2")'"; exit 1;; esac; }
key() { line "$1" "$2" | sed 's/.*| key \([0-9]*\) |.*/\1/'; }
# the page of IMP-RESPONSE, the cursor on Sound folder (row 4, under Sound)
page="0:settings=1,0:settab=6,0:setsel=5,0.1:press=A,0.1:press=DOWN,0.1:press=DOWN,0.1:press=DOWN,0.1:press=DOWN"

# choose a stick's folder: saved, listed at once, back on the page on the same row
start ''
app dir "$page,0.2:press=A,0.3:dirgo=$sweet,0.4:press=A,0.5:press=UP,0.5:press=RIGHT,0.5:press=RIGHT,0.5:press=RIGHT,0.5:press=RIGHT,0.5:press=RIGHT,0.6:fxsound,0.7:press=B" 1
conf "fxp_object_dir = $sweet"; conf 'fxp_object_file = hall.wav'; want dir 1 'fxsound: hall '
conf 'rec_dir = '                                        # the recordings stay where they were
# read again at the next start
app again "$page,0.3:fxsound" 1; want again 1 'fxsound: hall '
# B leaves the chooser for the page, nothing changed; there B leaves the page
app cancel "$page,0.2:press=A,0.3:dirgo=$base/music/Empty,0.4:press=B,0.5:press=UP,0.5:press=RIGHT,0.6:fxsound" 1
conf "fxp_object_dir = $sweet"; want cancel 1 'fxsound: stairs '
# Reset takes back the sound, not the folder
app reset "$page,0.2:press=DOWN,0.2:press=DOWN,0.3:press=A,0.4:fxsound,0.5:press=B" 1
conf "fxp_object_dir = $sweet"; conf 'fxp_object_file = '; want reset 1 'fxsound: SPRING '
# the default folder again (its own line in the chooser, under UP and MUSIC FOLDER) is saved as "default"
app def "$page,0.2:press=A,0.3:dirgo=$sweet,0.4:press=DOWN,0.4:press=DOWN,0.4:press=DOWN,0.4:press=DOWN,0.5:press=A,0.6:press=A,0.7:press=B" 1
conf 'fxp_object_dir = '
# a folder that can only be read will do; a new folder cannot be made there
start ''
app ro "$page,0.2:press=A,0.3:dirgo=$base/music/Fixed,0.4:press=DOWN,0.4:press=A,0.5:press=UP,0.5:press=A,0.6:press=B" 1
conf "fxp_object_dir = $base/music/Fixed"; [ "$(ls "$base/music/Fixed")" = tin.wav ]
# the same file in another folder: the choice stays, but it is read from there
start 'fxp_object_file = bell.wav\n'
app same "$page,0.2:fxsound,0.3:press=A,0.4:dirgo=$sweet,0.5:press=A,0.6:fxsound" 1
want same 2 'fxsound: bell '; [ "$(key same 2)" -gt "$(key same 1)" ] || { echo "FAIL same: key $(key same 1), then $(key same 2)"; exit 1; }
# a stick that is not there: said, SPRING plays, and no folder is made in its place
gone="$base/media/OTHER/Sounds"
start "fxp_object_dir = $gone\nfxp_object_file = hall.wav\n"
app gone "$page,0.2:fxsound,0.3:fxdir,0.4:press=B" 1
want gone 1 'hall.wav not found: SPRING plays.'; has gone 'fxdir: NOT FOUND: '; [ ! -e "$base/media/OTHER" ]
conf "fxp_object_dir = $gone"; conf 'fxp_object_file = hall.wav'
# ... the chooser then starts in the nearest folder there is
app near "$page,0.2:press=A,0.3:press=A,0.4:press=B" 1; conf "fxp_object_dir = $base/media"
# the recording's chooser is still its own
start ''; app rec "0:settings=1,0:settab=1,0:setsel=8,0.1:press=A,0.2:dirgo=$base/music/Empty,0.3:press=A" 1
conf "rec_dir = $base/music/Empty"; conf 'fxp_object_dir = '
chmod 755 "$base/music/Fixed"
ok impulse_dir
