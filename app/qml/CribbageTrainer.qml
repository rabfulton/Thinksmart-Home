import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

GridLayout {
    id: trainer
    objectName: "cribTrainer"
    required property var game
    required property bool wide
    readonly property var score: game.breakdown
    readonly property var rows: score?.rows || []
    readonly property var chosen: rows[ledger.currentIndex]
    readonly property string owner: score?.player ? "Rival’s" : "Your"
    columns: wide ? 2 : 1
    rowSpacing: 14
    columnSpacing: 24

    required property var label
    function explain(row) {
        if (!row) return rows.length ? "Tap a combination to highlight its cards."
                                    : "No scoring combinations in these five cards."
        switch (row.kind) {
        case "fifteen":
            return row.cards.map(c => Math.min(c%13+1, 10)).join(" + ")+" = 15. Each way to make 15 scores 2 points."
        case "pair":
            if (row.cards.length === 3) return "Three of a kind makes 3 different pairs.\n3 × 2 = 6 points."
            if (row.cards.length === 4) return "Four of a kind makes 6 different pairs.\n6 × 2 = 12 points."
            return "Both cards have the same rank. Each different pair scores 2 points."
        case "run":
            return "These "+row.points+" ranks are consecutive. Score 1 point per card."
                    +(rows.filter(r => r.kind === "run").length > 1 ? " Swapping a duplicate makes another run." : "")
        case "flush":
            return row.points===4 ? "All four cards in the hand share a suit. The starter is a different suit."
                                 : "All five cards share a suit. A crib flush must include the starter."
        case "nobs":
            return "The jack matches the starter’s suit. That earns 1 point, called nobs."
        }
        return ""
    }

    Column {
        Layout.fillWidth: true
        Layout.preferredWidth: 1
        Layout.alignment: Qt.AlignVCenter
        spacing: trainer.wide ? 14 : 20
        Text {
            width: parent.width
            horizontalAlignment: Text.AlignHCenter
            text: trainer.owner+(trainer.score?.crib ? " crib" : " hand")+"   ·   "
                  +(trainer.score?.total ?? 0)+(trainer.score?.total===1 ? " point" : " points")
            color: "#ffdf94"; font.bold: true; font.pixelSize: 32
        }
        Row {
            anchors.horizontalCenter: parent.horizontalCenter
            spacing: 10
            Repeater {
                model: trainer.score ? 5 : 0
                Column {
                    id: slot
                    required property int index
                    readonly property bool starter: index === 4
                    readonly property int face: starter ? trainer.game.cut : trainer.game.table[index]
                    width: Math.min(124, (trainer.width/(trainer.wide ? 2 : 1)-88)/5)
                    spacing: 8
                    Text {
                        width: parent.width
                        horizontalAlignment: Text.AlignHCenter
                        text: slot.starter ? "Starter" : ""
                        font.pixelSize: 19; font.bold: true
                        height: 24; color: "#ffdf94"
                    }
                    CardFace {
                        objectName: "cribFace_"+slot.index
                        card: slot.face
                        width: parent.width
                        selected: !!trainer.chosen?.cards.includes(card)
                        opacity: selected || !trainer.chosen ? 1 : .58
                    }
                }
            }
        }
        Text {
            objectName: "cribExplanation"
            width: parent.width
            height: 86
            text: trainer.explain(trainer.chosen)
            horizontalAlignment: Text.AlignHCenter
            verticalAlignment: Text.AlignVCenter
            wrapMode: Text.WordWrap
            font.pixelSize: 22; color: "#fffcf2"
        }
    }
    Rectangle {
        Layout.fillWidth: true
        Layout.fillHeight: true
        Layout.preferredWidth: 1
        color: "#68071920"; radius: 18
        Text {
            id: heading
            anchors { top: parent.top; left: parent.left; right: parent.right; margins: 16 }
            text: trainer.rows.length ? "Tap a combination to see why it scores" : "What would have scored?"
            horizontalAlignment: Text.AlignHCenter
            color: "#e0ede7"; font.pixelSize: 21
        }
        ListView {
            id: ledger
            objectName: "cribCombinations"
            anchors { top: heading.bottom; bottom: tally.top; left: parent.left; right: parent.right; margins: 12 }
            clip: true
            model: trainer.rows
            onModelChanged: {
                currentIndex = trainer.rows.length ? 0 : -1
                positionViewAtBeginning()
            }
            spacing: 6
            boundsBehavior: Flickable.StopAtBounds
            ScrollBar.vertical: ScrollBar { policy: ledger.contentHeight > ledger.height ? ScrollBar.AlwaysOn : ScrollBar.AlwaysOff }
            delegate: ItemDelegate {
                id: entry
                required property int index
                required property var modelData
                objectName: "cribCombination_"+index
                width: ledger.width-12
                height: 62
                highlighted: ListView.isCurrentItem
                onClicked: ledger.currentIndex = index
                Accessible.name: kind.text+" "+cards.text+" "+points.text+" points"
                background: Rectangle {
                    color: entry.down ? Theme.border : entry.highlighted ? Theme.tint : Theme.raised
                    border.color: entry.highlighted ? Theme.accent : Theme.border
                    border.width: entry.highlighted ? 2 : 1
                    radius: 12
                }
                contentItem: RowLayout {
                    spacing: 10
                    Text {
                        id: kind
                        Layout.preferredWidth: 195
                        text: ({"fifteen":"Fifteen", "pair":["","","Pair","Three of a kind","Four of a kind"][entry.modelData.cards.length], "run":"Run of "+entry.modelData.points,
                                "flush":"Flush", "nobs":"Nobs"})[entry.modelData.kind]
                        color: Theme.ink; font.pixelSize: 21; font.bold: true
                    }
                    Text {
                        id: cards
                        Layout.fillWidth: true
                        text: entry.modelData.cards.map(trainer.label).join("  ")
                        color: Theme.ink; font.pixelSize: 23
                        fontSizeMode: Text.HorizontalFit; minimumPixelSize: 17
                    }
                    Text {
                        id: points
                        text: "+"+entry.modelData.points
                        color: Theme.accent; font.pixelSize: 25; font.bold: true
                    }
                }
            }
        }
        Column {
            anchors.centerIn: ledger
            width: ledger.width-34
            visible: !trainer.rows.length
            spacing: 18
            Repeater {
                model: trainer.rows.length ? [] : [
                    "Any cards totalling 15 give 2 points.",
                    "Each pair of the same rank gives 2 points.",
                    "A run of at least three ranks gives 1 per card.",
                    trainer.score?.crib ? "A crib flush needs all five cards in one suit."
                                        : "A flush needs all four hand cards in one suit.",
                    "A jack matching the starter’s suit gives 1 point."
                ]
                Text {
                    required property string modelData
                    width: parent.width
                    horizontalAlignment: Text.AlignHCenter
                    wrapMode: Text.WordWrap
                    text: modelData
                    font.pixelSize: 21; color: "#fffcf2"
                }
            }
        }
        Text {
            id: tally
            anchors { bottom: parent.bottom; horizontalCenter: parent.horizontalCenter; bottomMargin: 14 }
            readonly property int points: trainer.score?.total ?? 0
            readonly property int after: trainer.game.points?.[trainer.score?.player] ?? 0
            text: trainer.owner+" score    "+(after-points)+" + "+points+" = "+after
            font.pixelSize: 24; font.bold: true
            color: trainer.score?.player ? "#a5e3ff" : "#ffcf70"
        }
    }
}
