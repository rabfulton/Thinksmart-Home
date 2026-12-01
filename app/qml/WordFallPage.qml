import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Item {
    id: page
    required property var client
    property bool active: false
    readonly property var game: client.fall
    readonly property bool wide: width > height
    readonly property real panelWidth: wide ? Math.min(500, width * .42) : width - 32
    readonly property real boardSize: Math.max(0, Math.min(wide ? width - panelWidth - 52 : width - 32, wide ? height - 32 : height - 660))
    WordFallBoard {
        objectName: "wordFallBoard"; game: page.game; active: page.active
        width: page.boardSize; height: width
        x: page.wide ? Math.max(12, (page.width - page.panelWidth - 28 - width) / 2) : (page.width - width) / 2
        y: page.wide ? (page.height - height) / 2 : 16
        id: board
    }
    ColumnLayout {
        x: page.wide ? page.width - page.panelWidth - 20 : 16
        y: page.wide ? 16 : board.y + board.height + 16
        width: page.panelWidth; height: page.wide ? page.height - 32 : page.height - y - 16
        spacing: 10
        RowLayout {
            Layout.fillWidth: true; Layout.bottomMargin: 16; spacing: 10
            UiButton { objectName: "fallBack"; iconName: "back"; description: "Choose a puzzle"; implicitWidth: 60; implicitHeight: 60; onClicked: page.client.showSelection() }
            Text { text: "Word Fall"; color: Theme.ink; font.pixelSize: 28; Layout.fillWidth: true }
            UiButton { objectName: "fallKeepAwake"; iconName: page.client.keepAwake ? "lock" : "unlock"; selected: page.client.keepAwake; description: "Keep screen awake"; implicitWidth: 60; implicitHeight: 60; onClicked: page.client.keepAwake = !page.client.keepAwake }
        }
        RowLayout {
            Layout.fillWidth: true; spacing: 8
            UiButton { objectName: "fallClearMode"; text: "Normal"; selected: page.game.mode === "clear"; Layout.fillWidth: true; Layout.preferredWidth: 1; implicitHeight: 52; onClicked: page.game.mode = "clear" }
            UiButton { objectName: "fallEndlessMode"; text: "Endless"; selected: page.game.endless; Layout.fillWidth: true; Layout.preferredWidth: 1; implicitHeight: 52; onClicked: page.game.mode = "endless" }
            UiButton { objectName: "fallTitanMode"; text: "Titan"; selected: page.game.titan; Layout.fillWidth: true; Layout.preferredWidth: 1; implicitHeight: 52; onClicked: page.game.mode = "titan" }
        }
        RowLayout {
            Layout.fillWidth: true; spacing: 8
            Repeater {
                model: [{label: page.game.titan ? "LONGEST" : "SCORE", value: page.game.score}, {label: "BEST", value: page.game.best}]
                Rectangle {
                    required property var modelData
                    Layout.fillWidth: true; Layout.preferredWidth: 1; implicitHeight: 64; color: Theme.raised; radius: 12
                    Row { anchors.centerIn: parent; spacing: 14; Text { objectName: modelData.label === "BEST" ? "fallBestLabel" : "fallScoreLabel"; text: modelData.label; color: Theme.muted; font.pixelSize: 15; anchors.verticalCenter: parent.verticalCenter } Text { objectName: modelData.label === "BEST" ? "fallBestScore" : "fallCurrentScore"; text: modelData.value; color: Theme.accent; font.pixelSize: 30; font.weight: Font.DemiBold } }
                }
            }
        }
        Text { objectName: "fallStatus"; text: page.game.status; color: Theme.muted; font.pixelSize: 17; Layout.fillWidth: true; wrapMode: Text.WordWrap }
        RowLayout {
            Layout.fillWidth: true; spacing: 10
            Text { objectName: "fallWord"; text: page.game.word.length ? page.game.word : "Trace a word"; color: Theme.accent; font.pixelSize: page.game.word.length > 9 ? 23 : 30; Layout.fillWidth: true; elide: Text.ElideRight }
            Text { objectName: "fallSelectionScore"; text: page.game.word.length >= 3 ? (page.game.titan ? page.game.selectionScore + " letters" : "+" + page.game.selectionScore) : ""; color: Theme.secondary; font.pixelSize: 24 }
        }
        RowLayout {
            Layout.fillWidth: true; spacing: 8
            UiButton { objectName: "fallNew"; text: "New"; Layout.fillWidth: true; Layout.preferredWidth: 1; implicitHeight: 56; onClicked: { confirm.retrying = false; confirm.open() } }
            UiButton { objectName: "fallRetry"; text: "Retry"; Layout.fillWidth: true; Layout.preferredWidth: 1; implicitHeight: 56; enabled: page.game.ready; onClicked: { confirm.retrying = true; confirm.open() } }
            UiButton { objectName: "fallPause"; visible: page.game.endless; text: page.game.paused ? "Start" : "Pause"; Layout.fillWidth: true; Layout.preferredWidth: 1; implicitHeight: 56; enabled: page.game.ready && !page.game.finished; onClicked: page.game.paused = !page.game.paused }
        }
        RowLayout {
            Layout.fillWidth: true; spacing: 8
            UiButton { objectName: "fallUndo"; text: "Undo"; Layout.fillWidth: true; Layout.preferredWidth: 1; implicitHeight: 56; enabled: page.game.canUndo; onClicked: page.game.undo() }
            UiButton { objectName: "fallHelp"; text: "Help"; description: "How to play"; Layout.fillWidth: true; Layout.preferredWidth: 1; implicitHeight: 56; onClicked: help.open() }
            UiButton { objectName: "fallShuffle"; text: "Shuffle (" + page.game.shufflesLeft + ")"; Layout.fillWidth: true; Layout.preferredWidth: 1; implicitHeight: 56; enabled: page.game.canShuffle; onClicked: page.game.shuffle() }
        }
        ScrollView {
            Layout.fillWidth: true; Layout.fillHeight: true; Layout.minimumHeight: 48
            id: feedback
            contentWidth: availableWidth; clip: true
            Text { width: feedback.availableWidth; text: page.game.error.length ? page.game.error : page.game.message; color: page.game.error.length ? Theme.danger : Theme.muted; font.pixelSize: 18; wrapMode: Text.WordWrap }
        }
        UiButton { objectName: "fallEnter"; text: "Enter"; primary: true; Layout.fillWidth: true; implicitHeight: 80; font.pixelSize: 24; enabled: page.game.word.length >= 3 && (!page.game.endless || !page.game.paused); onClicked: page.game.submit() }
    }
    Popup {
        id: confirm; property bool retrying: false
        anchors.centerIn: parent; width: Math.min(460, page.width - 40); modal: true; padding: 20
        background: Rectangle { color: Theme.surface; border.color: Theme.border; radius: Theme.radius }
        onOpened: if (page.game.endless) page.game.paused = true
        contentItem: ColumnLayout {
            spacing: 16
            Text { text: confirm.retrying ? "Retry this board?" : "Start a new board?"; color: Theme.ink; font.pixelSize: 26; Layout.fillWidth: true }
            Text { text: "This mode’s score resets. Your best score and other puzzles are kept."; color: Theme.muted; font.pixelSize: 18; wrapMode: Text.WordWrap; Layout.fillWidth: true }
            RowLayout { Layout.fillWidth: true; spacing: 8; UiButton { text: "Cancel"; Layout.fillWidth: true; Layout.preferredWidth: 1; onClicked: confirm.close() } UiButton { objectName: "fallConfirm"; text: confirm.retrying ? "Retry" : "New"; primary: true; Layout.fillWidth: true; Layout.preferredWidth: 1; onClicked: { if (confirm.retrying) page.game.retry(); else page.game.newGame(); confirm.close() } } }
        }
    }
    Popup {
        id: help; objectName: "fallHelpDialog"; anchors.centerIn: parent; width: Math.min(620, page.width - 40); height: Math.min(590, page.height - 40); modal: true; padding: 20
        onOpened: if (page.game.endless) page.game.paused = true
        background: Rectangle { color: Theme.surface; border.color: Theme.border; radius: Theme.radius }
        contentItem: ColumnLayout {
            spacing: 16
            Text { text: "Word Fall"; color: Theme.ink; font.pixelSize: 28 }
            ScrollView {
                id: helpNotes
                Layout.fillWidth: true; Layout.fillHeight: true; contentWidth: availableWidth; clip: true
                Column {
                    width: helpNotes.availableWidth; spacing: 16
                    Text { objectName: "fallInstructions"; width: parent.width; text: page.game.instructions; color: Theme.muted; font.pixelSize: 19; wrapMode: Text.WordWrap }
                    Text { width: parent.width; text: "Trace words of 3–15 letters through neighbouring tiles, including diagonals. Use each tile once. Drag back to shorten your selection. Tap letters to build a word and press Enter; tapping a selected letter removes it and the letters after it. Release a drag to submit; valid words disappear and the remaining tiles fall down.\n\n★ wildcards stand for any one letter. They score zero letter points in Normal/Endless and count as one letter in Titan. Words resolve automatically; if several spellings fit, the first in dictionary order is used. Roughly three in every 64 tiles are wildcards, including new Endless tiles.\n\nNormal/Endless score = letter values × (word length − 2). Clearing every tile adds 50 bonus points, reduced by 10 per shuffle that round, down to zero. Common letters are worth 1; D/G 2; B/C/M/P 3; F/H/V/W/Y 4; K 5; J/X 8; Q/Z 10.\n\nNormal: no new tiles. Clear as much as possible. Retry restores exactly the same starting board.\n\nEndless: tap Start. Letters start arriving every three seconds and speed up by 0.25 seconds every 30 seconds of active play, down to one second. A stack reaching the top ends the game. Falling pauses while tracing, when reading help, on leaving the game or when the screen sleeps.\n\nTitan: start with a full board and aim for the longest word. Your score is the length of your longest accepted word, including wildcards. Shorter words clear space without adding to that score; no new letters fall. Words can have 3–15 letters. Each mode keeps its own board and best score.\n\nShuffle rearranges remaining letters and pauses Endless. Each mode allows six shuffles per round; the button shows how many remain. New or Retry resets the allowance; Undo does not restore uses. Undo restores the previous board and pauses Endless. Progress saves automatically.\n\nSpellings: ESDB/SCOWL. Game code: ThinkSmart Home (MIT)."; color: Theme.muted; font.pixelSize: 19; wrapMode: Text.WordWrap }
                }
            }
            UiButton { objectName: "fallHelpClose"; text: "Close"; Layout.fillWidth: true; onClicked: help.close() }
        }
    }
    onActiveChanged: if (!active) { confirm.close(); help.close() }
}
