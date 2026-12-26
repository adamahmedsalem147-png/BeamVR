#!/bin/sh
# Builds build/YieldPoint.apk with the Android SDK/NDK directly; no Gradle.
set -e
cd "$(dirname "$0")"
SDK="${ANDROID_HOME:-$(cygpath -u "$LOCALAPPDATA")/Android/Sdk}"; NDK=$(ls -d "$SDK"/ndk/* | tail -1); BT="$SDK/build-tools/36.0.0"; JAR=$(cygpath -m "$SDK/platforms/android-34/android.jar")
CC="$NDK/toolchains/llvm/prebuilt/windows-x86_64/bin"; GLUE=$(cygpath -m "$NDK/sources/android/native_app_glue"); XR=third_party/openxr; O=build/quest
rm -rf $O; mkdir -p $O/apk/lib/arm64-v8a
for f in car0.bin car1.bin car2.bin car3.bin car4.bin car5.bin materials.bin leaf.bin props.mesh; do [ -s assets/$f ] || { echo "run build_win.cmd, then build/preview.exe bake"; exit 1; }; done
"$CC/clang.exe" --target=aarch64-linux-android29 -O2 -fPIC -c "$GLUE/android_native_app_glue.c" -o $O/glue.o &
G=$!
"$CC/clang++.exe" --target=aarch64-linux-android29 -std=c++17 -O3 -ffast-math -fno-finite-math-only -march=armv8-a -mtune=cortex-a715 -fPIC -fvisibility=hidden -Wall -Wno-unused-but-set-variable -Wno-missing-braces -DGL_GLEXT_PROTOTYPES -I"$GLUE" -I$XR/prefab/modules/headers/include -c src/main_quest.cpp -o $O/main.o
wait $G
"$CC/clang++.exe" --target=aarch64-linux-android29 -shared -static-libstdc++ -Wl,-u,ANativeActivity_onCreate -Wl,--no-undefined -Wl,-z,max-page-size=16384 -s $O/main.o $O/glue.o $XR/jni/arm64-v8a/libopenxr_loader.so -landroid -llog -lEGL -lGLESv3 -laaudio -lm -o $O/apk/lib/arm64-v8a/libyieldpoint.so
cp $XR/jni/arm64-v8a/libopenxr_loader.so $O/apk/lib/arm64-v8a/
# Refuse optional CPU instructions: SVE is not exposed on Quest and was in the first build, which died at launch
if "$CC/llvm-objdump.exe" -d --mattr=+all $O/apk/lib/arm64-v8a/libyieldpoint.so | grep -qE "\\b(ptrue|whilel[ot]|rdvl|cnt[bhwd])\\b|\\bz[0-9]+\\.[bhsd]"; then echo "SVE code found"; exit 1; fi
"$BT/aapt2.exe" compile --dir android/res -o $O/res.zip
"$BT/aapt2.exe" link -I "$JAR" --manifest android/AndroidManifest.xml -o $O/base.apk $O/res.zip
python -c "
import zipfile,sys
z=zipfile.ZipFile('$O/base.apk','a',zipfile.ZIP_DEFLATED)
for n in ('libyieldpoint.so','libopenxr_loader.so'): z.write('$O/apk/lib/arm64-v8a/'+n,'lib/arm64-v8a/'+n)

for n in ['car%d.bin'%i for i in range(6)]+['materials.bin','leaf.bin','props.mesh']: z.write('assets/'+n,'assets/'+n)
z.close()"
"$BT/zipalign.exe" -f 4 $O/base.apk $O/aligned.apk
K=android/debug.keystore # throwaway sideload key, not for store release
[ -f $K ] || keytool -genkeypair -keystore $K -storepass android -keypass android -alias debug -keyalg RSA -keysize 2048 -validity 10000 -dname "CN=Yield Point Debug" 2>/dev/null
java -jar "$(cygpath -m "$BT/lib/apksigner.jar")" sign --ks $K --ks-pass pass:android --out build/YieldPoint.apk $O/aligned.apk
java -jar "$(cygpath -m "$BT/lib/apksigner.jar")" verify --verbose build/YieldPoint.apk | head -4
ls -la build/YieldPoint.apk
