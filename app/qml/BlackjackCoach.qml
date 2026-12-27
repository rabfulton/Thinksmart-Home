import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Popup {
    id: coach
    objectName: "blackjackAdvice"
    required property var client
    required property var game
    parent: Overlay.overlay
    anchors.centerIn: parent
    modal: true
    focus: true
    width: Math.min(736,parent.width-32)
    padding: 22
    background: Rectangle {
        color: Theme.surface
        radius: Theme.radius
        border.color: Theme.border
    }

    property var row: null
    property int decision: 0
    readonly property bool ready: row !== null
    readonly property int actionCount: row?.scores.length ?? 0
    readonly property var actions: ["Stand", "Hit", "Double"]
    property string mode: "hint"
    readonly property bool review: mode !== "hint"
    readonly property bool multiple: mode === "review" && game.moves>1
    readonly property bool revealed: ready && (mode !== "retry" || row.choice >= 0)

    function show(kind) {
        mode = kind
        open()
    }
    function correct(result) {
        row = result
        show("correction")
    }

    function load(i) {
        row = null
        decision = i
        client.requestAdvice(i)
    }
    function points(value) {
        return (value>0 ? "+" : "")+(100*value).toFixed(1)
    }
    function explain() {
        if (!row)return "Comparing the available plays…"
        if (!revealed)return "Try the same decision again. The cards and your score stay unchanged."
        const best = row.best
        const value = row.scores[best]
        const choice = row.choice
        const risk = (100*row.bust).toFixed(1)+"%"
        let context
        if (row.bust===0 && row.total>11)
            context = "Your ace can count as 1, so one hit cannot bust this soft "+row.total+"."
        else if (row.total<=11)
            context = "One card cannot bust "+row.total+". Double limits you to that card at twice the stake."
        else if (row.total<17) {
            // Below 17 there are no pushes on Stand, so EV = 2 × P(dealer busts) − 1.
            const dealerBust = ((row.scores[0]+1)*50).toFixed(1)+"%"
            context = "Stand wins only if the dealer busts ("+dealerBust+"). Hit risks a bust ("+risk+")."
        } else
            context = "One more card has a "+risk+" chance of taking your "+row.total+" over 21."

        if (review && value-row.scores[choice]<=1e-9)
            return "You chose the best play. "+context
        const other = review ? choice : row.scores.reduce((runner, score, i) =>
            i!==best && score>row.scores[runner] ? i : runner, best===0 ? 1 : 0)
        const gain = 100*(value-row.scores[other])
        if (gain<=1e-7)return "Both choices have equal value. "+context
        const edge = gain<0.05 ? "under 0.1" : gain.toFixed(1)
        return context+" "+actions[best]+" beats "+actions[other]+" by "+edge+" points per 100 hands."
    }
    onAboutToShow: {
        if (mode === "retry")client.retryMistake()
        else if (mode !== "correction")load(review ? 0 : game.moves)
    }
    onClosed: row = null
    Connections {
        target: coach.client
        function onAdviceReady(result) { if(coach.visible)coach.row=result }
    }
    component LabelText: Text {
        Layout.fillWidth: true
        color: Theme.ink
        font.pixelSize: 20
        wrapMode: Text.WordWrap
        horizontalAlignment: Text.AlignHCenter
    }
    component Cards: Column {
        required property var faces
        required property string caption
        Layout.fillWidth: true
        Layout.preferredWidth: 1
        spacing: 8
        Text {
            anchors.horizontalCenter: parent.horizontalCenter
            text: parent.caption
            color: Theme.muted
            font.pixelSize: 19
        }
        Row {
            anchors.horizontalCenter: parent.horizontalCenter
            spacing: Math.min(8,(parent.width-84*examples.count)/Math.max(1,examples.count-1))
            Repeater {
                id: examples
                model: parent.parent.faces
                CardFace {
                    required property int modelData
                    width: 84
                    card: modelData
                }
            }
        }
    }
    contentItem: ColumnLayout {
        spacing: 14
        RowLayout {
            Layout.fillWidth: true
            Text {
                Layout.fillWidth: true
                text: coach.mode==="retry" ? "Retry last miss" : coach.mode==="correction" ? "Better play"
                      : coach.review ? "Hand review" : "Blackjack hint"
                font.pixelSize: 30
                font.bold: true
                color: Theme.ink
            }
            Text {
                text: coach.mode==="review" ? "Decision "+(coach.decision+1)+" of "+coach.game.moves
                      : coach.mode==="correction" ? (coach.game.training?.lastAssisted ? "Hint used" : "Streak reset")
                      : "Unscored practice"
                font.pixelSize: 19
                color: Theme.muted
            }
        }
        RowLayout {
            Layout.fillWidth: true
            Cards {
                Layout.preferredWidth: 2
                caption: "Your hand   ·   "+(coach.row?.total ?? "…")
                faces: coach.row?.hand || []
            }
            Cards {
                caption: "Dealer shows"
                faces: coach.ready ? [coach.row.up] : []
            }
        }
        LabelText {
            font.pixelSize: 25
            font.bold: true
            color: Theme.accent
            text: !coach.ready ? "Thinking…" : !coach.revealed ? "What would you play?"
                : "Best play   ·   "+coach.actions[coach.row.best]
                +(coach.review ? "      You chose   ·   "+coach.actions[coach.row.choice] : "")
        }
        LabelText {
            text: coach.revealed ? "Average net points per 100 hands from here" : "Choose a play to see the comparison"
            font.pixelSize: 18
            color: Theme.muted
        }
        RowLayout {
            Layout.fillWidth: true
            Layout.preferredHeight: 84
            spacing: 10
            Repeater {
                model: coach.actionCount
                UiButton {
                    required property int index
                    objectName: "retryChoice_"+index
                    visible: !coach.revealed
                    Layout.fillWidth: true
                    Layout.preferredWidth: 1
                    text: coach.actions[index]
                    onClicked: coach.row = Object.assign({},coach.row,{choice:index})
                }
            }
            Repeater {
                model: coach.revealed ? coach.actionCount : 0
                Rectangle {
                    required property int index
                    readonly property bool best: index===coach.row?.best
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    Layout.preferredWidth: 1
                    color: best ? Theme.tint : Theme.raised
                    radius: 12
                    border.color: best ? Theme.accent : Theme.border
                    Column {
                        anchors.centerIn: parent
                        spacing: 4
                        Text {
                            anchors.horizontalCenter: parent.horizontalCenter
                            text: coach.actions[index]
                            font.pixelSize: 18
                            color: Theme.ink
                        }
                        Text {
                            anchors.horizontalCenter: parent.horizontalCenter
                            text: coach.ready ? coach.points(coach.row.scores[index]) : ""
                            font.pixelSize: 24
                            font.bold: true
                            color: parent.parent.best ? Theme.accent : Theme.ink
                        }
                    }
                }
            }
        }
        LabelText {
            Layout.preferredHeight: 100
            verticalAlignment: Text.AlignVCenter
            text: coach.explain()
        }
        LabelText {
            text: "Only cards visible at this decision count. Higher is better, even when all choices lose points on average."
            color: Theme.muted
            font.pixelSize: 18
        }
        RowLayout {
            Layout.fillWidth: true
            spacing: 12
            UiButton {
                objectName: "coachPrev"
                visible: coach.multiple
                enabled: coach.ready && coach.decision>0
                text: "Previous"
                onClicked: coach.load(coach.decision-1)
            }
            UiButton {
                objectName: "coachNext"
                visible: coach.multiple
                enabled: coach.ready && coach.decision+1<coach.game.moves
                text: "Next"
                onClicked: coach.load(coach.decision+1)
            }
            Item { Layout.fillWidth: true }
            UiButton {
                objectName: "coachBack"
                primary: true
                text: "Back to game"
                onClicked: coach.close()
            }
        }
    }
}
