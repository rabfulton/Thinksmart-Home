import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Item {
    id: page
    required property var client
    property bool active: false
    readonly property bool wide: width > height
    readonly property bool quiz: client.gameId === "synonyms"
    readonly property bool coded: client.gameId === "codeword"
    readonly property bool links: !quiz && !coded
    readonly property var game: quiz ? client.synonyms : coded ? client.codeword : client.links
    readonly property real panelWidth: wide ? (links ? Math.min(440, width * .36) : Math.min(560, width * .46)) : width - 32
    readonly property real boardSize: Math.max(0, Math.min(wide ? width - panelWidth - 52 : width - 32, wide ? height - 32 : quiz ? Math.min(380, height - 750) : height - (coded ? 590 : 610)))

    Item {
        id: boardFrame
        objectName: "newWordBoardFrame"
        width: page.links && page.wide ? Math.max(0, page.width - page.panelWidth - 52) : page.quiz && !page.wide ? page.width - 32 : page.boardSize
        height: page.boardSize
        x: page.wide ? Math.max(12, (page.width - page.panelWidth - 28 - width) / 2) : (page.width - width) / 2
        y: page.wide ? (page.height - height) / 2 : 16
        CrosswordBoard { objectName: "crosswordBoard"; anchors.fill: parent; game: page.quiz ? page.client.links : page.game; visible: !page.quiz; active: page.active }
        ColumnLayout {
            anchors.fill: parent; anchors.margins: 16; spacing: 18; visible: page.quiz
            Item { visible: page.quiz && !page.client.synonyms.answered; Layout.fillHeight: true }
            Text { Layout.fillWidth: true; text: "Find the synonym"; color: Theme.muted; font.pixelSize: 25; horizontalAlignment: Text.AlignHCenter }
            Text { objectName: "synonymWord"; Layout.fillWidth: true; text: page.quiz ? page.game.word : ""; color: Theme.accent; font.pixelSize: Math.min(66, width / Math.max(5, text.length) * 1.4); font.weight: Font.DemiBold; horizontalAlignment: Text.AlignHCenter; wrapMode: Text.WordWrap }
            Text { Layout.fillWidth: true; visible: !page.client.synonyms.answered; text: "Which word has a similar meaning?"; color: Theme.muted; font.pixelSize: 20; horizontalAlignment: Text.AlignHCenter; wrapMode: Text.WordWrap }
            ScrollView {
                objectName: "synonymExplanationPane"
                visible: page.quiz && page.client.synonyms.answered
                Layout.fillWidth: true; Layout.fillHeight: true; Layout.minimumHeight: 100
                contentWidth: availableWidth; clip: true
                Text { objectName: "synonymExplanation"; width: parent.width; text: page.client.synonyms.explanation; color: Theme.ink; font.pixelSize: page.wide ? 24 : 22; wrapMode: Text.WordWrap; lineHeight: 1.15 }
            }
            Item { visible: page.quiz && !page.client.synonyms.answered; Layout.fillHeight: true }
        }
    }
    ColumnLayout {
        id: controls
        objectName: "newWordControls"
        x: page.wide ? page.width - page.panelWidth - 20 : 16
        y: page.wide ? 16 : boardFrame.y + boardFrame.height + 16
        width: page.panelWidth
        height: page.wide ? page.height - 32 : page.height - y - 16
        spacing: 10
        RowLayout {
            Layout.fillWidth: true; Layout.bottomMargin: 16; spacing: 10
            UiButton { objectName: "newWordBack"; iconName: "back"; description: "Choose a puzzle"; implicitWidth: 60; implicitHeight: 60; onClicked: page.client.showSelection() }
            Text { text: page.client.title; color: Theme.ink; font.pixelSize: 28; Layout.fillWidth: true }
            UiButton { objectName: "newWordKeepAwake"; iconName: page.client.keepAwake ? "lock" : "unlock"; selected: page.client.keepAwake; description: "Keep screen awake"; implicitWidth: 60; implicitHeight: 60; onClicked: page.client.keepAwake = !page.client.keepAwake }
            UiButton { objectName: "newWordHelp"; text: "?"; description: "How to play"; implicitWidth: 60; implicitHeight: 60; onClicked: help.open() }
        }
        RowLayout {
            Layout.fillWidth: true; spacing: 10; visible: !page.quiz
            UiButton { objectName: "newWordNew"; text: "New"; Layout.fillWidth: true; implicitHeight: 56; onClicked: confirm.open() }
            UiButton { objectName: "newWordHint"; text: "Hint"; Layout.fillWidth: true; implicitHeight: 56; enabled: !page.quiz && page.game.ready && !page.game.finished; onClicked: page.game.hint() }
        }
        Text { objectName: "newWordStatus"; text: !page.quiz && page.game.finished ? "Puzzle complete!" : page.game.status; color: !page.quiz && page.game.finished ? Theme.secondary : Theme.muted; font.pixelSize: 18; Layout.fillWidth: true; wrapMode: Text.WordWrap }
        WordGuessKeyboard { objectName: "codewordKeyboard"; visible: page.coded; objectPrefix: "code"; enterText: "Check"; Layout.fillWidth: true; Layout.preferredHeight: implicitHeight; game: page.client.codeword; active: page.active && page.coded; largeKeys: page.wide }
        Text { objectName: "linksDraft"; visible: page.links; text: page.client.links.draft; color: Theme.accent; font.pixelSize: 30; font.letterSpacing: 5; horizontalAlignment: Text.AlignHCenter; Layout.fillWidth: true; Layout.preferredHeight: 36 }
        LetterWheel { objectName: "linksWheel"; visible: !page.quiz && !page.coded; game: page.client.links; active: page.active; Layout.fillWidth: true; Layout.preferredHeight: page.wide ? 260 : 180 }
        RowLayout {
            visible: !page.quiz && !page.coded; Layout.fillWidth: true; spacing: 8
            UiButton { objectName: "linksClear"; text: "Clear"; description: "Clear word"; Layout.fillWidth: true; implicitHeight: 56; enabled: page.client.links.draft.length > 0; onClicked: page.client.links.backspace() }
            UiButton { objectName: "linksEnter"; text: "Enter"; primary: true; Layout.fillWidth: true; implicitHeight: 56; enabled: page.client.links.ready && !page.client.links.finished; onClicked: page.client.links.submit() }
        }
        ColumnLayout {
            visible: page.quiz; Layout.fillWidth: true; spacing: 10
            Repeater {
                model: page.quiz ? page.game.options : []
                UiButton {
                    required property var modelData
                    required property int index
                    objectName: "synonymOption_" + index
                    text: modelData.text; Layout.fillWidth: true; implicitHeight: 64
                    enabled: page.active && page.game.ready && !page.game.answered
                    opacity: 1
                    contentItem: Text { text: modelData.text; color: modelData.correct || modelData.selected ? Theme.accentInk : Theme.ink; font.family: Theme.font; font.pixelSize: 22; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
                    background: Rectangle { radius: 15; color: modelData.correct ? Theme.secondary : modelData.selected ? Theme.danger : Theme.raised; border.color: Theme.border }
                    onClicked: page.game.answer(index)
                }
            }
        }
        ScrollView {
            visible: !page.quiz || page.game.error.length > 0
            Layout.fillWidth: true; Layout.fillHeight: true; Layout.minimumHeight: 50
            contentWidth: availableWidth; clip: true
            Text { objectName: "newWordMessage"; width: parent.width; text: page.game.error.length ? page.game.error : page.quiz ? page.game.explanation : page.game.message; color: page.game.error.length ? Theme.danger : Theme.muted; font.pixelSize: 17; wrapMode: Text.WordWrap }
        }
        Item { visible: page.quiz && !page.game.error.length; Layout.fillHeight: true }
        UiButton { objectName: "codewordUndo"; visible: page.coded; text: "Undo"; Layout.fillWidth: true; implicitHeight: 56; enabled: page.client.codeword.canUndo; onClicked: page.client.codeword.undo() }
        UiButton { objectName: "synonymNext"; visible: page.quiz; text: page.game.ready ? "Next" : "New"; Layout.fillWidth: true; implicitHeight: 56; enabled: page.quiz && (!page.game.ready || page.game.answered); onClicked: page.client.synonyms.next() }
    }
    Popup {
        id: confirm; anchors.centerIn: parent; width: Math.min(440, page.width - 40); modal: true; padding: 20
        background: Rectangle { color: Theme.surface; border.color: Theme.border; radius: Theme.radius }
        contentItem: ColumnLayout {
            spacing: 16
            Text { text: "Start a new puzzle?"; color: Theme.ink; font.pixelSize: 24; Layout.fillWidth: true }
            Text { text: "Replaces this game only. Other puzzles are kept."; color: Theme.muted; font.pixelSize: 17; wrapMode: Text.WordWrap; Layout.fillWidth: true }
            RowLayout { Layout.fillWidth: true; UiButton { text: "Cancel"; Layout.fillWidth: true; onClicked: confirm.close() } UiButton { objectName: "newWordConfirm"; text: "New"; primary: true; Layout.fillWidth: true; onClicked: { page.client.newGame(); confirm.close() } } }
        }
    }
    Popup {
        id: help; anchors.centerIn: parent; width: Math.min(600, page.width - 40); height: Math.min(540, page.height - 40); modal: true; padding: 20
        background: Rectangle { color: Theme.surface; border.color: Theme.border; radius: Theme.radius }
        contentItem: ColumnLayout {
            spacing: 16
            Text { text: page.client.title; color: Theme.ink; font.pixelSize: 28 }
            ScrollView { Layout.fillWidth: true; Layout.fillHeight: true; contentWidth: availableWidth; Text { width: parent.width; text: page.quiz ? "Choose the one valid synonym from four words. The answer and its WordNet definition appear after your choice. Next gives another question; scores and the current question save automatically.\n\nSynonyms and definitions: Princeton WordNet 3.0." : page.coded ? "Each number represents one letter. Tap a numbered cell to highlight every matching number, then tap a letter. Each letter can belong to only one number; erase an existing assignment before reusing it. Given letters are fixed. Check reports missing or incorrect assignments. Undo reverses assignments; Hint fills one code.\n\nCodeword boards have a unique solution within the bundled vocabulary." : "Find the interlocking words using the six letters. Each letter may be used once per word. Tap letters then Enter, or draw across three or more letters and release. Clear removes the whole draft. Valid extra words earn bonuses. Hint reveals one target word.\n\nSpellings: ESDB/SCOWL."; color: Theme.muted; font.pixelSize: 18; wrapMode: Text.WordWrap } }
            RowLayout { Layout.fillWidth: true; UiButton { text: "Licence"; Layout.fillWidth: true; onClicked: licence.open() } UiButton { text: "Close"; Layout.fillWidth: true; onClicked: help.close() } }
        }
    }
    Popup {
        id: licence; anchors.centerIn: parent; width: Math.min(650, page.width - 40); height: Math.min(620, page.height - 40); modal: true; padding: 20
        background: Rectangle { color: Theme.surface; border.color: Theme.border; radius: Theme.radius }
        contentItem: ColumnLayout { spacing: 12; Text { text: "Puzzle & vocabulary licences"; color: Theme.ink; font.pixelSize: 23 } ScrollView { Layout.fillWidth: true; Layout.fillHeight: true; contentWidth: availableWidth; Text { width: parent.width; text: page.client.licence; color: Theme.muted; font.pixelSize: 16; wrapMode: Text.WordWrap } } UiButton { text: "Close"; Layout.fillWidth: true; onClicked: licence.close() } }
    }
    onActiveChanged: if (!active) { confirm.close(); help.close(); licence.close() }
}
