import QtQuick
import QtQuick.Layouts
import QtQuick.Controls

Rectangle {
    id: page
    property bool active: false
    property bool showBack: false
    signal back()
    readonly property var client: home.cards
    readonly property var stateData: client.state
    readonly property var prefs: client.preferences
    readonly property string game: stateData.id
    readonly property bool wide: width > height
    readonly property var choices: [
        ["freecell","FreeCell","Four free cells", [25, 11, 39], "Build each suit from ace to king in the four foundations. Stack alternating colours in descending order. Any card can fill a gap. Each free cell holds one card. A stack can move only if the spare cells and columns would let you move its cards one by one."],
        ["hearts","Hearts","Three local rivals", [50, 37, 26], "Pass three cards left, right, then across. Keep the fourth hand. The two of clubs leads. Follow suit if possible. Avoid points on the first trick and lead hearts only after one has been played, unless forced. Each heart costs 1 and the queen of spades costs 13. Take all 26 to give them to everyone else. Lowest score wins when anyone reaches 100."],
        ["klondike","Klondike","Draw one or three", [12, 24, 10], "Build up from aces by suit. Stack alternating colours down the columns, moving kings into gaps. Tap the deck to draw, or tap the empty deck to turn the waste over. Only the top waste card can move."],
        ["spider","Spider","One, two or four suits", [49, 50, 51], "Stack down in rank regardless of suit. Move a run together only when it is all one suit. A complete king-to-ace suit clears automatically. Fill every column before dealing another row. Clear eight runs to win."],
        ["blackjack","Blackjack","Play the dealer", [23, -1, 39], "Get closer to 21 than the dealer without going over. Aces count as 1 or 11, pictures as 10. Hit draws a card. Stand finishes your turn. Double takes one card for twice the stake. The dealer stands on all 17s. A natural pays 3 to 2. Ties push. Scores use practice points."],
        ["cribbage","Cribbage","Race to 121", [4, 43, 36], "Give two cards to the dealer’s crib. A jack cut gives the dealer 2. Take turns playing up to 31, saying Go when stuck. Score 2 for 15 or 31, 2, 6 or 12 for matching ranks, the length of a run, and 1 for last card below 31. Then count non-dealer, dealer and crib with the starter. Fifteens and pairs score 2, runs score their length, flushes score 4 or 5 (crib needs 5), and a jack matching the cut suit scores 1. First to 121 wins."]
    ]
    readonly property var info: choices.find(v => v[0] === game) || []
    readonly property var greens: ["#125c49","#224e70","#763448"]
    readonly property color felt: greens[prefs.felt || 0]
    color: Theme.surface; radius: Theme.radius
    onActiveChanged: if (!active) { settings.close(); help.close(); deal.close() }
    function newDeal() {
        deal.variant = stateData.variant
        deal.number = ""
        deal.open()
    }
    ColumnLayout {
        anchors.fill: parent; anchors.margins: 12; spacing: 10
        RowLayout {
            Layout.fillWidth: true; Layout.preferredHeight: 56; spacing: 10
            UiButton {
                objectName: "cardsBack"; visible: page.showBack || page.game !== ""
                iconName: "back"; description: page.game ? "Choose a game" : "Back"
                implicitHeight: 56
                onClicked: if (page.game) page.client.menu(); else page.back()
            }
            Text {
                text: page.info[1] || "Cards"; font.pixelSize: 29; font.bold: true; color: Theme.ink
            }
            Text {
                Layout.fillWidth: true; elide: Text.ElideRight; color: Theme.muted; font.pixelSize: 18
                text: !page.game ? "Choose a game" : page.stateData.solo ? "Deal "+page.stateData.seed : page.game === "blackjack" ? "" : "Hand "+(page.stateData.round+1)
            }
            UiButton {
                visible: !!page.game; objectName: "cardsNew"; implicitHeight: 56
                text: "New…"; onClicked: page.newDeal()
            }
            UiButton {
                visible: !!page.game; objectName: "cardsAwake"; iconName: "lock"; implicitHeight: 56
                description: "Keep the screen awake"; selected: page.prefs.awake === 1
                onClicked: page.client.preference("awake",selected ? 0 : 1)
            }
            UiButton {
                visible: !!page.game; objectName: "cardsHelp"; text: "?"; description: "Rules"; implicitHeight: 56
                onClicked: help.open()
            }
            UiButton {
                objectName: "cardsSettings"; iconName: "settings"; description: "Table style"; implicitHeight: 56
                onClicked: settings.open()
            }
        }
        Text { visible: text.length > 0; text: page.client.problem; color: Theme.danger; font.pixelSize: 18; Layout.fillWidth: true; wrapMode: Text.Wrap }
        GridLayout {
            id: picker; visible: !page.game; columns: page.wide ? 3 : 2
            Layout.fillWidth: true; Layout.fillHeight: true; columnSpacing: 14; rowSpacing: 14
            Repeater {
                model: picker.visible ? page.choices : []
                delegate: Rectangle {
                    id: tile
                    required property var modelData
                    required property int index
                    Layout.fillWidth: true; Layout.fillHeight: true; Layout.preferredWidth: 1; Layout.preferredHeight: 1
                    radius: 18; clip: true; color: Theme.raised; border.color: Theme.border
                    Rectangle {
                        anchors.fill: parent; anchors.bottomMargin: 80; radius: 18
                        gradient: Gradient {
                            GradientStop { position: 0; color: Qt.lighter(page.felt,1.14) }
                            GradientStop { position: 1; color: Qt.darker(page.felt,1.35) }
                        }
                        Repeater {
                            model: 3
                            CardFace {
                                required property int index
                                width: Math.min(parent.height*.51,parent.width*.29)
                                card: tile.modelData[3][index]
                                x: (parent.width-width)/2+(index-1)*width*.66
                                y: (parent.height-height)/2+(index===1 ? -6 : 6)
                                rotation: (index-1)*14
                            }
                        }
                    }
                    Rectangle {
                        color: Theme.raised; anchors.left: parent.left; anchors.right: parent.right; anchors.bottom: parent.bottom
                        anchors.margins: 2; height: 92; radius: 16
                        Column {
                            x: 20; anchors.verticalCenter: parent.verticalCenter; spacing: 4
                            Text { text: tile.modelData[1]; color: Theme.ink; font.pixelSize: 25; font.bold: true }
                            Text { text: tile.modelData[2]; color: Theme.muted; font.pixelSize: 17 }
                        }
                        UiIcon { anchors.verticalCenter: parent.verticalCenter; anchors.right: parent.right; anchors.rightMargin: 24; name: "arrow"; tint: Theme.accent }
                    }
                    MouseArea {
                        id: tap; objectName: "cardsChoice_"+tile.modelData[0]; anchors.fill: parent
                        Accessible.role: Accessible.Button; Accessible.name: tile.modelData[1]
                        onClicked: page.client.open(tile.modelData[0])
                    }
                    border.width: tap.pressed ? 3 : 1
                }
            }
        }
        Rectangle {
            id: cloth; visible: !!page.game; Layout.fillWidth: true; Layout.fillHeight: true; radius: 18
            gradient: Gradient {
                GradientStop { position: 0; color: Qt.lighter(page.felt,1.08) }
                GradientStop { position: 1; color: Qt.darker(page.felt,1.35) }
            }
            Loader {
                anchors.fill: parent; anchors.margins: 12; active: !!page.game
                sourceComponent: page.stateData.solo ? solo : versus
            }
            Component { id: solo; SolitaireTable { client: page.client; onNewDeal: page.newDeal() } }
            Component { id: versus; MatchTable {
                client: page.client
                playing: page.active && !settings.visible && !help.visible && !deal.visible
            } }
        }
    }
    component Sheet: Popup {
        anchors.centerIn: Overlay.overlay; modal: true; width: Math.min(650,page.width-24); padding: 24
        background: Rectangle { color: Theme.surface; border.color: Theme.border; radius: 22 }
    }
    component LabelText: Text { font.pixelSize: 20; color: Theme.ink; wrapMode: Text.WordWrap; Layout.fillWidth: true }
    Sheet {
        id: help; objectName: "cardsRules"
        contentItem: ColumnLayout {
            spacing: 18
            LabelText { text: page.info[1] || ""; font.pixelSize: 28; font.bold: true }
            LabelText { text: page.info[4] || ""; lineHeight: 1.18 }
            LabelText { visible: page.stateData.solo; text: "Tap a card and a highlighted pile, or drag until the pile turns gold. Tap a selected card again to send it home if possible. Hint shows a legal move." }
            LabelText { color: Theme.accent; text: page.stateData.played+" completed    ·    "+page.stateData.wins+" won    ·    "+page.stateData.streak+" win streak" }
            UiButton { text: "Close"; onClicked: help.close(); Layout.alignment: Qt.AlignRight }
        }
    }
    Sheet {
        id: settings
        contentItem: ColumnLayout {
            spacing: 16
            LabelText { text: "Table style"; font.bold: true; font.pixelSize: 27 }
            RowLayout {
                Repeater {
                    model: ["Baize","Midnight","Burgundy"]
                    UiButton { required property int index; required property string modelData
                        Layout.fillWidth: true; text: modelData; selected: page.prefs.felt === index
                        onClicked: page.client.preference("felt",index)
                    }
                }
            }
            LabelText { text: "Card backs" }
            RowLayout {
                spacing: 36; Layout.alignment: Qt.AlignHCenter
                Repeater {
                    model: 3
                    CardFace {
                        required property int index
                        width: 86; design: index; selected: page.prefs.back === index
                        MouseArea { anchors.fill: parent; onClicked: page.client.preference("back",index) }
                    }
                }
            }
            RowLayout {
                LabelText { text: "Four-colour suits" }
                UiButton { text: page.prefs.four ? "On" : "Off"; selected: !!page.prefs.four; onClicked: page.client.preference("four",selected ? 0 : 1) }
            }
            UiButton { text: "Done"; primary: true; Layout.alignment: Qt.AlignRight; onClicked: settings.close() }
        }
    }
    Sheet {
        id: deal
        property int variant: 1
        property string number: ""
        readonly property var modes: page.game === "spider" ? [[1,"One suit"],[2,"Two suits"],[4,"Four suits"]] : page.game === "klondike" ? [[1,"Draw one"],[3,"Draw three"]] : ["cribbage","hearts"].includes(page.game) ? [[2,"Easy"],[1,"Standard"]] : []
        contentItem: ColumnLayout {
            spacing: 14
            LabelText { text: "New "+(page.info[1] || "")+" game"; font.pixelSize: 27; font.bold: true }
            LabelText { text: "This will replace the current game." }
            RowLayout {
                visible: deal.modes.length > 0
                Repeater {
                    model: deal.modes
                    UiButton { required property var modelData
                        Layout.fillWidth: true; text: modelData[1]; selected: modelData[0] === deal.variant
                        onClicked: deal.variant=modelData[0]
                    }
                }
            }
            LabelText { visible: page.stateData.solo; text: "Deal   "+(deal.number || "Random"); color: Theme.accent }
            GridLayout {
                visible: page.stateData.solo; columns: 6
                Repeater {
                    model: ["1","2","3","4","5","6","7","8","9","0","⌫","↻"]
                    UiButton {
                        required property string modelData; required property int index
                        Layout.fillWidth: true; implicitHeight: 56; text: modelData
                        description: index===11 ? "Replay this deal" : modelData
                        onClicked: {
                            if (index===11) deal.number=String(page.stateData.seed)
                            else if (index===10) deal.number=deal.number.slice(0,-1)
                            else if (deal.number.length<6 && (index!==9 || deal.number)) deal.number+=modelData
                        }
                    }
                }
            }
            RowLayout {
                Layout.alignment: Qt.AlignRight
                UiButton { text: "Cancel"; onClicked: deal.close() }
                UiButton { objectName: "cardsDeal"; text: "Deal"; primary: true; onClicked: { page.client.start(Number(deal.number),deal.variant);deal.close() } }
            }
        }
    }
}
