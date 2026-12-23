#!/bin/sh
# PC preview: tests/run.sh [demo|snake]. Builds with the host shim, writes frames/*.ppm
P=${1:-demo}
cd "$(dirname "$0")" && rm -rf frames && mkdir -p frames
if [ "$P" = demo ]; then M=host_main.c; else M=host_$P.c; fi
cc -O2 -DHOST -I. -Wall -Wno-unused-function -o ${P}_host $M && ./${P}_host
