import QtQuick
import QtQuick.Layouts

ColumnLayout {
    id: panel
    required property var choices
    required property var hand
    required property var picked
    required property bool rival
    required property bool wide
    required property var label
    readonly property var selection: picked.length === 2
            ? choices.find(d => d.cards.every(c => picked.includes(c))) : null
    spacing: 10

    function made(points) {
        const parts = []
        if (points.fifteen) parts.push((points.fifteen === 2 ? "Fifteen" : "Fifteens")+" +"+points.fifteen)
        if (points.pair) parts.push(({2:"Pair",4:"Two pairs",6:"Three of a kind",12:"Four of a kind"})[points.pair]+" +"+points.pair)
        if (points.run) parts.push((points.run > 4 ? "Runs" : "Run")+" +"+points.run)
        if (points.flush) parts.push("Flush +4")
        return parts.length ? parts.join("   ·   ") : "No points before the starter"
    }

    component Note: Text {
        width: parent.width
        horizontalAlignment: Text.AlignHCenter
        wrapMode: Text.WordWrap
        color: "#fffcf2"
        font.pixelSize: 21
    }
    GridLayout {
        Layout.fillWidth: true; Layout.fillHeight: true
        Layout.topMargin: 14
        columns: panel.wide ? 2 : 1
        columnSpacing: 16; rowSpacing: 14
        Repeater {
            model: 2
            Rectangle {
                id: box
                required property int index
                readonly property var choice: index ? panel.selection : panel.choices[0]
                readonly property color ink: index ? "#ffdf94" : "#97ffff"
                Layout.fillWidth: true; Layout.fillHeight: true
                Layout.preferredWidth: 1; Layout.preferredHeight: 1
                radius: 16; color: "#68071920"
                Column {
                    anchors.centerIn: parent; width: parent.width-30
                    spacing: 9
                    Note {
                        color: box.ink; font.bold: true; font.pixelSize: 26
                        text: (box.index ? "Your choice" : "Try discarding")
                              + (box.choice ? "    "+box.choice.cards.map(panel.label).join("   ") : "")
                    }
                    Note {
                        visible: !box.choice
                        text: "Tap two cards below to compare them.\nYou can change your picks before tapping To crib."
                    }
                    Note {
                        visible: !!box.choice
                        text: "Keep    "+panel.hand.filter(c => !box.choice?.cards.includes(c)).map(panel.label).join("   ")
                    }
                    Note {
                        visible: !!box.choice
                        text: panel.made(box.choice?.keptPoints || {})
                        color: box.ink
                    }
                    Note {
                        visible: !!box.choice
                        text: "Average with starter   "+(box.choice?.average ?? 0).toFixed(1)
                        font.bold: true
                    }
                    Note {
                        visible: !!box.choice
                        text: {
                            if (!box.choice) return ""
                            const cards = box.choice.cards
                            const owner = panel.rival ? "your rival’s crib" : "your crib"
                            if (!box.choice.cribPoints) return "These two alone score 0 in "+owner+"."
                            const what = cards[0]%13 === cards[1]%13 ? "A pair" : "A fifteen"
                            return what+" gives "+owner+" 2 points."
                        }
                    }
                }
            }
        }
    }
    Note {
        Layout.fillWidth: true; Layout.bottomMargin: 10
        text: "Averages cover all 46 possible starters. Only the dealer scores the crib."
    }
}
