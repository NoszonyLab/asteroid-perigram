import QtQuick
import org.asteroid.controls

Item {
    id: page

    property var reply
    property var pop
    property int depth

    TextField {
        id: field
        anchors.centerIn: parent
        width: Dims.w(84)
        //% "Message"
        previewText: qsTrId("id-message")
        Component.onCompleted: {
            text = page.reply.draft
            forceActiveFocus()
        }
        onTextChanged: page.reply.draft = text
    }

    Label {
        anchors {
            horizontalCenter: parent.horizontalCenter
            bottom: field.top
            bottomMargin: Dims.l(2)
        }
        width: Dims.w(70)
        horizontalAlignment: Text.AlignHCenter
        wrapMode: Text.Wrap
        textFormat: Text.PlainText
        maximumLineCount: 2
        font.pixelSize: Dims.l(5)
        color: "#FF8A80"
        text: page.reply.problem
    }

    IconButton {
        anchors {
            horizontalCenter: parent.horizontalCenter
            bottom: parent.bottom
            bottomMargin: Dims.iconButtonMargin
        }
        iconName: "ios-send"
        enabled: !page.reply.busy && field.text.trim() !== ""
        opacity: enabled ? 1 : 0.4
        onClicked: page.reply.send(field.text)
    }

    HandWritingKeyboard { anchors.fill: parent }

    PageHeader {
        text: qsTrId("id-write")
    }
}
