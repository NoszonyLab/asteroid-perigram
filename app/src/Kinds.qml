import QtQuick

// What a message is called when it is not only text.
QtObject {
    function name(kind) {
        switch (kind) {
        case "text": return ""
        //% "Photo"
        case "photo": return qsTrId("id-photo")
        //% "Video"
        case "video": return qsTrId("id-video")
        //% "Voice message"
        case "voice": return qsTrId("id-voice")
        //% "Music"
        case "audio": return qsTrId("id-audio")
        //% "File"
        case "file": return qsTrId("id-file")
        //% "Sticker"
        case "sticker": return qsTrId("id-sticker")
        //% "Location"
        case "location": return qsTrId("id-location")
        //% "Contact"
        case "contact": return qsTrId("id-contact")
        //% "Poll"
        case "poll": return qsTrId("id-poll")
        //% "Call"
        case "call": return qsTrId("id-call")
        //% "Message"
        default: return qsTrId("id-message")
        }
    }

    function line(kind, text) {
        return [name(kind), text].filter(function (part) { return part !== "" })
                                 .join(": ").replace(/\s+/g, " ")
    }
}
