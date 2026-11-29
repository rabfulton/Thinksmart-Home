import QtQuick
import QtQuick.Controls

Item {
    id: board
    required property var game
    property bool active: false
    readonly property real tile: Math.floor(Math.min(width / Math.max(1, game.columns), height / Math.max(1, game.rowCount)))
    Grid {
        anchors.centerIn: parent
        columns: board.game.columns
        Repeater {
            model: board.game.cells
            delegate: Rectangle {
                required property var modelData
                required property int index
                objectName: "crosswordCell_" + index
                width: board.tile; height: board.tile
                color: !modelData.open ? "transparent" : modelData.selected ? Theme.tint : modelData.given ? Theme.border : Theme.raised
                border.width: modelData.open ? (modelData.selected ? 2 : 1) : 0
                border.color: modelData.selected ? Theme.accent : Theme.surface
                radius: 5
                Text { x: 5; y: 3; visible: modelData.code > 0; text: modelData.code; color: modelData.selected ? Theme.accent : Theme.muted; font.pixelSize: Math.max(11, board.tile * .22) }
                Text { anchors.centerIn: parent; anchors.verticalCenterOffset: modelData.code ? 5 : 0; text: modelData.letter; color: modelData.given ? Theme.secondary : Theme.ink; font.family: Theme.font; font.pixelSize: Math.max(18, board.tile * .48); font.weight: Font.DemiBold }
                MouseArea { anchors.fill: parent; enabled: board.active && modelData.open; onClicked: board.game.selectCell(index) }
                Accessible.name: !modelData.open ? "" : modelData.code ? "Code " + modelData.code + (modelData.letter.length ? ": " + modelData.letter : ", blank") : modelData.letter.length ? modelData.letter : "Blank letter"
            }
        }
    }
}
