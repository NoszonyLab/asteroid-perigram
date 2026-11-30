SUMMARY = "Telegram client for AsteroidOS"
HOMEPAGE = "https://github.com/NoszonyLab/asteroid-perigram"
LICENSE = "GPL-3.0-or-later"
LIC_FILES_CHKSUM = "file://COPYING;md5=1ebbd3e34237af26da5dc08a4e440464"

SRC_URI = "${PERIGRAM_SRC_URI}"
SRCREV = "${AUTOREV}"
PV = "0.1.0+git"

require recipes-asteroid/asteroid-apps/asteroid-app.inc

OECMAKE_SOURCEPATH = "${S}/app"

RDEPENDS:${PN} += "perigramd nemo-qml-plugin-dbus nemo-keepalive"
