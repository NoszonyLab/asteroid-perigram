SUMMARY = "Telegram client daemon for AsteroidOS"
HOMEPAGE = "https://github.com/NoszonyLab/asteroid-perigram"
LICENSE = "GPL-3.0-or-later"
LIC_FILES_CHKSUM = "file://COPYING;md5=1ebbd3e34237af26da5dc08a4e440464"

SRC_URI = "${PERIGRAM_SRC_URI} \
           file://perigramd.service \
           file://org.asteroidos.Perigram.service \
"
SRCREV = "${AUTOREV}"
PV = "0.1.0+git"

inherit qt6-cmake

DEPENDS = "qtbase qtbase-native tdlib qrencode"
RDEPENDS:${PN} += "ca-certificates"

OECMAKE_SOURCEPATH = "${S}/daemon"
EXTRA_OECMAKE += "-DPERIGRAM_API_HEADER=${B}/api.h"

python () {
    if not (d.getVar('TELEGRAM_API_ID') and d.getVar('TELEGRAM_API_HASH')):
        raise bb.parse.SkipRecipe("TELEGRAM_API_ID and TELEGRAM_API_HASH are not set, see README.md")
}

do_configure:prepend() {
    printf '#define TELEGRAM_API_ID %s\n#define TELEGRAM_API_HASH "%s"\n' \
        '${TELEGRAM_API_ID}' '${TELEGRAM_API_HASH}' > ${B}/api.h
}

do_install:append() {
    install -Dm 0644 ${UNPACKDIR}/perigramd.service ${D}${systemd_user_unitdir}/perigramd.service
    install -Dm 0644 ${UNPACKDIR}/org.asteroidos.Perigram.service \
        ${D}${datadir}/dbus-1/services/org.asteroidos.Perigram.service
}

FILES:${PN} += "${systemd_user_unitdir} ${datadir}/dbus-1"
