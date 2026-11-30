import QtQuick

// Draws a code given as a string of 0 and 1, row by row.
Item {
    id: code

    property string bits
    property int size

    // Whole pixels for every module, or the lines blur.
    property int module: size > 0 ? Math.floor(Math.min(parent.width, parent.height) * 0.68 / size) : 0
    width: module * size
    height: width

    // Dark modules next to each other are one rectangle.
    property var runs: {
        var found = []
        for (var i = 0; size > 0 && i < bits.length; i++) {
            if (bits[i] !== "1")
                continue
            var start = i
            while ((i + 1) % size !== 0 && bits[i + 1] === "1")
                i++
            found.push({ "x": start % size, "y": Math.floor(start / size), "length": i - start + 1 })
        }
        return found
    }

    Repeater {
        model: code.runs

        Rectangle {
            x: modelData.x * code.module
            y: modelData.y * code.module
            width: modelData.length * code.module
            height: code.module
            color: "black"
        }
    }
}
