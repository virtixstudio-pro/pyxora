set -e
cd "$(dirname "$0")"; OUT=out; rm -rf $OUT; mkdir -p $OUT/lib/arm64-v8a $OUT/cls
AJ=${ANDROID_JAR:-$(find ~ -name android.jar 2>/dev/null | head -1)}
[ -f "$AJ" ] || { echo "android.jar introuvable (export ANDROID_JAR=...)"; exit 1; }
JH=$PREFIX/include
clang++ -std=c++17 -O2 -fPIC -shared -I.. -idirafter $JH -idirafter $JH/linux -Dmain=pyxora_main platform_android.cpp ${GAME:-../demo.cpp} -o $OUT/lib/arm64-v8a/libpyxora.so
cp $PREFIX/lib/libc++_shared.so $OUT/lib/arm64-v8a/
AA=""; [ -d ../assets ] && AA="-A ../assets"
aapt2 link -o $OUT/base.apk -I "$AJ" --manifest AndroidManifest.xml --min-sdk-version 24 --target-sdk-version 33 $AA
javac --release 8 -cp "$AJ" -d $OUT/cls PyxoraActivity.java
d8 --lib "$AJ" --output $OUT $OUT/cls/com/virtix/pyxora/*.class
(cd $OUT && zip -q -r base.apk classes.dex lib)
[ -f ~/pyxora.jks ] || keytool -genkeypair -keystore ~/pyxora.jks -alias pyx -keyalg RSA -keysize 2048 -validity 10000 -storepass android -keypass android -dname "CN=Pyxora"
apksigner sign --ks ~/pyxora.jks --ks-pass pass:android --key-pass pass:android --out $OUT/pyxora.apk $OUT/base.apk
ls -lh $OUT/pyxora.apk
