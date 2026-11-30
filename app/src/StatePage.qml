import QtQuick
import org.asteroid.controls

// Shown until the daemon knows whether it is signed in.
Item {
    property var service

    StatusPage {
        icon: service.auth === "failed" ? "ios-alert-outline" : "ios-sync"
        //% "<h3>It did not work</h3>%1<br>Tap to try again."
        text: service.auth === "failed" ? qsTrId("id-failed").arg(service.session.problem)
                                        //% "Connecting"
                                        : qsTrId("id-connecting")
    }

    MouseArea {
        anchors.fill: parent
        enabled: service.auth === "failed"
        onClicked: service.call("Retry", [])
    }
}
