#!/bin/sh
# PC preview of EXPLR: tests/run.sh [KEYS]. Builds explr.c against tests/host_explr.h, runs it on a fake file tree
# (tests/mockfs, made by mkmock.py) with the scripted keys, and writes one frame per key wait to tests/frames/*.ppm.
# Keys: U D = up/down, [ ] = page up/down, O = YAKU/KETTEI, L R = left/right.  Add COPY=1 for the copy build.
cd "$(dirname "$0")" && rm -rf frames mockfs && mkdir -p frames && python3 mkmock.py mockfs
D=""; [ -n "$COPY" ] && D="-DEXPLR_COPY"
cc -O1 -g -DHOST $D -I. -I.. -Wall -Wextra -Wno-unused-function -fsanitize=address,undefined -o explr_host host_main.c &&
EXPLR_ROOT=mockfs EXPLR_KEYS="${1:-OOOLLDDDDDDOODORRRLLL}" ./explr_host
