import QtQuick

Item {
    id: result
    required property var game
    required property string shooter
    signal continueGame()
    readonly property bool moon: shooter.length > 0
    readonly property string title: game.finished ? (game.won ? "You won!" : "Game over")
                                                 : moon ? shooter+" shot the moon!" : "Hand complete"
    readonly property string detail: {
        if (moon) return (game.finished ? shooter+" shot the moon!  " : "")+"Everyone else gets 26 points."
        if (game.finished) return "Your score   ·   "+game.points[0]
        const score = game.taken?.[0] ?? 0
        return score === 0 ? "No points this hand!" : "You took "+score+(score === 1 ? " point" : " points")
    }

    Column {
        anchors.centerIn: parent
        spacing: Math.min(32, result.height * .035)
        width: parent.width
        Item {
            anchors.horizontalCenter: parent.horizontalCenter
            height: Math.min(result.height * .43, 340)
            width: height
            visible: result.moon
            Rectangle {
                anchors.centerIn: parent
                width: parent.width * .62
                height: width; radius: width/2
                gradient: Gradient {
                    GradientStop { position: 0; color: "#fff9d8" }
                    GradientStop { position: 1; color: "#ffc761" }
                }
                border.color: "#fff1b5"; border.width: 3
                Repeater {
                    model: [[.21,.26,.14],[.36,.19,.07],[.7,.49,.16],[.53,.68,.09],[.24,.65,.18]]
                    Rectangle {
                        required property var modelData
                        x: parent.width * modelData[0]
                        y: parent.height * modelData[1]
                        width: parent.width * modelData[2]
                        height: width; radius: width/2
                        color: "#29ad6024"
                    }
                }
                NumberAnimation on scale {
                    from: .3; to: 1; duration: 640; easing.type: Easing.OutBack
                }
            }
            Repeater {
                model: result.moon ? 13 : 0
                Text {
                    required property int index
                    readonly property real angle: index * 2 * Math.PI / 13
                    anchors.centerIn: parent
                    anchors.horizontalCenterOffset: Math.sin(angle) * parent.width * .43
                    anchors.verticalCenterOffset: -Math.cos(angle) * parent.width * .43
                    text: "♥"; color: "#ff9f95"
                    font.pixelSize: parent.height * .13
                    scale: 0
                    SequentialAnimation on scale {
                        PauseAnimation { duration: 240 + index * 65 }
                        NumberAnimation { to: 1; duration: 340; easing.type: Easing.OutBack }
                    }
                }
            }
        }
        Item {
            anchors.horizontalCenter: parent.horizontalCenter
            visible: !result.moon
            height: Math.min(result.height * .38, 290)
            width: height * 1.7
            Repeater {
                model: result.moon ? [] : [37, 26, 38]
                CardFace {
                    required property int index
                    required property int modelData
                    card: modelData
                    width: parent.height * .58
                    anchors.centerIn: parent
                    anchors.horizontalCenterOffset: (index-1)*width*.72
                    anchors.verticalCenterOffset: index===1 ? -width*.13 : width*.08
                    rotation: (index-1)*14
                    z: index===1 ? 1 : 0
                }
            }
        }
        Column {
            width: parent.width; spacing: 8
            Text {
                objectName: "heartsResultTitle"
                width: parent.width
                text: result.title
                color: "#ffdf94"; font.bold: true
                font.pixelSize: result.moon && !result.game.finished ? 54 : 64
                horizontalAlignment: Text.AlignHCenter
                fontSizeMode: Text.HorizontalFit; minimumPixelSize: 36
            }
            Text {
                width: parent.width
                text: result.detail
                color: "#fffcf2"; font.pixelSize: 27
                horizontalAlignment: Text.AlignHCenter
                wrapMode: Text.WordWrap
            }
        }
        UiButton {
            anchors.horizontalCenter: parent.horizontalCenter
            objectName: "heartsContinue"
            text: result.game.finished ? "New game" : "Next hand"
            width: 340; height: 92
            font.pixelSize: 30; font.bold: true
            primary: true
            onClicked: result.continueGame()
        }
    }
}
