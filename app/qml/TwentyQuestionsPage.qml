import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Item {
    id: page
    required property var client
    property bool active: false
    readonly property var game: client.quiz
    readonly property bool wide: width > height
    ColumnLayout {
        anchors.fill: parent; anchors.margins: 20; spacing: 14
        RowLayout {
            Layout.fillWidth: true; spacing: 10
            UiButton { objectName: "quizBack"; iconName: "back"; description: "Choose a puzzle"; implicitWidth: 60; implicitHeight: 60; onClicked: page.client.showSelection() }
            Text { text: "20 Questions"; color: Theme.ink; font.pixelSize: 30; Layout.fillWidth: true }
            UiButton { objectName: "quizStats"; text: "Progress"; onClicked: progress.open() }
            UiButton { objectName: "quizKeepAwake"; iconName: page.client.keepAwake ? "lock" : "unlock"; selected: page.client.keepAwake; description: "Keep screen awake"; implicitWidth: 60; implicitHeight: 60; onClicked: page.client.keepAwake = !page.client.keepAwake }
            UiButton { objectName: "quizHelp"; text: "?"; description: "About 20 Questions"; implicitWidth: 60; implicitHeight: 60; onClicked: help.open() }
        }
        RowLayout {
            Layout.fillWidth: true
            Text { objectName: "quizPosition"; text: !page.game.ready ? "Ready to learn?" : page.game.finished ? "Round complete" : "Question " + page.game.number + " of 20"; color: Theme.ink; font.pixelSize: 21; Layout.fillWidth: true }
            Text { objectName: "quizScore"; text: "Score " + page.game.score + " / 20"; color: Theme.accent; font.pixelSize: 23; font.weight: Font.DemiBold }
        }
        Rectangle {
            Layout.fillWidth: true; implicitHeight: 6; radius: 3; color: Theme.raised
            Rectangle { width: parent.width * (page.game.finished ? 1 : page.game.ready ? (page.game.number - 1 + (page.game.answered ? 1 : 0)) / 20 : 0); height: parent.height; radius: 3; color: Theme.accent }
        }
        Text { visible: page.game.reviewing; text: "Weak-spot practice · missed questions first, with the same balanced mix"; Layout.fillWidth: true; wrapMode: Text.WordWrap; color: Theme.secondary; font.pixelSize: 17 }
        Text { objectName: "quizError"; visible: text.length; text: page.game.error; color: Theme.danger; font.pixelSize: 19; Layout.fillWidth: true; wrapMode: Text.WordWrap }
        ScrollView {
            id: body; objectName: "quizBody"
            Layout.fillWidth: true; Layout.fillHeight: true
            contentWidth: availableWidth; clip: true
            GridLayout {
                width: body.availableWidth; columns: page.wide ? 2 : 1; columnSpacing: 28; rowSpacing: 20
                ColumnLayout {
                    visible: page.game.ready && !page.game.finished
                    Layout.fillWidth: true; Layout.preferredWidth: page.wide ? 3 : 1; Layout.alignment: Qt.AlignTop
                    spacing: 14
                    Text { text: page.game.category + " · " + page.game.kind; color: Theme.secondary; font.pixelSize: 18; Layout.fillWidth: true; wrapMode: Text.WordWrap }
                    Text { objectName: "quizPrompt"; text: page.game.prompt; color: Theme.ink; font.pixelSize: 28; font.family: Theme.font; Layout.fillWidth: true; wrapMode: Text.WordWrap }
                    RowLayout {
                        objectName: "quizSequence"; visible: page.game.sequence.length > 0
                        Layout.fillWidth: true; spacing: 8
                        Repeater { model: page.game.sequence; QuizSymbol { required property var modelData; symbol: modelData; Layout.fillWidth: true; Layout.preferredWidth: 1; Layout.preferredHeight: Math.min(116, width); Accessible.name: "Pattern card: " + modelData.shape + ", " + modelData.count + (modelData.filled ? " filled" : " outline") + (modelData.shape === "arrow" ? ", pointing " + ["up", "right", "down", "left"][modelData.angle / 90] : "") + (modelData.corner >= 0 ? ", dot " + ["top left", "top right", "bottom right", "bottom left"][modelData.corner] : "") } }
                        QuizSymbol { missing: true; Layout.fillWidth: true; Layout.preferredWidth: 1; Layout.preferredHeight: Math.min(116, width) }
                    }


                }
                ColumnLayout {
                    visible: page.game.ready && !page.game.finished
                    Layout.fillWidth: true; Layout.preferredWidth: page.wide ? 2 : 1; Layout.alignment: Qt.AlignTop; spacing: 18
                    Text { objectName: "quizFeedback"; text: page.game.feedback; color: page.game.answered ? Theme.accent : Theme.muted; font.pixelSize: 25; font.weight: page.game.answered ? Font.DemiBold : Font.Normal; Layout.fillWidth: true; wrapMode: Text.WordWrap }
                    Text { objectName: "quizChosenAnswer"; visible: page.game.answered; text: "Your answer: " + page.game.chosenAnswer; color: Theme.muted; font.pixelSize: 21; Layout.fillWidth: true; wrapMode: Text.WordWrap }
                    UiButton { objectName: "quizSource"; visible: page.game.answered && page.game.source.indexOf("CC BY 4.0") >= 0; text: "Book exercise & answer"; Layout.fillWidth: true; onClicked: sourcePopup.open() }
                    QuizSymbol { objectName: "quizCorrectSymbol"; visible: page.game.answered && page.game.sequence.length > 0; symbol: page.game.answerSymbol; Layout.alignment: Qt.AlignHCenter; Layout.preferredWidth: 124; Layout.preferredHeight: 124 }
                    Text { objectName: "quizExplanation"; text: page.game.explanation; visible: text.length; color: Theme.ink; font.pixelSize: 23; Layout.fillWidth: true; wrapMode: Text.WordWrap }
                    Text { visible: page.game.answered; text: page.game.source; color: Theme.muted; font.pixelSize: 16; Layout.fillWidth: true; wrapMode: Text.WordWrap }
                    GridLayout {
                        objectName: "quizChoices"; visible: !page.game.answered
                        Layout.fillWidth: true; columns: page.game.sequence.length ? 2 : 1; columnSpacing: 12; rowSpacing: 12
                        Repeater {
                            model: page.game.options
                            UiButton {
                                id: option
                                required property int index
                                required property var modelData
                                readonly property bool graphical: page.game.sequence.length > 0
                                objectName: "quizOption_" + index
                                text: modelData.text; description: text
                                Layout.fillWidth: true; Layout.preferredWidth: 1; implicitWidth: 1
                                implicitHeight: graphical ? 136 : Math.max(72, answerText.implicitHeight + 28)
                                enabled: page.active && !page.game.answered
                                contentItem: Item {
                                    Text { id: answerText; anchors.fill: parent; visible: !option.graphical; objectName: "quizOptionText_" + option.index; text: option.text; font.family: Theme.font; font.pixelSize: 24; color: Theme.ink; wrapMode: Text.WordWrap; verticalAlignment: Text.AlignVCenter; horizontalAlignment: Text.AlignHCenter }
                                    QuizSymbol { visible: option.graphical; symbol: option.modelData.symbol; anchors.centerIn: parent; width: Math.min(110, parent.width); height: 110 }
                                }
                                onClicked: { body.contentItem.contentY = 0; page.game.answer(index) }
                            }
                        }
                    }
                    Rectangle { Layout.fillWidth: true; implicitHeight: 1; color: Theme.border }
                    Text { text: "ROUND BEST  " + page.game.best + " / 20\nALL-TIME ACCURACY  " + (page.game.attempts ? page.game.accuracy + "%" : "—") + "\nTO REVISIT  " + page.game.reviewCount; lineHeight: 1.5; color: Theme.muted; font.pixelSize: 17; Layout.fillWidth: true; wrapMode: Text.WordWrap }
                    Text { visible: !page.game.answered; text: "Choose one answer. Read the explanation, then tap Next. Your round saves automatically; you can leave and return."; color: Theme.muted; font.pixelSize: 18; Layout.fillWidth: true; wrapMode: Text.WordWrap }
                }
                ColumnLayout {
                    visible: page.game.finished
                    Layout.fillWidth: true; Layout.columnSpan: page.wide ? 2 : 1; spacing: 18
                    Text { objectName: "quizResult"; text: "Your score: " + page.game.score + " / 20"; color: Theme.accent; font.pixelSize: 36; font.weight: Font.DemiBold; Layout.fillWidth: true }
                    Text { text: page.game.score === 20 ? "A perfect round. Come back for a new mix." : "Every explanation is a chance to learn. Practise weak spots to revisit the questions you missed."; color: Theme.ink; font.pixelSize: 23; Layout.fillWidth: true; wrapMode: Text.WordWrap }
                    Repeater {
                        model: page.game.statistics
                        RowLayout {
                            required property var modelData
                            Layout.fillWidth: true
                            Text { text: modelData.category; color: Theme.ink; font.pixelSize: 23; Layout.fillWidth: true }
                            Text { text: modelData.roundCorrect + " / " + modelData.roundSeen; color: Theme.accent; font.pixelSize: 23 }
                        }
                    }
                    Text { text: "Best " + page.game.best + " / 20 · " + page.game.rounds + " completed rounds\n" + page.game.reviewCount + " questions to revisit · " + page.game.secureCount + " secure"; color: Theme.muted; font.pixelSize: 20; Layout.fillWidth: true; wrapMode: Text.WordWrap }
                }
            }
        }
        RowLayout {
            Layout.fillWidth: true; spacing: 10
            UiButton { objectName: "quizNew"; text: "New round"; Layout.fillWidth: true; Layout.preferredWidth: 1; onClicked: { confirm.reviewing = false; confirm.open() } }
            UiButton { objectName: "quizReview"; text: "Practise"; description: "Practise weak spots"; Layout.fillWidth: true; Layout.preferredWidth: 1; enabled: page.game.ready && page.game.reviewCount > 0; onClicked: { confirm.reviewing = true; confirm.open() } }
            UiButton { objectName: "quizNext"; text: page.game.number === 20 ? "Results" : "Next"; primary: true; Layout.fillWidth: true; Layout.preferredWidth: 1; enabled: page.game.answered; onClicked: { page.game.next(); body.contentItem.contentY = 0 } }
        }
    }
    Popup {
        id: confirm; property bool reviewing: false
        anchors.centerIn: parent; width: Math.min(520, page.width - 40); modal: true; padding: 20
        background: Rectangle { color: Theme.surface; border.color: Theme.border; radius: Theme.radius }
        contentItem: ColumnLayout {
            spacing: 18
            Text { text: confirm.reviewing ? "Practise weak spots?" : "Start twenty new questions?"; color: Theme.ink; font.pixelSize: 26; wrapMode: Text.WordWrap; Layout.fillWidth: true }
            Text { text: page.game.finished ? "Your results and progress are kept." : page.game.ready ? "This replaces your current round. Answered questions still count towards your learning progress; your best scores are kept." : page.game.error.length ? "A damaged save will be backed up before starting fresh." : "A balanced mix of words, usage and logic. Take your time and learn from every explanation."; color: Theme.muted; font.pixelSize: 20; wrapMode: Text.WordWrap; Layout.fillWidth: true }
            RowLayout {
                Layout.fillWidth: true; spacing: 10
                UiButton { text: "Cancel"; Layout.fillWidth: true; Layout.preferredWidth: 1; onClicked: confirm.close() }
                UiButton { objectName: "quizConfirm"; text: "Start"; primary: true; Layout.fillWidth: true; Layout.preferredWidth: 1; onClicked: { page.game.newRound(confirm.reviewing); confirm.close(); body.contentItem.contentY = 0 } }
            }
        }
    }
    Popup {
        id: progress
        anchors.centerIn: parent; width: Math.min(620, page.width - 40); height: Math.min(660, page.height - 40); modal: true; padding: 22
        background: Rectangle { color: Theme.surface; border.color: Theme.border; radius: Theme.radius }
        contentItem: ColumnLayout {
            spacing: 18
            Text { text: "Your learning progress"; color: Theme.ink; font.pixelSize: 28 }
            ScrollView {
                id: progressScroll; Layout.fillWidth: true; Layout.fillHeight: true; contentWidth: availableWidth; clip: true
                ColumnLayout {
                    width: progressScroll.availableWidth; spacing: 18
                    Text { text: page.game.attempts + " answers · " + page.game.rounds + " completed rounds\n" + (page.game.attempts ? page.game.accuracy + "% accuracy" : "Your progress starts with your first answer."); color: Theme.accent; font.pixelSize: 22; Layout.fillWidth: true; wrapMode: Text.WordWrap }
                    Repeater { model: page.game.statistics; Text { required property var modelData; text: modelData.category + ": " + (modelData.seen ? modelData.accuracy + "%  (" + modelData.correct + "/" + modelData.seen + ")" : "not attempted yet"); color: Theme.ink; font.pixelSize: 21; Layout.fillWidth: true; wrapMode: Text.WordWrap } }
                    Text { text: page.game.reviewCount + " questions to revisit\n" + page.game.secureCount + " questions secure\n\nA question becomes secure after correct answers on three separate days since the last mistake. Repeating it today will not advance that count. Progress is stored on this device."; color: Theme.muted; font.pixelSize: 19; Layout.fillWidth: true; wrapMode: Text.WordWrap }
                }
            }
            UiButton { objectName: "quizProgressClose"; text: "Close"; Layout.fillWidth: true; onClicked: progress.close() }
        }
    }
    Popup {
        id: help
        anchors.centerIn: parent; width: Math.min(650, page.width - 40); height: Math.min(660, page.height - 40); modal: true; padding: 22
        background: Rectangle { color: Theme.surface; border.color: Theme.border; radius: Theme.radius }
        contentItem: ColumnLayout {
            spacing: 18
            Text { text: "A score of questions"; color: Theme.ink; font.pixelSize: 28 }
            ScrollView {
                id: helpScroll; Layout.fillWidth: true; Layout.fillHeight: true; contentWidth: availableWidth; clip: true
                Text { width: helpScroll.availableWidth; text: "Twenty questions: six vocabulary, four context, three usage, three connections, one critical-reasoning question, one reasoning or probability question and two visual patterns. The order and answer positions change each round.\n\nOne point per correct answer, no timer. You can answer only once. Read the explanation before tapping Next; after question twenty, tap Results.\n\nNew round replaces the current round and keeps your progress. Practise weak spots prioritises questions you missed while retaining the balanced mix. Normal and practice rounds have separate best scores.\n\nProgress saves automatically. Leaving, sleeping or restarting does not reset your round. The header lock remembers your preference, as in other puzzles.\n\nLanguage questions use British English. Vocabulary meanings derive from Princeton WordNet 3.0 under its original licence. Text logic is adapted from Van Cleave’s Introduction to Logic and Critical Thinking and forall x: Calgary (CC BY 4.0). Tap Book exercise & answer after answering to check its original wording and published key. Our touch choices and teaching explanations are adaptations. Visual patterns are original ThinkSmart material (MIT). For deduction, rules have no exceptions: A cannot occur without B when A implies B. This is a practice game, not a proficiency qualification.\n\nAll questions work offline. No cloud account or new download is needed. Full vocabulary notices are available from the Puzzles licence screen."; color: Theme.ink; font.pixelSize: 20; wrapMode: Text.WordWrap }
            }
            RowLayout {
                Layout.fillWidth: true; spacing: 10
                UiButton { objectName: "quizLicences"; text: "Licences"; Layout.fillWidth: true; Layout.preferredWidth: 1; onClicked: licences.open() }
                UiButton { objectName: "quizHelpClose"; text: "Close"; Layout.fillWidth: true; Layout.preferredWidth: 1; onClicked: help.close() }
            }
        }
    }
    Popup {
        id: licences
        anchors.centerIn: parent; width: Math.min(650, page.width - 40); height: Math.min(660, page.height - 40); modal: true; padding: 22
        background: Rectangle { color: Theme.surface; border.color: Theme.border; radius: Theme.radius }
        contentItem: ColumnLayout {
            spacing: 18
            Text { text: "Sources & licences"; color: Theme.ink; font.pixelSize: 28 }
            ScrollView { id: licenceScroll; Layout.fillWidth: true; Layout.fillHeight: true; contentWidth: availableWidth; clip: true; Text { width: licenceScroll.availableWidth; text: page.game.sourceNotes + "\n\n" + page.client.licence; color: Theme.ink; font.pixelSize: 16; wrapMode: Text.WordWrap } }
            UiButton { objectName: "quizLicencesClose"; text: "Close"; Layout.fillWidth: true; onClicked: licences.close() }
        }
    }
    Popup {
        id: sourcePopup
        anchors.centerIn: parent; width: Math.min(720, page.width - 40); height: Math.min(720, page.height - 40); modal: true; padding: 22
        background: Rectangle { color: Theme.surface; border.color: Theme.border; radius: Theme.radius }
        contentItem: ColumnLayout {
            spacing: 18
            Text { text: "Book exercise & published answer"; color: Theme.ink; font.pixelSize: 26; wrapMode: Text.WordWrap; Layout.fillWidth: true }
            ScrollView {
                id: sourceScroll; Layout.fillWidth: true; Layout.fillHeight: true; contentWidth: availableWidth; clip: true
                Text {
                    objectName: "quizSourceDetails"; width: sourceScroll.availableWidth; color: Theme.ink; font.pixelSize: 20; wrapMode: Text.WordWrap
                    text: { var r = page.game.reference; return (r.citation || "") + "\n\nOriginal exercise\n" + (r.originalExercise || "") + "\n\nPublished answer (excerpt)\n" + (r.publishedAnswer || "") + "\n\nAdaptation\n" + (r.changes || "") + "\n\n" + (r.author || "") + "\n" + (r.edition || "") + "\n" + (r.licenceUrl || "") + "\n\nExercise: " + (r.url || "") + "\n\nAnswer: " + (r.solutionUrl || "") }
                }
            }
            UiButton { objectName: "quizSourceClose"; text: "Close"; Layout.fillWidth: true; onClicked: sourcePopup.close() }
        }
    }
    onActiveChanged: if (!active) { confirm.close(); progress.close(); help.close(); licences.close(); sourcePopup.close() }
}
