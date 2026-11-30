#!/bin/bash
# package.sh <output directory> [header with the API id and hash]: the packages, built with the SDK
set -euo pipefail
cd "$(dirname "$0")/.."
out=$1

# The sources TDLib generates, with programs that run here: before the environment of the SDK.
# A fixed path, which is mapped away.
td=${RUNNER_TEMP:-/tmp}/td
mkdir "$td"
git init -q "$td/source"
git -C "$td/source" fetch -q --depth 1 https://github.com/tdlib/td.git \
    "$(sed -n 's/^SRCREV = "\(.*\)"/\1/p' layer/recipes-tdlib/tdlib/tdlib_git.bb)"
git -C "$td/source" checkout -q FETCH_HEAD
cmake -S "$td/source" -B "$td/generate" -G Ninja -DTD_GENERATE_SOURCE_FILES=ON -DCMAKE_BUILD_TYPE=Release
cmake --build "$td/generate"

# shellcheck source=/dev/null
. "$ASTEROID_SDK_ENV"

# From the environment above.
: "${sdk_work:?}"
packages=.github/packages
files=layer/recipes-perigram/perigramd/files
version=$(sdk_version layer/recipes-perigram/perigramd/perigramd_git.bb)

api=${2:-$sdk_work/api.h}
if [ $# -lt 2 ]; then
    # Made up: the daemon cannot sign in with them. Below the real one of the same commit.
    version=${version%-r0}~noapi-r0
    printf '#define TELEGRAM_API_ID 1\n#define TELEGRAM_API_HASH "0"\n' > "$api"
fi

# The app
sdk_cmake app "$sdk_work/app" "$sdk_work/root-app"
sdk_text "$sdk_work/root-app" asteroid-perigram COPYING
sdk_ipk $packages/asteroid-perigram "$sdk_work/root-app" "$version" "$out"

# The libraries: what the daemon is built with, and of that what is in the packages
dev=$sdk_work/dev/usr
qrencode=715e29fd4cd71b6e452ae0f4e36d917b43122ce8
sdk_git https://github.com/fukuchi/libqrencode.git $qrencode "$sdk_work/qrencode"
sdk_cmake "$sdk_work/qrencode" "$sdk_work/build-qrencode" "$sdk_work/dev" \
    -DBUILD_SHARED_LIBS=ON -DWITH_TOOLS=NO -DCMAKE_POLICY_VERSION_MINIMUM=3.5
install -d "$sdk_work/root-qrencode/usr/lib"
cp -P "$dev"/lib/libqrencode.so.* "$sdk_work/root-qrencode/usr/lib/"
echo "https://github.com/fukuchi/libqrencode, commit $qrencode" > "$sdk_work/source.txt"
sdk_text "$sdk_work/root-qrencode" libqrencode4 "$sdk_work/qrencode/COPYING" "$sdk_work/source.txt"
sdk_ipk $packages/libqrencode4 "$sdk_work/root-qrencode" "$version" "$out"

cmake -S "$td/source" -B "$td/build" -G Ninja -DCMAKE_BUILD_TYPE=None -DCMAKE_INSTALL_PREFIX=/usr \
    -DTD_INSTALL_STATIC_LIBRARIES=OFF -DTD_ENABLE_LTO=OFF -DTD_ENABLE_JNI=OFF -DBUILD_TESTING=OFF
cmake --build "$td/build" --target tdjson
install -Dm 644 -t "$dev/include/td/telegram" "$td"/source/td/telegram/td_{json_client,log}.h \
    "$td/build/td/telegram/tdjson_export.h"
cp -P "$td"/build/libtdjson.so* "$dev/lib/"
install -d "$sdk_work/root-tdlib/usr/lib"
cp -P "$td"/build/libtdjson.so.* "$sdk_work/root-tdlib/usr/lib/"
# TDLib and SQLite with SQLCipher in it
cp "$td/source/sqlite/sqlite/LICENSE" "$sdk_work/LICENSE.sqlcipher"
sdk_text "$sdk_work/root-tdlib" libtdjson1.8.71 "$td/source/LICENSE_1_0.txt" "$sdk_work/LICENSE.sqlcipher"
sdk_ipk $packages/libtdjson1.8.71 "$sdk_work/root-tdlib" "$version" "$out"

# The daemon
root=$sdk_work/root-daemon
sdk_cmake daemon "$sdk_work/daemon" "$root" -DPERIGRAM_API_HEADER="$api" \
    -DTDJSON="$dev/lib/libtdjson.so" -DTDJSON_INCLUDE="$dev/include" \
    -DQRENCODE="$dev/lib/libqrencode.so" -DQRENCODE_INCLUDE="$dev/include"
install -Dm 644 -t "$root/usr/lib/systemd/user" $files/perigramd.service
install -Dm 644 -t "$root/usr/share/dbus-1/services" $files/org.asteroidos.Perigram.service
sdk_text "$root" perigramd COPYING
sdk_ipk $packages/perigramd "$root" "$version" "$out"
