import QtQuick

Item {
    id: wheel
    required property var game
    property bool active: false
    readonly property real keySize: Math.min(74, width / 4.5, height / 3.5)
    readonly property real ring: Math.min(width / 2 - keySize / 2 - 8, height / 2 - keySize / 2 - 8)
    Repeater {
        model: wheel.game.letters.split("")
        delegate: Rectangle {
            required property string modelData
            required property int index
            objectName: "linkLetter_" + modelData
            x: wheel.width / 2 + wheel.ring * Math.cos(index * Math.PI / 3 - Math.PI / 2) - width / 2
            y: wheel.height / 2 + wheel.ring * Math.sin(index * Math.PI / 3 - Math.PI / 2) - height / 2
            width: wheel.keySize; height: width; radius: width / 2
            color: wheel.game.draft.indexOf(modelData) >= 0 ? Theme.accent : Theme.raised
            border.color: Theme.border
            Text { anchors.centerIn: parent; text: modelData; color: wheel.game.draft.indexOf(modelData) >= 0 ? Theme.accentInk : Theme.ink; font.pixelSize: 30; font.weight: Font.DemiBold }
            Accessible.name: "Letter " + modelData
        }
    }
    MouseArea {
        anchors.fill: parent; enabled: wheel.active && wheel.game.ready && !wheel.game.finished
        preventStealing: true
        property int visited: 0
        function addLetter(px, py) {
            for (let i = 0; i < wheel.game.letters.length; ++i) {
                const x = wheel.width / 2 + wheel.ring * Math.cos(i * Math.PI / 3 - Math.PI / 2)
                const y = wheel.height / 2 + wheel.ring * Math.sin(i * Math.PI / 3 - Math.PI / 2)
                if (Math.hypot(px - x, py - y) <= wheel.keySize / 2) {
                    const letter = wheel.game.letters[i]
                    if (wheel.game.draft.indexOf(letter) < 0) { wheel.game.typeLetter(letter); ++visited }
                    break
                }
            }
        }
        onPressed: mouse => { visited = 0; addLetter(mouse.x, mouse.y) }
        onPositionChanged: mouse => { if (pressed) addLetter(mouse.x, mouse.y) }
        onReleased: { if (visited >= 3) wheel.game.submit(); visited = 0 }
        onCanceled: visited = 0
    }
}
