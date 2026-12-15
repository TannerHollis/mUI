#!/bin/sh
# Generates rt/py/micropython_embed from the MicroPython submodule. It needs
# GNU make, Python 3, and a C compiler that can preprocess MicroPython. Set CC
# if gcc isn't the one that you want, for example CC=arm-none-eabi-gcc.
cd "$(dirname "$0")" || exit 1
git submodule update --init --depth 1 ../../third_party/micropython || exit 1
make -f micropython_embed.mk PYTHON="${PYTHON:-python3}" CC="${CC:-gcc}" CPP="${CC:-gcc} -E" \
    MICROPY_USE_COMPILER_PLUGIN=none
