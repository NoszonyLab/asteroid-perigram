import QtQuick
import org.asteroid.controls

Item {
    id: page

    property var service
    property var stack
    property var replyComponent
    property var writeComponent
    property string chat
    property string title
    property var pop
    property int depth
    property bool loading: true
    property bool complete: false
    // Why the chat is not open, or has no history.
    property string problem: ""
    property bool opened: false
    // Whether this page, and not one above it, is what is looked at.
    property bool shown: service.awake && stack.currentLayer === page

    onShownChanged: if (shown) open()
    Component.onCompleted: open()
    Component.onDestruction: if (service.awake) service.call("Close", [])

    // Also asks for a history again that failed.
    function open() {
        // Opened as soon as it is ready; a call while the app is not looked at
        // would keep the daemon and the account online.
        if (!service.awake || service.auth !== "ready")
            return
        service.call("Open", [chat], function () { page.load(true) }, function (message) {
            page.opened = false
            page.loading = false
            page.problem = message
        })
    }

    function load(justOpened) {
        if (!service.awake)
            return
        service.call("Messages", [], function (json) {
            var answer = JSON.parse(json)
            if (answer.chat !== page.chat) {
                // The daemon left meanwhile, or is still signing in.
                page.opened = false
                if (!justOpened)
                    page.open()
                return
            }
            page.opened = true
            page.problem = answer.problem
            page.loading = answer.loading
            page.complete = answer.complete
            service.sync(messages, answer.messages.reverse())
            page.seen()
        })
    }

    function seen() {
        if (shown && view.atYEnd && messages.count > 0)
            service.call("Seen", [chat, messages.get(0).id])
    }

    function reply(message) {
        stack.push(replyComponent, {
            "service": service, "stack": stack, "chat": chat, "replyTo": message,
            "writeComponent": writeComponent
        })
    }

    Connections {
        target: service
        function onMessagesChanged() { page.load() }
        // Looks whether the daemon still has the chat open, as it may be another one.
        function onReady() { if (page.opened && page.problem === "") page.load(); else page.open() }
    }

    Kinds { id: kinds }
    ListModel { id: messages }

    ListView {
        id: view
        anchors.fill: parent
        verticalLayoutDirection: ListView.BottomToTop
        model: messages
        cacheBuffer: height
        onAtYEndChanged: page.seen()
        onAtYBeginningChanged: if (atYBeginning && messages.count > 0 && !page.loading && !page.complete && service.awake)
                                   service.call("LoadOlder", [])

        // At the bottom, as the list goes up.
        header: Item {
            width: view.width
            height: Dims.l(26)

            IconButton {
                anchors.centerIn: parent
                iconName: "ios-undo"
                onClicked: page.reply("")
            }
        }

        delegate: MessageDelegate {
            kind: model.kind
            kindName: kinds.name(model.kind)
            body: model.text
            sender: model.sender
            status: model.status
            photo: model.photo
            out: model.out
            date: model.date
            onHeld: if (model.status !== "sending" && model.status !== "failed") page.reply(model.id)
        }

        footer: Item { width: 1; height: Dims.h(22) }
    }

    Label {
        anchors.centerIn: parent
        width: Dims.w(70)
        horizontalAlignment: Text.AlignHCenter
        wrapMode: Text.Wrap
        textFormat: Text.PlainText
        visible: messages.count === 0
        opacity: 0.7
        text: page.problem !== "" ? page.problem
              : page.loading ? qsTrId("id-loading")
              //% "No messages"
              : qsTrId("id-empty")
    }

    PageHeader { text: page.title }
}
