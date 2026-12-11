#!/bin/sh
# Build the real umdns daemon (plain + ASan) against the local libubox/libubus.
set -u
cd "$(dirname "$0")"
SRC=${SRC:-$HOME/aob/umdns-src}
UB=$HOME/aob/libubox
UBUS=$HOME/aob/ubus
INC="-I$HOME/aob/umdns-real/shim -I$UB -I$HOME/aob/umdns-dep/include -I$UBUS"
FILES="$SRC/main.c $SRC/dns.c $SRC/announce.c $SRC/cache.c $SRC/service.c $SRC/util.c $SRC/ubus.c $SRC/interface.c"
LIBS="-L$UB/b -L$UBUS/b -Wl,-rpath,$UB/b -Wl,-rpath,$UBUS/b -lubox -lubus -lblobmsg_json -ljson-c -lresolv"
OUT=${OUT:-umdns}
gcc -Os -g -std=gnu99 -D_GNU_SOURCE $INC $FILES $LIBS -o $OUT-plain 2>$OUT-plain.err && echo "built $OUT-plain" || { echo "FAIL $OUT-plain"; head -20 $OUT-plain.err; }
gcc -O1 -g -fno-omit-frame-pointer -fsanitize=address,undefined -std=gnu99 -D_GNU_SOURCE $INC $FILES $LIBS -o $OUT-asan 2>$OUT-asan.err && echo "built $OUT-asan" || { echo "FAIL $OUT-asan"; head -20 $OUT-asan.err; }
