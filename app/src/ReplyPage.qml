import QtQuick
import org.asteroid.controls

// Ready answers, and the way to write another one.
Item {
    id: page

    property var service
    property var stack
    property var writeComponent
    property string chat
    property string replyTo
    property var pop
    property int depth
    property bool busy: false
    property string problem: ""
    // What was written and not sent yet, for writing on.
    property string draft: ""

    property var answers: [
        //% "OK"
        qsTrId("id-answer-ok"),
        //% "Yes"
        qsTrId("id-answer-yes"),
        //% "No"
        qsTrId("id-answer-no"),
        //% "On my way"
        qsTrId("id-answer-way"),
        //% "I'll call you later"
        qsTrId("id-answer-call"),
        //% "I can't talk now"
        qsTrId("id-answer-busy"),
        //% "Thanks"
        qsTrId("id-answer-thanks")
    ]

    function send(text) {
        if (busy)
            return
        busy = true
        problem = ""
        service.call("Send", [chat, text, replyTo], function () {
            // Stays busy, as the page can be tapped until it is gone.
            if (stack.currentLayer && stack.currentLayer.reply === page)
                stack.pop(stack.currentLayer)
            if (stack.currentLayer === page)
                page.pop()
        }, function (message) {
            page.busy = false
            page.problem = message
            view.positionViewAtBeginning()
        })
    }

    ListView {
        id: view
        anchors.fill: parent
        model: page.answers

        header: Column {
            width: page.width

            Item { width: 1; height: Dims.h(20) }

            RowDelegate {
                width: page.width
                iconName: "ios-create-outline"
                //% "Write"
                title: qsTrId("id-write")
                subtitle: page.problem
                onClicked: if (!page.busy) stack.push(writeComponent, { "reply": page })
            }
        }

        delegate: RowDelegate {
            title: modelData
            opacity: page.busy ? 0.4 : 1
            onClicked: page.send(modelData)
        }

        footer: Item { width: 1; height: Dims.h(20) }
    }

    PageHeader {
        //% "Reply"
        text: qsTrId("id-reply")
    }
}
