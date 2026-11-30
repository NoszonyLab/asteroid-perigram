import QtQuick
import org.asteroid.controls
import Nemo.KeepAlive

Item {
    id: page

    property var service
    property bool explained: false

    // The code changes every half a minute and must stay visible to be read.
    DisplayBlanking { preventBlanking: page.explained && service.awake }

    Rectangle {
        anchors.fill: parent
        visible: page.explained
        color: "white"

        QrCode {
            anchors.centerIn: parent
            bits: service.session.qr || ""
            size: service.session.qr_size || 0
        }
    }

    StatusPage {
        visible: !page.explained
        icon: "ios-qr-scanner"
        //% "<h3>Sign in</h3>In Telegram on your phone open Settings, Devices, Link Desktop Device, then tap here for the code."
        text: qsTrId("id-sign-in")
    }

    MouseArea {
        anchors.fill: parent
        onClicked: page.explained = !page.explained
    }
}
