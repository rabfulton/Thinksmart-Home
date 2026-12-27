import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Popup {
    id: guide
    objectName: "cardsRules"
    required property string gameTitle
    required property var gameState
    required property color felt
    parent: Overlay.overlay
    width: parent.width
    height: parent.height
    modal: true
    focus: true
    closePolicy: Popup.CloseOnEscape
    padding: 22
    background: Rectangle { color: Theme.background }

    property int step: 0
    property int answer: -1
    property var lessons: []
    readonly property int stepCount: lessons.length
    readonly property var lesson: lessons[step] || null
    readonly property bool wide: width > height
    CardLessons { id: book }
    function showStep(i) {
        answer = -1
        step = i
    }
    onAboutToShow: {
        showStep(0)
        lessons = book.chapters(gameState.id, gameState.variant)
    }
    onClosed: lessons = []

    contentItem: Loader {
        active: !!guide.lesson
        sourceComponent: ColumnLayout {
            anchors.fill: parent
            spacing: 16
            RowLayout {
                Layout.fillWidth: true
                spacing: 16
                UiButton {
                    objectName: "guideResume"
                    text: "Back to game"
                    iconName: "back"
                    implicitHeight: 58
                    onClicked: guide.close()
                }
                Text {
                    Layout.fillWidth: true
                    text: guide.gameTitle
                    color: Theme.ink
                    font.pixelSize: 32
                    font.bold: true
                }
                Text {
                    text: "How to play   ·   "+(guide.step+1)+" / "+guide.stepCount
                    font.pixelSize: 21
                    color: Theme.muted
                }
            }
            RowLayout {
                Layout.fillWidth: true
                spacing: 8
                Repeater {
                    model: guide.lessons
                    UiButton {
                        required property int index
                        required property var modelData
                        objectName: "guideChapter_"+index
                        Layout.fillWidth: true
                        Layout.preferredWidth: 1
                        implicitHeight: 56
                        font.pixelSize: guide.wide ? 21 : 18
                        text: modelData.tab
                        primary: guide.step === index
                        onClicked: guide.showStep(index)
                    }
                }
            }
            GridLayout {
                Layout.fillWidth: true
                Layout.fillHeight: true
                columns: guide.wide ? 2 : 1
                columnSpacing: 24
                rowSpacing: 12
                Flickable {
                    id: body
                    objectName: "guideBody"
                    Layout.fillHeight: true
                    Layout.fillWidth: true
                    Layout.preferredWidth: 1
                    Layout.preferredHeight: 1
                    clip: true
                    contentWidth: width
                    contentHeight: copy.implicitHeight
                    boundsBehavior: Flickable.StopAtBounds
                    interactive: contentHeight > height
                    ScrollBar.vertical: ScrollBar { policy: body.interactive ? ScrollBar.AsNeeded : ScrollBar.AlwaysOff }
                    Connections {
                        target: guide
                        function onStepChanged() { body.cancelFlick(); body.contentY = 0 }
                    }
                    Column {
                        id: copy
                        width: parent.width-20
                        x: 10
                        spacing: 20
                        Text {
                            width: parent.width
                            text: guide.lesson?.title || ""
                            objectName: "guideHeading"
                            font.pixelSize: 33
                            font.bold: true
                            color: Theme.accent
                            wrapMode: Text.WordWrap
                        }
                        Repeater {
                            model: guide.lesson?.rules || []
                            Text {
                                required property string modelData
                                width: parent.width
                                text: modelData
                                color: Theme.ink
                                font.pixelSize: 22
                                lineHeight: 1.16
                                wrapMode: Text.WordWrap
                            }
                        }
                    }
                }
                Rectangle {
                    id: practice
                    objectName: "guidePractice"
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    Layout.preferredWidth: 1
                    Layout.preferredHeight: 1
                    radius: Theme.radius
                    gradient: Gradient {
                        GradientStop { position: 0; color: Qt.lighter(guide.felt,1.07) }
                        GradientStop { position: 1; color: Qt.darker(guide.felt,1.4) }
                    }
                    ColumnLayout {
                        anchors.fill: parent
                        anchors.margins: 22
                        spacing: 14
                        Text {
                            Layout.alignment: Qt.AlignHCenter
                            text: "TRY IT"
                            font.letterSpacing: 3
                            font.pixelSize: 17
                            font.bold: true
                            color: "#ffe4ae"
                        }
                        Item {
                            Layout.fillWidth: true
                            Layout.fillHeight: true
                            Row {
                                anchors.centerIn: parent
                                spacing: 10
                                readonly property real faceWidth: Math.min(132,parent.height/1.4,
                                    (parent.width-10*(examples.count-1))/Math.max(1,examples.count))
                                Repeater {
                                    id: examples
                                    model: guide.lesson?.cards || []
                                    CardFace {
                                        required property int modelData
                                        width: Math.max(1,parent.faceWidth)
                                        card: modelData
                                        Accessible.name: label
                                        Accessible.role: Accessible.Graphic
                                    }
                                }
                            }
                        }
                        Text {
                            Layout.fillWidth: true
                            text: guide.lesson?.question || ""
                            horizontalAlignment: Text.AlignHCenter
                            wrapMode: Text.WordWrap
                            font.pixelSize: 24
                            font.bold: true
                            color: "#fffcf2"
                        }
                        RowLayout {
                            Layout.fillWidth: true
                            spacing: 14
                            Repeater {
                                model: guide.lesson?.choices || []
                                UiButton {
                                    required property string modelData
                                    required property int index
                                    objectName: "guideAnswer_"+index
                                    Layout.fillWidth: true
                                    Layout.preferredWidth: 1
                                    text: modelData
                                    primary: guide.answer === index
                                    onClicked: guide.answer = index
                                }
                            }
                        }
                        Text {
                            id: feedback
                            objectName: "guideFeedback"
                            Layout.fillWidth: true
                            Layout.preferredHeight: 84
                            verticalAlignment: Text.AlignVCenter
                            horizontalAlignment: Text.AlignHCenter
                            wrapMode: Text.WordWrap
                            color: "#fffcf2"
                            font.pixelSize: 20
                            text: guide.answer<0 ? "Pick an answer to see why. Your game is paused."
                                : (guide.answer===guide.lesson?.correct ? "Correct! " : "Try again. ")+(guide.lesson?.why || "")
                        }
                    }
                }
            }
            RowLayout {
                Layout.fillWidth: true
                UiButton {
                    objectName: "guidePrev"
                    text: "Previous"
                    enabled: guide.step>0
                    onClicked: guide.showStep(guide.step-1)
                }
                Text {
                    Layout.fillWidth: true
                    text: guide.gameState.played+" completed   ·   "+guide.gameState.wins+" won   ·   "+guide.gameState.streak+" win streak"
                    color: Theme.muted
                    horizontalAlignment: Text.AlignHCenter
                    font.pixelSize: 18
                    wrapMode: Text.WordWrap
                }
                UiButton {
                    objectName: "guideNext"
                    text: guide.step+1===guide.stepCount ? "Done" : "Next"
                    implicitWidth: 144
                    primary: true
                    onClicked: if(guide.step+1===guide.stepCount)guide.close();else guide.showStep(guide.step+1)
                }
            }
        }
    }
}
