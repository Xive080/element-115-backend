#!/bin/bash
# glprobe para Android arm64 (NDK 28, API 26) y push al Fold
cd "$(dirname "$0")"
~/Library/Android/sdk/ndk/28.2.13676358/toolchains/llvm/prebuilt/darwin-x86_64/bin/aarch64-linux-android26-clang++ -O1 -static-libstdc++ glprobe.cpp -lEGL -lGLESv3 -o glprobe
