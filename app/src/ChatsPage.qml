import QtQuick
import org.asteroid.controls

Item {
    id: page

    property var service
    property var stack
    property var chatComponent
    property var replyComponent
    property var writeComponent
    property bool complete: false

    Component.onCompleted: load()

    function load() {
        // A call would keep the daemon and the account online.
        if (!service.awake)
            return
        service.call("Chats", [], function (json) {
            var answer = JSON.parse(json)
            page.complete = answer.complete
            // A daemon that has just started knows none yet.
            if (answer.chats.length === 0 && !answer.complete)
                return
            service.sync(chats, answer.chats.map(function (chat) {
                return {
                    "id": chat.id,
                    "title": chat.self ? "" : chat.title,
                    "self": chat.self,
                    "unread": chat.unread,
                    "preview": page.preview(chat)
                }
            }))
            // What does not fill the screen cannot be scrolled to get more.
            view.forceLayout()
            if (!answer.complete && !answer.loading && view.atYEnd)
                service.call("MoreChats", [])
        })
    }

    function preview(chat) {
        if (chat.empty)
            return ""
        var line = kinds.line(chat.kind, chat.text)
        if (chat.out) {
            //% "You: %1"
            return chat.self ? line : qsTrId("id-you").arg(line)
        }
        return chat.sender !== "" ? chat.sender + ": " + line : line
    }

    Connections {
        target: service
        function onChatsChanged() { page.load() }
        function onReady() { page.load() }
        function onAwakeChanged() { page.load() }
    }

    Kinds { id: kinds }
    ListModel { id: chats }

    ListView {
        id: view
        anchors.fill: parent
        model: chats
        onAtYEndChanged: if (atYEnd && chats.count > 0 && !page.complete && service.awake)
                             service.call("MoreChats", [])

        header: Item { width: 1; height: Dims.h(20) }

        delegate: RowDelegate {
            //% "Saved messages"
            title: model.self ? qsTrId("id-saved") : model.title
            subtitle: model.preview
            badge: model.unread
            onClicked: stack.push(chatComponent, {
                "service": service, "stack": stack, "chat": model.id, "title": title,
                "replyComponent": replyComponent, "writeComponent": writeComponent
            })
        }

        footer: Column {
            width: page.width

            RowDelegate {
                width: page.width
                iconName: "ios-log-out"
                //% "Sign out"
                title: qsTrId("id-sign-out")
                //% "Hold to sign out"
                subtitle: qsTrId("id-hold-to-sign-out")
                onHeld: service.call("LogOut", [])
            }

            Item { width: 1; height: Dims.h(20) }
        }
    }

    Label {
        anchors.centerIn: parent
        visible: chats.count === 0
        opacity: 0.7
        //% "No chats"
        text: page.complete ? qsTrId("id-no-chats")
                            //% "Loading"
                            : qsTrId("id-loading")
    }

    PageHeader {
        //% "Perigram"
        text: service.connected ? qsTrId("id-app-launcher-name")
                                //% "No connection"
                                : qsTrId("id-offline")
    }
}
