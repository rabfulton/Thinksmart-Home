import QtQuick
import QtQuick.Layouts

Rectangle {
    id: board
    required property var game
    property bool active: false
    color: Theme.border; radius: 20
    function tileColor(value) {
        if(!value)return Theme.raised
        const level = Math.log(value) / Math.LN2
        const base = level > 10 ? Theme.secondary : Theme.accent
        return Qt.tint(Theme.raised, Qt.rgba(base.r, base.g, base.b, Math.min(.96, .12 + level * .075)))
    }
    function tileInk(value) {
        const background = tileColor(value)
        const light = background.r * .2126 + background.g * .7152 + background.b * .0722 > .48
        const inkLight = Theme.ink.r * .2126 + Theme.ink.g * .7152 + Theme.ink.b * .0722 > .48
        return light === inkLight ? Theme.accentInk : Theme.ink
    }
    GridLayout {
        anchors.fill: parent; anchors.margins: 12
        columns: 4; rowSpacing: 12; columnSpacing: 12
        Repeater {
            model: 16
            Rectangle {
                id: tile
                required property int index
                readonly property int value: board.game.cells[index] || 0
                objectName: "tile2048_" + index
                Layout.fillWidth: true; Layout.fillHeight: true
                Layout.preferredWidth: 1; Layout.preferredHeight: 1
                color: board.tileColor(value); radius: 14
                Accessible.role: Accessible.StaticText
                Accessible.name: value ? String(value) : "Empty cell"
                Behavior on color { enabled: board.active; ColorAnimation { duration: 110 } }
                onValueChanged: if(board.active && value)pop.restart()
                NumberAnimation { id: pop; target: tile; property: "scale"; from: .94; to: 1; duration: 130; easing.type: Easing.OutCubic }
                Text {
                    anchors.centerIn: parent; text: tile.value || ""
                    color: board.tileInk(tile.value); font.family: Theme.font; font.weight: Font.Bold
                    font.pixelSize: Math.min(64,tile.width * (text.length > 4 ? .24 : text.length > 3 ? .30 : .41))
                }
            }
        }
    }
    MouseArea {
        objectName: "board2048Swipe"
        anchors.fill: parent; enabled: board.active && board.game.ready
        preventStealing: true
        property point origin
        onPressed: mouse => { origin = Qt.point(mouse.x,mouse.y) }
        onReleased: mouse => {
            const dx = mouse.x - origin.x, dy = mouse.y - origin.y
            if(Math.max(Math.abs(dx),Math.abs(dy)) < Math.max(28,width*.06))return
            board.game.move(Math.abs(dx) > Math.abs(dy) ? (dx > 0 ? 1 : 0) : (dy > 0 ? 3 : 2))
        }
    }
}
