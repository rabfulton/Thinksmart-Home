import QtQuick
import QtQuick.Controls

Item {
    id: keyboard
    required property var game
    property bool active: false
    property string objectPrefix: "word"
    property string enterText: "Enter"
    property bool largeKeys: false
    readonly property real keyWidth: Math.max(44,(width-27)/10)
    implicitWidth: 470
    implicitHeight: keyColumn.implicitHeight
    component Key: Button {
        id: key
        property string letter: ""
        property int mark: keyboard.game.keyboard[letter] || 0
        width: keyboard.keyWidth; height: keyboard.largeKeys ? 68 : 56
        enabled: keyboard.active && keyboard.game.ready && !keyboard.game.finished
        Accessible.name: letter === "⌫" ? "Delete letter" : letter === keyboard.enterText ? "Submit or check" : letter
        contentItem: Text { text: key.letter; color: key.mark >= 2 ? Theme.accentInk : Theme.ink; font.family: Theme.font; font.pixelSize: key.letter === keyboard.enterText ? (keyboard.largeKeys ? 18 : 15) : (keyboard.largeKeys ? 26 : 22); font.weight: Font.DemiBold; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
        background: Rectangle { radius: 10; color: key.down ? Theme.tint : key.mark === 3 ? Theme.secondary : key.mark === 2 ? Theme.accent : key.mark === 1 ? Theme.border : Theme.raised; border.color: key.activeFocus ? Theme.accent : Theme.border }
        onClicked: if(letter === keyboard.enterText)keyboard.game.submit();else if(letter === "⌫")keyboard.game.backspace();else keyboard.game.typeLetter(letter)
    }
    Column {
        id: keyColumn; width: keyboard.width; spacing: 8
    Row {
        anchors.horizontalCenter: parent.horizontalCenter; spacing: 3
        Repeater { model: "QWERTYUIOP".split(""); Key { required property string modelData; letter: modelData; objectName: keyboard.objectPrefix + "Key_" + modelData } }
    }
    Row {
        anchors.horizontalCenter: parent.horizontalCenter; spacing: 3
        Repeater { model: "ASDFGHJKL".split(""); Key { required property string modelData; letter: modelData; objectName: keyboard.objectPrefix + "Key_" + modelData } }
    }
    Row {
        anchors.horizontalCenter: parent.horizontalCenter; spacing: 3
        Key { objectName: keyboard.objectPrefix + "Enter"; letter: keyboard.enterText; width: keyboard.keyWidth*1.5 }
        Repeater { model: "ZXCVBNM".split(""); Key { required property string modelData; letter: modelData; objectName: keyboard.objectPrefix + "Key_" + modelData } }
        Key { objectName: keyboard.objectPrefix + "Delete"; letter: "⌫"; width: keyboard.keyWidth*1.5 }
    }
    }
}
