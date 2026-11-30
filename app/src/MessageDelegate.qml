import QtQuick
import org.asteroid.controls

Item {
    id: row

    property string kind
    property string body
    property string sender
    property string status
    property string photo
    property bool out
    property real date
    property string kindName
    signal held()

    width: ListView.view ? ListView.view.width : Dims.w(100)
    height: bubble.height + Dims.l(3)

    Rectangle {
        id: bubble
        width: Dims.w(74)
        height: content.height + Dims.l(5)
        radius: Dims.l(4)
        color: row.out ? "#805B8DEF" : "#66000000"
        anchors.horizontalCenter: parent.horizontalCenter
        // Leans to its side, as far as a round screen lets it.
        anchors.horizontalCenterOffset: row.out ? Dims.w(4) : -Dims.w(4)

        Column {
            id: content
            anchors.centerIn: parent
            width: parent.width - Dims.w(7)
            spacing: Dims.l(1)

            Label {
                width: parent.width
                visible: text !== ""
                text: row.sender
                textFormat: Text.PlainText
                font.pixelSize: Dims.l(4.8)
                color: "#9DC0FF"
            }

            Image {
                width: parent.width
                height: visible ? Math.min(width * implicitHeight / Math.max(1, implicitWidth), Dims.l(70)) : 0
                visible: row.photo !== ""
                source: row.photo !== "" ? "file://" + row.photo : ""
                sourceSize.width: width
                fillMode: Image.PreserveAspectFit
                asynchronous: true
                cache: false
            }

            Label {
                width: parent.width
                visible: text !== "" && row.photo === ""
                text: row.kindName
                textFormat: Text.PlainText
                font.pixelSize: Dims.l(5)
                font.italic: true
                opacity: 0.8
            }

            Label {
                width: parent.width
                visible: text !== ""
                text: row.body
                // Never as markup: it is somebody else's text.
                textFormat: Text.PlainText
                wrapMode: Text.Wrap
                elide: Text.ElideNone
                font.pixelSize: Dims.l(6)
            }

            Label {
                width: parent.width
                horizontalAlignment: Text.AlignRight
                font.pixelSize: Dims.l(4)
                opacity: 0.7
                color: row.status === "failed" ? "#FF8A80" : "white"
                text: {
                    var time = Qt.formatDateTime(new Date(row.date * 1000),
                                                 new Date(row.date * 1000).toDateString() === new Date().toDateString()
                                                 ? "hh:mm" : "d.MM hh:mm")
                    if (!row.out)
                        return time
                    switch (row.status) {
                    //% "Not sent"
                    case "failed": return qsTrId("id-not-sent")
                    //% "Sending"
                    case "sending": return qsTrId("id-sending")
                    //% "%1, read"
                    case "read": return qsTrId("id-read").arg(time)
                    default: return time
                    }
                }
            }
        }

        MouseArea {
            anchors.fill: parent
            onPressAndHold: row.held()
        }
    }
}
