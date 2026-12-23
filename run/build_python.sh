#!/bin/sh
cd "$(dirname "$0")/.." || exit 1
make -s bin/ut3_bot.so && echo "bin/ut3_bot.so is ready"
