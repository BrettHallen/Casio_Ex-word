#!/bin/sh
# Build and test without make:  sh build.sh
set -e
CC=${CC:-cc}
CFLAGS=${CFLAGS:-"-O2 -Wall -Wextra -std=c99 -pedantic"}
cd "$(dirname "$0")"
$CC $CFLAGS -D_POSIX_C_SOURCE=200809L -o exword_decrypt exword_decrypt.c mdsr.c
$CC $CFLAGS -o test_mdsr test_mdsr.c mdsr.c
./test_mdsr
echo "Built ./exword_decrypt"
