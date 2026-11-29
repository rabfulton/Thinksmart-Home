import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import ThinkSmart.Puzzles 1.0

Rectangle {
    id: page
    property bool active: false
    property bool showBack: false
    readonly property bool wide: width > height
    readonly property var client: home.puzzles
    readonly property bool newWordGame: ["letterlinks","codeword","synonyms","wordfall","twentyquestions"].indexOf(client.gameId) >= 0
    readonly property bool wordGame: client.gameId === "wordguess"
    readonly property bool netGame: client.gameId === "net"
    readonly property bool tilesGame: client.gameId === "2048"
    readonly property real panelWidth: wide ? (wordGame ? Math.min(560,width*.46) : Math.min(400, width * .35)) : width - 32
    readonly property real boardSize: Math.floor(Math.max(0, Math.min(wide ? width - panelWidth - 52 : width - 32, wide ? height - 24 : height - (wordGame ? 580 : tilesGame ? 340 : netGame ? 520 : 540))))
    signal back()
    color: Theme.surface; radius: Theme.radius; border.color: Theme.border
    enabled: active
    onActiveChanged: if(!active) { newPuzzle.close(); instructions.close(); licence.close() }

    PuzzleSelection {
        objectName: "puzzleSelection"
        anchors.fill: parent; visible: page.client.choosing
        showBack: page.showBack; client: page.client
        onBack: page.back()
        onChoose: gameId => page.client.selectGame(gameId)
    }
    Loader {
        anchors.fill: parent
        active: page.newWordGame && !page.client.choosing
        sourceComponent: page.client.gameId === "twentyquestions" ? quizComponent : page.client.gameId === "wordfall" ? wordFallComponent : wordPuzzleComponent
    }
    Component { id: wordPuzzleComponent; WordPuzzlePage { client: page.client; active: page.active } }
    Component { id: quizComponent; TwentyQuestionsPage { client: page.client; active: page.active } }
    Component { id: wordFallComponent; WordFallPage { client: page.client; active: page.active } }
    Item {
        id: boardFrame
        visible: !page.client.choosing && !page.newWordGame
        objectName: "puzzleBoardFrame"
        x: page.wide ? Math.max(12, (page.width - page.panelWidth - 28 - width) / 2) : (page.width - width) / 2
        y: page.wide ? (page.height - height) / 2 : 16
        width: page.boardSize; height: width
        PuzzleBoard {
            id: board
            visible: !page.tilesGame && !page.wordGame
            objectName: "puzzleBoard"
            anchors.fill: parent
            client: page.client; palette: Theme.palette
            opacity: page.client.busy ? .35 : 1
            Accessible.role: Accessible.Pane
            Accessible.name: page.client.title + (page.netGame ? " board. Tap to rotate; hold to lock a tile." : " puzzle board. Select a number, then tap a cell.")
            MouseArea {
                anchors.fill: parent
                enabled: page.active && page.client.ready && !page.client.busy
                property bool held: false
                pressAndHoldInterval: 500
                onPressed: held = false
                onPressAndHold: mouse => { if(page.netGame){held = true;page.client.tap(mouse.x / width,mouse.y / height,2)} }
                onClicked: mouse => { if(!held)page.client.tap(mouse.x / width, mouse.y / height) }
            }
        }
        WordGuessBoard { objectName: "wordGuessBoard"; anchors.fill: parent; visible: page.wordGame; game: page.client.words }
        Tiles2048Board {
            objectName: "board2048"
            anchors.fill: parent; visible: page.tilesGame
            game: page.client.tiles; active: page.active && !page.client.choosing && page.tilesGame
        }
        Text {
            anchors.centerIn: parent
            visible: !page.wordGame && (page.client.busy || !page.client.ready)
            text: page.client.busy ? "Creating puzzle…" : "Choose a new puzzle"
            color: Theme.ink; font.pixelSize: 24
        }
    }
    ColumnLayout {
        id: controls
        objectName: "puzzleControls"
        visible: !page.client.choosing && !page.newWordGame
        x: page.wide ? page.width - page.panelWidth - 20 : 16
        y: page.wide ? 16 : boardFrame.y + boardFrame.height + 16
        width: page.panelWidth
        height: page.wide ? page.height - 32 : page.height - y - 16
        spacing: 10
        RowLayout {
            objectName: "puzzleControlHeader"
            Layout.fillWidth: true; Layout.bottomMargin: 20; spacing: 10
            UiButton { objectName: "puzzleChooseBack"; iconName: "back"; description: "Choose a puzzle"; implicitWidth: 60; implicitHeight: 60; enabled: !page.client.busy; onClicked: page.client.showSelection() }
            Text { text: page.client.title; color: Theme.ink; font.pixelSize: 28; Layout.fillWidth: true }
            UiButton { objectName: "puzzleKeepAwake"; iconName: page.client.keepAwake ? "lock" : "unlock"; selected: page.client.keepAwake; description: page.client.keepAwake ? "Screen stays awake; tap to allow sleep" : "Keep screen awake"; implicitWidth: 60; implicitHeight: 60; onClicked: page.client.keepAwake = !page.client.keepAwake }
            UiButton { objectName: "puzzlesHelp"; text: "?"; description: "How to play"; implicitWidth: 60; implicitHeight: 60; onClicked: instructions.open() }
        }
        RowLayout {
            visible: page.wordGame; Layout.fillWidth: true; spacing: 10
            UiButton { objectName: "wordNew"; text: "New"; description: "New word"; Layout.fillWidth: true; implicitHeight: 56; enabled: !page.client.busy; onClicked: newPuzzle.open() }
            UiButton { objectName: "wordHint"; text: "Hint"; description: "Reveal a letter or its position"; Layout.fillWidth: true; implicitHeight: 56; enabled: page.client.words.canHint; onClicked: page.client.words.hint() }
        }
        RowLayout {
            visible: page.tilesGame; Layout.fillWidth: true; spacing: 16
            Repeater {
                model: [{label: "SCORE", value: page.client.tiles.score}, {label: "BEST", value: page.client.tiles.best}]
                Rectangle {
                    required property var modelData
                    Layout.fillWidth: true; implicitHeight: 94
                    color: Theme.raised; radius: 16
                    Column {
                        anchors.centerIn: parent; spacing: 8
                        Text { anchors.horizontalCenter: parent.horizontalCenter; text: modelData.label; color: Theme.muted; font.pixelSize: 15 }
                        Text { anchors.horizontalCenter: parent.horizontalCenter; text: modelData.value; color: Theme.accent; font.pixelSize: 30; font.weight: Font.DemiBold }
                    }
                }
            }
        }
        Text {
            objectName: "puzzleStatus"
            text: page.newWordGame ? "" : page.wordGame ? page.client.words.status : page.tilesGame ? (page.client.tiles.gameOver ? "No moves left" : page.client.tiles.won ? "2048 reached! Keep going…" : "Slide matching tiles together") : page.client.completed ? "Puzzle complete!" : page.client.presets[page.client.presetIndex]
            color: page.client.completed ? Theme.accent : Theme.muted
            font.pixelSize: 18; Layout.fillWidth: true
        }
        GridLayout {
            objectName: "puzzleNumberPad"
            visible: !page.tilesGame && !page.netGame && !page.wordGame
            columns: page.wide ? 3 : 5
            Layout.fillWidth: true; columnSpacing: 8; rowSpacing: 8
            Repeater {
                model: page.client.order
                UiButton {
                    required property int index
                    objectName: "puzzleNumber_" + (index + 1)
                    text: String(index + 1)
                    description: "Select " + text
                    Layout.fillWidth: true; Layout.preferredWidth: 1
                    implicitHeight: page.wide ? 66 : 64; font.pixelSize: 30
                    primary: page.client.number === index + 1
                    enabled: !page.client.busy
                    onClicked: page.client.number = index + 1
                }
            }
        }
        RowLayout {
            visible: !page.tilesGame && !page.netGame && !page.wordGame; Layout.fillWidth: true; spacing: 8
            UiButton { objectName: "puzzlePencil"; text: "Pencil"; selected: page.client.pencil; description: page.client.pencil ? "Pencil notes on" : "Pencil notes off"; Layout.fillWidth: true; implicitHeight: 60; enabled: !page.client.busy; onClicked: page.client.pencil = !page.client.pencil }
            UiButton { objectName: "puzzleErase"; text: "Erase"; description: "Select eraser"; primary: page.client.number === 0; Layout.fillWidth: true; implicitHeight: 60; enabled: !page.client.busy; onClicked: page.client.number = 0 }
        }
        WordGuessKeyboard { objectName: "wordGuessKeyboard"; visible: page.wordGame; Layout.fillWidth: true; Layout.preferredHeight: implicitHeight; largeKeys: page.wide; game: page.client.words; active: page.active && !page.client.choosing && page.wordGame }
        RowLayout {
            visible: page.wordGame && !page.client.error.length; Layout.fillWidth: true; spacing: 12
            Repeater {
                model: [{label:"Right place",color:Theme.secondary},{label:"Wrong place",color:Theme.accent}]
                Row { required property var modelData; spacing: 6; Rectangle { width: 16; height: 16; radius: 4; color: modelData.color; anchors.verticalCenter: parent.verticalCenter } Text { text: modelData.label; color: Theme.muted; font.pixelSize: 15 } }
            }
        }
        GridLayout {
            visible: page.netGame; columns: page.wide ? 2 : 3; Layout.fillWidth: true
            columnSpacing: 10; rowSpacing: 10
            UiButton { objectName: "netClockwise"; text: "↻ Turn right"; selected: page.client.number === 0; Layout.fillWidth: true; implicitHeight: 66; enabled: !page.client.busy; onClicked: page.client.number = 0 }
            UiButton { objectName: "netAnticlockwise"; text: "↺ Turn left"; selected: page.client.number === 1; Layout.fillWidth: true; implicitHeight: 66; enabled: !page.client.busy; onClicked: page.client.number = 1 }
            UiButton { objectName: "netLock"; text: "Tile lock"; selected: page.client.number === 2; Layout.fillWidth: true; Layout.columnSpan: page.wide ? 2 : 1; implicitHeight: 66; enabled: !page.client.busy; onClicked: page.client.number = 2 }
        }
        Text { visible: page.netGame; text: "Connect every tile to the centre without loops. Highlighted wires are connected; shaded tiles are locked."; color: Theme.muted; font.pixelSize: 18; Layout.fillWidth: true; wrapMode: Text.WordWrap }
        Text {
            visible: !page.wordGame || !page.client.error.length
            text: page.wordGame ? page.client.words.message : page.netGame ? (page.client.number === 2 ? "Tap tiles to lock or unlock them." : "Tap to turn. Hold a tile to lock or unlock it.") : page.tilesGame ? "Swipe the board in any direction. Each tile merges once per move." : page.client.number === 0 ? "Tap cells to erase." : page.client.pencil ? "Tap cells to toggle pencil notes." : "Choose a number, then tap cells."
            color: Theme.muted; font.pixelSize: 16; Layout.fillWidth: true; wrapMode: Text.WordWrap
        }
        Text { visible: page.client.error.length > 0; text: page.client.error; color: Theme.danger; font.pixelSize: 15; Layout.fillWidth: true; wrapMode: Text.WordWrap }
        Item { Layout.fillHeight: true; Layout.minimumHeight: 0 }
        RowLayout {
            visible: !page.wordGame
            Layout.fillWidth: true; spacing: 8
            UiButton { visible: !page.wordGame; objectName: "puzzleUndo"; text: "Undo"; Layout.fillWidth: true; implicitHeight: 60; enabled: page.client.canUndo && !page.client.busy; onClicked: page.client.undo() }
            UiButton { visible: !page.wordGame; objectName: "puzzleRedo"; text: "Redo"; Layout.fillWidth: true; implicitHeight: 60; enabled: page.client.canRedo && !page.client.busy; onClicked: page.client.redo() }
            UiButton {
                objectName: "puzzleNew"; text: "New…"; description: "New puzzle"; Layout.fillWidth: true
                implicitHeight: 60; enabled: !page.client.busy
                onClicked: { newPuzzle.choice = page.client.gameId === "keen" ? 2 : page.client.presetIndex; newPuzzle.open() }
            }
        }
    }

    Popup {
        id: newPuzzle
        property int choice: 0
        anchors.centerIn: parent; width: Math.min(440, page.width - 40)
        height: Math.min(implicitHeight, page.height - 32)
        modal: true; padding: 20
        background: Rectangle { color: Theme.surface; border.color: Theme.border; radius: Theme.radius }
        contentItem: ColumnLayout {
            spacing: 12
            Text { text: "New " + page.client.title + " puzzle"; color: Theme.ink; font.pixelSize: 24; Layout.fillWidth: true }
            Text { text: "Replaces this game only. Your other puzzles are kept."; color: Theme.muted; font.pixelSize: 16; wrapMode: Text.WordWrap; Layout.fillWidth: true }
            ScrollView {
                visible: !page.tilesGame && !page.wordGame; Layout.fillWidth: true; Layout.fillHeight: true; Layout.preferredHeight: presetList.implicitHeight
                clip: true; contentWidth: availableWidth
                ColumnLayout {
                    id: presetList; width: parent.width; spacing: 8
                    Repeater {
                        model: page.client.presets
                        UiButton {
                            required property int index; required property string modelData
                            objectName: "puzzlePreset_" + index
                            text: modelData; selected: newPuzzle.choice === index
                            Layout.fillWidth: true; implicitHeight: 54
                            onClicked: newPuzzle.choice = index
                        }
                    }
                }
            }
            RowLayout {
                Layout.fillWidth: true
                UiButton { text: "Cancel"; Layout.fillWidth: true; onClicked: newPuzzle.close() }
                UiButton { objectName: "puzzleConfirmNew"; text: "Start"; primary: true; Layout.fillWidth: true; onClicked: { page.client.newGame(newPuzzle.choice); newPuzzle.close() } }
            }
        }
    }
    Popup {
        id: instructions
        anchors.centerIn: parent; width: Math.min(520,page.width - 40); modal: true; padding: 24
        background: Rectangle { color: Theme.surface; border.color: Theme.border; radius: Theme.radius }
        contentItem: ColumnLayout {
            spacing: 18
            Text { text: page.client.title; color: Theme.ink; font.pixelSize: 27 }
            Text {
                Layout.fillWidth: true; wrapMode: Text.WordWrap; color: Theme.ink; font.pixelSize: 19
                text: page.wordGame ? "Find the secret five-letter word in six guesses. Type a word and tap Enter. A right-place tile is correct; a wrong-place tile is in the word elsewhere. Dim tiles mark absent or extra letters. Repeated letters are only marked as many times as they occur in the answer. New starts another word after confirmation. Hint reveals a letter in the word or the numbered position of a letter already discovered. Hints stay visible, colour the keyboard and do not use a guess. Position 1 is the leftmost letter. Guesses cannot be undone." : page.netGame ? "Rotate tiles to connect every wire to the source in the centre, without closed loops. Choose Turn right or Turn left, then tap tiles. Hold a tile to lock or unlock it, or select Tile lock and tap. Locked tiles cannot be rotated. Wrapping boards connect opposite edges." : page.tilesGame ? "Swipe up, down, left or right to slide all tiles. Equal neighbours merge once per move, adding their new value to your score. Every successful move adds a 2 or, occasionally, a 4. Reach 2048, then keep going if you like. The game ends when no moves remain." : page.client.gameId === "solo"
                    ? "Fill each row, column and 3 × 3 box with the numbers 1–9, once each. The starting numbers stay fixed."
                    : "Fill each row and column with every number once. Numbers in each outlined cage must make its target using the shown operation. Subtraction and division can use either order. Numbers may repeat in a cage when they are in different rows and columns."
            }
            Text { visible: !page.tilesGame && !page.netGame && !page.wordGame; text: "Select a number, then tap cells to place it. Pencil toggles small notes; tapping again removes a note. Erase clears a cell. Progress is saved automatically.\n\nEngines: Simon Tatham’s Portable Puzzle Collection (MIT)."; Layout.fillWidth: true; wrapMode: Text.WordWrap; color: Theme.muted; font.pixelSize: 16 }
            Text { visible: page.wordGame; text: "British-English vocabulary: ESDB/SCOWL, Kevin Atkinson and contributors. Progress is saved automatically. Game code: ThinkSmart Home (MIT)."; Layout.fillWidth: true; wrapMode: Text.WordWrap; color: Theme.muted; font.pixelSize: 16 }
            RowLayout {
                Layout.fillWidth: true
                UiButton { visible: !page.tilesGame; text: "Licence"; onClicked: licence.open() }
                Item { Layout.fillWidth: true }
                UiButton { text: "Done"; onClicked: instructions.close() }
            }
        }
    }
    Popup {
        id: licence
        anchors.centerIn: parent; width: Math.min(620,page.width - 40); height: Math.min(660,page.height - 32); modal: true; padding: 24
        background: Rectangle { color: Theme.surface; border.color: Theme.border; radius: Theme.radius }
        contentItem: ColumnLayout {
            spacing: 16
            Text { text: "Puzzle & vocabulary licences"; color: Theme.ink; font.pixelSize: 23 }
            ScrollView {
                Layout.fillWidth: true; Layout.fillHeight: true; clip: true; contentWidth: availableWidth
                TextArea { text: page.client.licence; readOnly: true; wrapMode: TextEdit.WordWrap; color: Theme.ink; font.pixelSize: 16; background: null }
            }
            UiButton { text: "Done"; Layout.alignment: Qt.AlignRight; onClicked: licence.close() }
        }
    }
}
