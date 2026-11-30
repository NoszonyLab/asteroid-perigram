import QtQuick
import org.asteroid.controls
import org.asteroid.utils

// A row of a list: a title and, smaller, what is in it.
Item {
    id: row

    property string title
    property string subtitle
    property string iconName
    property int badge: 0
    signal clicked()
    signal held()

    width: ListView.view ? ListView.view.width : Dims.w(100)
    height: Dims.l(20)

    HighlightBar {
        onClicked: row.clicked()
        onPressAndHold: row.held()
    }

    Icon {
        id: icon
        visible: row.iconName !== ""
        name: row.iconName
        width: Dims.l(10)
        height: width
        anchors {
            left: parent.left
            leftMargin: DeviceSpecs.hasRoundScreen ? Dims.w(13) : Dims.w(5)
            verticalCenter: parent.verticalCenter
        }
    }

    Rectangle {
        id: dot
        visible: row.badge > 0
        width: Math.max(height, number.implicitWidth + Dims.l(3))
        height: Dims.l(7)
        radius: height / 2
        color: "#5B8DEF"
        anchors {
            right: parent.right
            rightMargin: DeviceSpecs.hasRoundScreen ? Dims.w(10) : Dims.w(4)
            verticalCenter: parent.verticalCenter
        }

        Label {
            id: number
            anchors.centerIn: parent
            text: row.badge > 99 ? "99+" : row.badge
            font.pixelSize: Dims.l(4.5)
        }
    }

    Column {
        anchors {
            left: icon.visible ? icon.right : parent.left
            leftMargin: icon.visible ? Dims.w(4)
                                     : (DeviceSpecs.hasRoundScreen ? Dims.w(13) : Dims.w(5))
            right: dot.visible ? dot.left : parent.right
            rightMargin: dot.visible ? Dims.w(2)
                                     : (DeviceSpecs.hasRoundScreen ? Dims.w(13) : Dims.w(5))
            verticalCenter: parent.verticalCenter
        }

        Label {
            width: parent.width
            text: row.title
            textFormat: Text.PlainText
            font.pixelSize: Dims.l(6.5)
        }

        Label {
            width: parent.width
            visible: text !== ""
            text: row.subtitle
            textFormat: Text.PlainText
            font.pixelSize: Dims.l(4.8)
            opacity: 0.7
        }
    }
}
