import QtQuick

Item {
    id: board
    required property var game
    property bool active: false
    readonly property real tile: Math.floor(Math.min(width, height) / 8)
    Item {
        id: grid
        objectName: "wordFallGrid"
        anchors.centerIn: parent; width: board.tile * 8; height: width
        Grid {
            columns: 8
            Repeater {
                model: board.game.cells
                delegate: Rectangle {
                    required property var modelData
                    required property int index
                    objectName: "fallCell_" + index
                    width: board.tile; height: width; radius: 9
                    color: !modelData.letter.length ? Theme.surface : modelData.selected ? Theme.accent : Theme.raised
                    border.color: modelData.selected ? Theme.accent : modelData.wildcard ? Theme.secondary : Theme.border; border.width: modelData.letter.length ? 1 : 0
                    Text { objectName: "fallGlyph_" + index; anchors.centerIn: parent; text: modelData.wildcard ? "★" : modelData.letter; color: modelData.selected ? Theme.accentInk : modelData.wildcard ? Theme.secondary : Theme.ink; font.family: Theme.font; font.pixelSize: board.tile * .48; font.weight: Font.DemiBold }
                    Text { anchors.right: parent.right; anchors.bottom: parent.bottom; anchors.margins: 6; visible: modelData.letter.length && !board.game.titan; text: modelData.value; color: modelData.selected ? Theme.accentInk : Theme.muted; font.pixelSize: Math.max(12, board.tile * .2) }
                    Accessible.name: modelData.wildcard ? (board.game.titan ? "Wildcard, any letter" : "Wildcard, any letter, zero points") : modelData.letter.length ? (board.game.titan ? modelData.letter : modelData.letter + ", " + modelData.value + " points") : "Empty square"
                }
            }
        }
        Canvas {
            id: path
            z: -1 // Keep route strokes beneath the tile backgrounds and letter glyphs.
            anchors.fill: parent; opacity: .6
            property color lineColor: Theme.accent
            onLineColorChanged: requestPaint()
            onWidthChanged: requestPaint()
            onPaint: {
                const ctx = getContext("2d"); ctx.reset()
                const points = board.game.selection
                if (points.length < 2) return
                ctx.strokeStyle = lineColor; ctx.lineWidth = 6; ctx.lineCap = "round"; ctx.lineJoin = "round"
                ctx.beginPath()
                for (let i = 0; i < points.length; ++i) {
                    const x = (points[i] % 8 + .5) * board.tile, y = (Math.floor(points[i] / 8) + .5) * board.tile
                    if (i === 0) ctx.moveTo(x, y); else ctx.lineTo(x, y)
                }
                ctx.stroke()
            }
            Connections { target: board.game; function onChanged() { path.requestPaint() } }
        }
        MouseArea {
            anchors.fill: parent; preventStealing: true
            enabled: board.active && board.game.ready && !board.game.finished && (!board.game.endless || !board.game.paused)
            onPressed: mouse => board.game.pointerPress(mouse.x / board.tile, mouse.y / board.tile)
            onPositionChanged: mouse => { if (pressed) board.game.pointerMove(mouse.x / board.tile, mouse.y / board.tile) }
            onReleased: mouse => board.game.pointerRelease(mouse.x / board.tile, mouse.y / board.tile)
            onCanceled: board.game.cancel()
        }
        Rectangle {
            anchors.fill: parent; visible: board.game.endless && board.game.paused && !board.game.finished
            color: Theme.surface; opacity: .85; radius: 12
            Text { anchors.centerIn: parent; text: "Paused\nTap Start to play"; color: Theme.ink; font.pixelSize: 28; horizontalAlignment: Text.AlignHCenter }
        }
    }
}
