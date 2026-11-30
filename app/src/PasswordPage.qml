import QtQuick
import org.asteroid.controls

// Two-step verification, for accounts that have it.
Item {
    id: page

    property var service
    property bool busy: false
    property string problem: ""

    function describe(message, error) {
        var wait = /(?:retry after |FLOOD_WAIT_)(\d+)/.exec(message)
        if (wait) {
            //% "Too many attempts. Try again in %1 s."
            return qsTrId("id-password-wait").arg(wait[1])
        }
        if (message === "PASSWORD_HASH_INVALID") {
            //% "Wrong password"
            return qsTrId("id-password-wrong")
        }
        if (error === "org.freedesktop.DBus.Error.NoReply") {
            //% "No answer yet. Wait, or try again."
            return qsTrId("id-password-slow")
        }
        return message
    }

    Column {
        anchors.centerIn: parent
        width: Dims.w(80)
        spacing: Dims.l(3)

        Label {
            width: parent.width
            horizontalAlignment: Text.AlignHCenter
            wrapMode: Text.Wrap
            textFormat: Text.PlainText
            maximumLineCount: 3
            font.pixelSize: Dims.l(5.5)
            text: {
                if (page.problem !== "")
                    return page.problem
                //% "Two-step verification password"
                var title = qsTrId("id-password")
                return service.session.hint ? title + "\n" + service.session.hint : title
            }
        }

        TextField {
            id: field
            width: parent.width
            echoMode: TextInput.Password
            inputMethodHints: Qt.ImhNoPredictiveText | Qt.ImhNoAutoUppercase | Qt.ImhSensitiveData
        }
    }

    IconButton {
        anchors {
            horizontalCenter: parent.horizontalCenter
            bottom: parent.bottom
            bottomMargin: Dims.iconButtonMargin
        }
        iconName: "ios-checkmark-circle-outline"
        enabled: !page.busy && field.text !== ""
        opacity: enabled ? 1 : 0.4
        onClicked: {
            page.busy = true
            page.problem = ""
            service.call("SubmitPassword", [field.text],
                         function () { page.busy = false },
                         function (message, error) {
                             page.busy = false
                             page.problem = page.describe(message, error)
                             if (message === "PASSWORD_HASH_INVALID")
                                 field.text = ""
                         })
        }
    }

    HandWritingKeyboard { anchors.fill: parent }
}
