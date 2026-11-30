SUMMARY = "Telegram Database library"
HOMEPAGE = "https://core.telegram.org/tdlib"
LICENSE = "BSL-1.0"
LIC_FILES_CHKSUM = "file://LICENSE_1_0.txt;md5=e4224ccaecb14d942c71d31bef20d78c"

SRC_URI = "git://github.com/tdlib/td.git;protocol=https;branch=master"
SRCREV = "fb93d53452290a7d3baa471e0e527e2a81e3411d"
PV = "1.8.71+git"

inherit cmake

DEPENDS = "openssl zlib gperf-native"

EXTRA_OECMAKE = "-DTD_INSTALL_STATIC_LIBRARIES=OFF -DTD_ENABLE_LTO=OFF -DTD_ENABLE_JNI=OFF -DBUILD_TESTING=OFF"
OECMAKE_TARGET_COMPILE = "tdjson"

# The generators run on the build host, and write into the source tree.
do_configure:prepend() {
    if [ ! -e ${S}/td/generate/auto/td/telegram/td_api.h ]; then
        env -u CFLAGS -u CXXFLAGS -u LDFLAGS -u CPPFLAGS CC="${BUILD_CC}" CXX="${BUILD_CXX}" \
            cmake -S ${S} -B ${WORKDIR}/native-generate -GNinja -DTD_GENERATE_SOURCE_FILES=ON -DCMAKE_BUILD_TYPE=Release
        cmake --build ${WORKDIR}/native-generate
    fi
}

# Only the JSON interface is needed, and the rest takes long to link.
do_install() {
    install -d ${D}${libdir} ${D}${includedir}/td/telegram
    cp -P ${B}/libtdjson.so* ${D}${libdir}/
    install -m 0644 ${S}/td/telegram/td_json_client.h ${S}/td/telegram/td_log.h \
        ${B}/td/telegram/tdjson_export.h ${D}${includedir}/td/telegram/
}
