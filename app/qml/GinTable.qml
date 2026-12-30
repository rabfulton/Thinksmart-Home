import QtQuick
import QtQuick.Layouts

ColumnLayout {
    id: root
    required property var client
    required property bool playing
    readonly property var game: client.state
    readonly property bool wide: width > height
    readonly property bool ended: game.phase === "round" || !!game.finished
    readonly property bool dropping: game.phase === "drop" && !game.turn
    readonly property bool offer: game.phase === "offer"
    readonly property int up: game.table?.length ? game.table[game.table.length-1] : -1
    property int pick: -1
    readonly property var preview: game.after?.[pick]
    readonly property int remaining: preview?.deadwood ?? -1
    readonly property bool canKnock: remaining >= 0 && remaining <= 10
    spacing: 12
    onGameChanged: pick = -1

    function name(c) {
        return c < 0 ? "" : ["A","2","3","4","5","6","7","8","9","10","J","Q","K"][c%13]
               + "♣♦♥♠"[Math.floor(c/13)]
    }
    Timer {
        interval: 900
        running: root.playing && !!root.game.autoTurn
        repeat: true
        onTriggered: if (root.playing && root.game.autoTurn) root.client.act([-1])
    }
    component Label: Text {
        color: "#fffcf2"
        font.pixelSize: 22
        horizontalAlignment: Text.AlignHCenter
        wrapMode: Text.WordWrap
    }
    component Action: UiButton {
        font.pixelSize: 23; font.bold: true
        implicitHeight: 68; implicitWidth: 172
    }
    Rectangle {
        Layout.fillWidth: true; Layout.preferredHeight: 70
        radius: 16; color: "#57092023"
        RowLayout {
            anchors.fill: parent; anchors.leftMargin: 22; anchors.rightMargin: 22
            Label {
                text: "You    "+(root.game.points?.[0] ?? 0)
                font.bold: true; font.pixelSize: 28; color: "#ffdf94"
            }
            Label {
                Layout.fillWidth: true
                text: (root.game.variant===2 ? "Easy" : "Standard")+"   ·   First to 100"
                font.pixelSize: 21
            }
            Label {
                text: "Rival    "+(root.game.points?.[1] ?? 0)
                font.bold: true; font.pixelSize: 28; color: "#a5e3ff"
            }
        }
    }
    component Pile: Column {
        id: pile
        required property bool stock
        required property bool available
        spacing: 12
        Label {
            width: parent.width
            text: pile.stock ? "Stock · "+(root.game.stock || 0) : "Discard"
            font.bold: true; font.pixelSize: 21
        }
        Item {
            width: parent.width; height: width*1.4
            Rectangle {
                anchors.fill: parent; radius: width*.08
                color: "#31071920"; border.width: 2; border.color: "#60ffffff"
            }
            CardFace {
                id: face
                width: parent.width
                card: pile.stock ? -1 : root.up
                visible: pile.stock || card >= 0
                selected: pile.available
                opacity: touch.pressed ? .72 : 1
            }
            MouseArea {
                id: touch
                objectName: pile.stock ? "ginStock" : "ginUp"
                anchors.fill: parent
                enabled: pile.available
                Accessible.role: Accessible.Button
                Accessible.name: pile.stock ? "Draw from stock" : "Take "+face.label
                onClicked: root.client.act([pile.stock ? 0 : 1])
            }
        }
    }
    GridLayout {
        visible: !root.ended
        Layout.fillWidth: true; Layout.fillHeight: true
        columns: root.wide ? 2 : 1
        columnSpacing: 20; rowSpacing: 12
        Item {
            Layout.fillWidth: true; Layout.fillHeight: true
            Layout.preferredWidth: 4; Layout.preferredHeight: 6
            Row {
                anchors.centerIn: parent
                spacing: 36
                readonly property real size: Math.min(174, (parent.height-50)/1.4, (parent.width-56)/2)
                Pile {
                    stock: true; width: parent.size
                    available: !root.game.turn && (root.game.phase==="draw" || root.game.phase==="stock")
                }
                Pile {
                    stock: false; width: parent.size
                    available: !root.game.turn && (root.offer || root.game.phase==="draw")
                }
            }
        }
        Rectangle {
            Layout.fillWidth: true; Layout.fillHeight: true
            Layout.preferredWidth: 6; Layout.preferredHeight: 5
            radius: 20; color: "#57092023"
            Column {
                anchors.centerIn: parent; width: parent.width-40; spacing: 14
                Label {
                    width: parent.width
                    text: {
                        if (root.game.turn) return "Rival’s turn"
                        if (root.offer) return "Take the "+root.name(root.up)+"?"
                        if (root.dropping) return root.pick < 0 ? "Choose a discard" : "Discard "+root.name(root.pick)+"?"
                        return "Draw a card"
                    }
                    font.pixelSize: 32; font.bold: true; color: "#ffdf94"
                }
                Label {
                    width: parent.width
                    objectName: "ginPrompt"
                    text: {
                        if (root.game.turn) {
                            if (root.game.phase === "drop") return root.game.rivalTook >= 0
                                ? "Your rival took the "+root.name(root.game.rivalTook)+" from the discard pile."
                                : "Your rival drew from the stock."
                            if (root.offer) return "Your rival can take the first card or pass."
                            return "Your rival is drawing a card."
                        }
                        if (root.offer) return "Tap the face-up card to keep it, or pass. If you both pass, the first player draws from the stock."
                        if (root.game.phase==="stock") return "You both passed. Tap the face-down stock."
                        if (!root.dropping) return "Tap the stock or take the "+root.name(root.up)+" from the discard pile."
                        if (root.pick < 0) return "You drew "+root.name(root.game.drawn)+". "
                            +(root.game.blocked >= 0 ? "You must keep it this turn. Tap a different card below." : "Tap a card below to see how much deadwood it leaves.")
                        if (!root.remaining) return "No deadwood left. Go gin for a 25-point bonus."
                        return "Deadwood after discard   "+root.remaining+"\n"
                                +(root.canKnock ? "Knock to end the hand or keep playing." : "You need 10 or less to knock.")
                    }
                }
                Row {
                    anchors.horizontalCenter: parent.horizontalCenter; spacing: 16
                    visible: !root.game.turn && (root.offer || root.dropping)
                    Action {
                        objectName: "ginPass"
                        visible: root.offer
                        text: "Pass"
                        onClicked: root.client.act([2])
                    }
                    Action {
                        objectName: "ginDiscard"
                        visible: root.dropping
                        text: "Discard"; enabled: root.pick >= 0; primary: !root.canKnock
                        onClicked: root.client.act([root.pick])
                    }
                    Action {
                        objectName: "ginKnock"
                        visible: root.dropping
                        text: root.remaining === 0 ? "Go gin" : "Knock"
                        enabled: root.canKnock; primary: root.canKnock
                        onClicked: root.client.act([root.pick, 1])
                    }
                }
            }
        }
    }
    component Rack: Item {
        id: rack
        required property var layout
        required property bool mine
        readonly property var cards: layout?.cards || []
        readonly property var shown: mine && root.preview ? root.preview : layout
        function groupFor(c) {
            const i = shown?.cards.indexOf(c) ?? -1
            return i < 0 ? 0 : shown.groups[i]
        }
        readonly property int cols: root.wide ? cards.length : Math.ceil(cards.length/2)
        readonly property real rowHeight: (height-48)/(root.wide ? 1 : 2)
        readonly property real cw: Math.max(1,Math.min(128,(width-8)/Math.max(cols,1)-8,(rowHeight-30)/1.4))
        Layout.fillWidth: true; Layout.fillHeight: root.ended
        Layout.preferredHeight: root.wide ? 236 : 476
        RowLayout {
            anchors { left: parent.left; right: parent.right; top: parent.top; leftMargin: 8; rightMargin: 8 }
            Label {
                font.pixelSize: 24; font.bold: true
                text: rack.mine ? (root.preview ? "After discard" : "Your hand") : "Rival’s hand"
            }
            Label {
                Layout.fillWidth: true
                font.pixelSize: 20; color: "#abffdf"
                text: {
                    if (!rack.shown) return ""
                    const parts = []
                    const { sets, runs, laidOff } = rack.shown
                    if (sets) parts.push(sets+(sets === 1 ? " set" : " sets"))
                    if (runs) parts.push(runs+(runs === 1 ? " run" : " runs"))
                    if (laidOff) parts.push(laidOff+" laid off")
                    return parts.length ? parts.join("   ·   ") : "No sets or runs"
                }
            }
            Label {
                font.pixelSize: 24; font.bold: true; color: "#ffdf94"
                text: "Deadwood  "+(rack.shown?.deadwood ?? 0)
            }
        }
        Repeater {
            model: rack.cards.length
            CardFace {
                id: piece
                required property int index
                readonly property int group: rack.groupFor(card)
                readonly property bool second: index >= rack.cols
                readonly property bool justDrawn: rack.mine && root.dropping && card === root.game.drawn
                readonly property bool playable: rack.mine && root.dropping && card !== root.game.blocked
                readonly property int across: second ? rack.cards.length-rack.cols : rack.cols
                objectName: (rack.mine ? "ginCard_" : "ginRival_")+card
                card: rack.cards[index] ?? -1
                width: rack.cw
                x: (rack.width-(width+8)*across)/2+4+(second ? index-rack.cols : index)*(width+8)
                y: 58+(second ? rack.rowHeight : 0)-(selected ? 14 : 0)
                selected: playable && card===root.pick
                Behavior on y { NumberAnimation { duration: 115 } }
                Rectangle {
                    anchors.fill: parent
                    radius: width*.08; color: "transparent"
                    border.color: "#82eaff"; border.width: 4
                    visible: piece.justDrawn && !piece.selected
                }
                Rectangle {
                    anchors.top: parent.bottom; anchors.topMargin: 6; height: 7
                    radius: 3
                    visible: !piece.selected
                    color: piece.group < 0 ? "#82caff" : piece.group ? "#76efb5" : "#ffcf70"
                    width: parent.width+(piece.group > 0 && rack.groupFor(rack.cards[piece.index+1])===piece.group
                                         && piece.index+1!==rack.cols ? 9 : 0)
                }
                MouseArea {
                    anchors.fill: parent; enabled: piece.playable
                    Accessible.name: piece.label; Accessible.role: Accessible.Button
                    onClicked: root.pick = piece.selected ? -1 : piece.card
                }
            }
        }
    }
    Rack { visible: root.ended; mine: false; layout: root.game.rival }
    Rack { mine: true; layout: root.game.mine }
    RowLayout {
        visible: root.ended
        Layout.fillWidth: true; Layout.preferredHeight: root.wide ? 98 : 124
        spacing: 16
        Column {
            Layout.fillWidth: true; spacing: 6
            Label {
                objectName: "ginResult"
                width: parent.width; font.pixelSize: 28; font.bold: true; color: "#ffdf94"
                text: !root.ended ? "" : root.game.finished ? (root.game.won ? "You won!" : "Rival won")
                      : root.game.winner < 0 ? "Drawn hand"
                      : (root.game.winner ? "Rival scores " : "You score ")+root.game.gain
            }
            Label { width: parent.width; text: root.game.message || "" }
        }
        Action {
            objectName: "ginNext"
            text: root.game.finished ? "New game" : "Next hand"
            primary: true
            onClicked: if (root.game.finished) root.client.start(0, root.game.variant); else root.client.act([-2])
        }
    }
}
