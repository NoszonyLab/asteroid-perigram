import QtQuick
import Nemo.DBus 2.0

// The daemon, as the pages see it.
Item {
    id: service

    property var session: ({ auth: "connecting", connected: false })
    property string auth: session.auth
    property bool connected: session.connected === true
    property bool awake: Qt.application.active

    signal chatsChanged()
    signal messagesChanged()
    // Told again now and then, so that what failed is tried again.
    signal ready()

    onAwakeChanged: if (awake) refresh()

    function refresh() {
        call("GetState", [], apply)
    }

    function apply(json) {
        session = JSON.parse(json)
        if (auth === "ready")
            ready()
    }

    // Answers are JSON; `done` gets the text, and `failed` the message and the
    // name of the error.
    function call(method, args, done, failed, again) {
        bus.typedCall(method, args.map(function (value) {
            return { "type": "s", "value": value }
        }), function (answer) {
            if (done)
                done(answer)
        }, function (error, message) {
            // That daemon does nothing any more; a call starts the next one.
            if (error === "org.asteroidos.Perigram.Leaving" && !again) {
                call(method, args, done, failed, true)
                return
            }
            console.warn("perigram:", method, message || error)
            if (failed)
                failed(message || error, error)
        })
    }

    // Makes a ListModel show `rows`, which have an `id`, keeping what is
    // unchanged where it is.
    function sync(model, rows) {
        for (var i = 0; i < rows.length; i++) {
            var at = i
            while (at < model.count && model.get(at).id !== rows[i].id)
                at++
            if (at === model.count) {
                model.insert(i, rows[i])
            } else {
                if (at !== i)
                    model.move(at, i, 1)
                model.set(i, rows[i])
            }
        }
        if (model.count > rows.length)
            model.remove(rows.length, model.count - rows.length)
    }

    DBusInterface {
        bus: DBus.SessionBus
        id: bus
        service: "org.asteroidos.Perigram"
        path: "/org/asteroidos/Perigram"
        iface: "org.asteroidos.Perigram1"
        signalsEnabled: true

        // Typed, or the plugin does not find it.
        function stateChanged(state: string) {
            service.apply(state)
        }
        function chatsChanged() {
            service.chatsChanged()
        }
        function messagesChanged() {
            service.messagesChanged()
        }
    }

    // The daemon leaves when nobody asks for it, and a lost signal is made up.
    Timer {
        interval: 20000
        repeat: true
        running: service.awake
        onTriggered: service.refresh()
    }

    Component.onCompleted: refresh()
}
