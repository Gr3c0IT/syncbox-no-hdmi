#!/bin/bash
# Compila tvambi per la TV (ARM 32 bit, Android 14). Uso: NDK=/percorso/android-ndk-r27c ./compila.sh
set -eu
cd "$(dirname "$0")"
"${NDK:?indica la cartella dell NDK}/toolchains/llvm/prebuilt/linux-x86_64/bin/armv7a-linux-androideabi34-clang" \
  -O2 -Wall -Wextra -Werror -s -o tvambi-arm tvambi.c -ldl -lm
sha256sum tvambi-arm
