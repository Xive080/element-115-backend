#!/bin/bash
# build.sh -- compila android_min.apk SIN adb: libv9min.so (NDK, enlazando libv9.a de out_ndk) + aapt2 + apksigner (clave de depuracion local).
# Requiere haber hecho antes: WSI=android build_vk.sh ndk   (genera out_ndk/libv9.a). Salida: out_ndk/android_min/v9min.apk
set -e
[ -x /usr/libexec/java_home ] && /usr/libexec/java_home >/dev/null 2>&1 || { J=$(ls -d $(brew --prefix)/opt/openjdk@21/libexec/openjdk.jdk/Contents/Home 2>/dev/null | head -1); [ -n "$J" ] && export JAVA_HOME=$J PATH=$J/bin:$PATH; }
D=$(cd "$(dirname "$0")" && pwd); V=$D/../..; O=$V/out_ndk/android_min; mkdir -p $O/lib/arm64-v8a
SDK=$HOME/Library/Android/sdk; NDKR=$(ls -d $SDK/ndk/28.* | tail -1); B=$NDKR/toolchains/llvm/prebuilt/darwin-x86_64/bin
BT=$(ls -d $SDK/build-tools/* | tail -1); PL=$(ls -d $SDK/platforms/android-35 2>/dev/null || ls -d $SDK/platforms/* | tail -1)
GLUE=$NDKR/sources/android/native_app_glue; N=$V/../..
$B/aarch64-linux-android26-clang -c -fPIC -O1 -I$GLUE $GLUE/android_native_app_glue.c -o $O/glue.o
$B/aarch64-linux-android26-clang++ -std=c++20 -c -fPIC -O1 -w -I$V/.. -I$V/../compat -include $V/../compat/prelude.h -I$N/zdec -I$N/zdec/src -I$GLUE -I$N/third_party/volk -DVK_USE_PLATFORM_ANDROID_KHR -DD3D9_VK $D/main.cpp -o $O/main.o
$B/aarch64-linux-android26-clang++ -shared -o $O/lib/arm64-v8a/libv9min.so -Wl,-u,ANativeActivity_onCreate $O/main.o $O/glue.o $V/out_ndk/libv9.a -landroid -llog -lz -ldl -static-libstdc++
$BT/aapt2 link -o $O/base.apk --manifest $D/AndroidManifest.xml -I $PL/android.jar --min-sdk-version 26 --target-sdk-version 35
cp $O/base.apk $O/unsigned.apk; (cd $O && zip -q -r unsigned.apk lib)
$BT/zipalign -f -p 4 $O/unsigned.apk $O/aligned.apk
KS=$O/debug.keystore; [ -f $KS ] || keytool -genkeypair -keystore $KS -storepass android -keypass android -alias k -keyalg RSA -keysize 2048 -validity 10000 -dname "CN=debug" >/dev/null 2>&1
$BT/apksigner sign --ks $KS --ks-pass pass:android --key-pass pass:android --out $O/v9min.apk $O/aligned.apk
echo "ok $O/v9min.apk"
