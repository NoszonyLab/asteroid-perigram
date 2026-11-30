import QtQuick
import org.asteroid.controls

Application {
    id: app

    centerColor: "#3A5A9D"
    outerColor: "#050C1C"

    Service { id: telegram }

    Component { id: chatPage; ChatPage {} }
    Component { id: replyPage; ReplyPage {} }
    Component { id: writePage; WritePage {} }
    Component { id: passwordPage; PasswordPage { service: telegram } }
    Component { id: loginPage; LoginPage { service: telegram } }
    Component { id: statePage; StatePage { service: telegram } }

    Component {
        id: chatsPage
        ChatsPage {
            service: telegram
            stack: layers
            chatComponent: chatPage
            replyComponent: replyPage
            writeComponent: writePage
        }
    }

    // A daemon that starts again must not throw away the open pages: only a
    // sign-out does, or a failure that has to be told.
    property bool signedIn: false
    property string auth: telegram.auth
    onAuthChanged: {
        if (auth === "ready")
            signedIn = true
        else if (auth === "qr" || auth === "password" || auth === "failed")
            signedIn = false
    }

    LayerStack {
        id: layers
        win: app
        firstPage: {
            if (app.signedIn)
                return chatsPage
            switch (app.auth) {
            case "qr": return loginPage
            case "password": return passwordPage
            default: return statePage
            }
        }
    }
}
