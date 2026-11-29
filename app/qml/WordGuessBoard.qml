import QtQuick

Item {
    id: board
    required property var game
    readonly property var rows: game.rows
    readonly property real cellSize: Math.floor(Math.max(0,Math.min((width-56)/5,(height-64)/6)))
    Grid {
        anchors.centerIn: parent; columns: 5; spacing: 8
        Repeater {
            model: 30
            Rectangle {
                required property int index
                readonly property var entry: board.rows[Math.floor(index/5)][index%5]
                objectName: "wordGuessCell_" + index
                width: board.cellSize; height: width; radius: 10
                color: entry.mark === 3 ? Theme.secondary : entry.mark === 2 ? Theme.accent : entry.mark === 1 ? Theme.border : entry.letter.length ? Theme.tint : Theme.raised
                border.color: entry.active ? Theme.accent : Theme.border; border.width: entry.active ? 2 : 1
                Accessible.role: Accessible.StaticText
                Accessible.name: (entry.letter || "Empty") + (entry.mark === 3 ? ", right place" : entry.mark === 2 ? ", wrong place" : entry.mark === 1 ? ", absent" : "")
                Text {
                    anchors.centerIn: parent; text: parent.entry.letter
                    color: parent.entry.mark >= 2 ? Theme.accentInk : Theme.ink
                    font.family: Theme.font; font.pixelSize: Math.max(12,Math.min(48,board.cellSize*.54)); font.weight: Font.DemiBold
                }
            }
        }
    }
}
