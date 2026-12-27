import QtQuick
import QtQuick.Layouts

Item {
    id: table
    required property var client
    required property bool playing
    readonly property var game: client.state
    readonly property bool hearts: game.id==="hearts"
    readonly property bool crib: game.id==="cribbage"
    readonly property bool black: game.id==="blackjack"
    readonly property var training: game.training || ({})
    readonly property bool wide: width>height
    readonly property var seats: ["You","Iris","Theo","Rose"]
    readonly property int selecting: game.phase==="pass" ? 3 : game.phase==="discard" ? 2 : 0
    readonly property var points: game.points || [0,0,0,0]
    readonly property var legal: game.legal || []
    property var picked: []
    readonly property real cardWidth: black ? Math.min(175,(height-trainer.height)*.235,width/4) : Math.min(126,height*.22,width/(hearts?7.6:5.8))
    onGameChanged: picked=[]
    onPlayingChanged: if(!playing)coach.close()
    BlackjackCoach { id: coach; client: table.client; game: table.game }
    Connections {
        target: table.client
        function onCorrectionReady(row) {
            if (table.playing && table.black)coach.correct(row)
        }
    }
    function tap(c){
        if (!legal.includes(c))return
        if (!selecting){client.act([c]);return}
        if (picked.includes(c))picked=picked.filter(v=>v!==c)
        else if(picked.length<selecting)picked=picked.concat([c])
    }
    function status(){
        if(black)return game.finished ? game.message+"   ·   "+game.total+" vs "+game.houseTotal+"   ·   "+(points[0]>0?"+":"")+points[0]/2+(Math.abs(points[0])===2?" point":" points") : "Your total   "+game.total
        if(game.phase==="over")return (game.won?"You won!":"Game over")+"   ·   "+game.message
        if(game.phase==="round")return game.message
        if(selecting && selecting===picked.length)return hearts ? "Ready to pass" : "Ready to discard"
        if(selecting)return (hearts ? "Pass "+["left","right","across"][game.round%4] : (game.dealer ? "Rival’s crib" : "Your crib"))+"   ·   Choose "+(selecting-picked.length)+" more"
        if(hearts){
            if(game.phase==="collect")return seats[game.winner]+(game.winner?" takes":" take")+" the trick"
            if(game.turn)return seats[game.turn]+" to play"
            return legal.length===1 && legal[0]===1 ? "Lead the 2 of clubs" : (game.table||[]).length ? "Your turn   ·   Follow suit if you can" : "Your lead"
        }
        if(game.phase==="count")return game.message
        return (game.turn?"Rival to play":legal.length?"Your turn":"Say go")+"   ·   "+(game.message || "Play up to 31")
    }
    Timer {
        running: table.playing && !!table.game.autoTurn
        interval: table.game.phase==="collect"?1550:730
        repeat: true
        onTriggered: {
            if (table.playing && table.game.autoTurn) table.client.act([-1])
        }
    }
    component Caption: Text {
        color: "#fffcf2"; font.pixelSize: 20; font.weight: Font.Medium
        horizontalAlignment: Text.AlignHCenter
    }
    component Spread: Item {
        id: row
        required property var cards
        property real faceWidth: table.cardWidth
        readonly property bool splitHand: interactive && table.hearts && !table.wide && cards.length>7
        readonly property int rowLength: splitHand ? Math.ceil(cards.length/2) : cards.length
        property bool interactive: false
        property bool trick: false
        readonly property real step: Math.min(faceWidth*(trick ? 1.22 : 1.06),(width-faceWidth)/Math.max(1,rowLength-1))
        readonly property real firstX: (width-faceWidth-step*(rowLength-1))/2
        height: faceWidth*1.4*(splitHand?2:1)+(splitHand?32:0)
        Repeater {
            model: row.cards.length
            delegate: CardFace {
                id: piece
                required property int index
                width: row.faceWidth
                card: row.cards[index] ?? -1
                readonly property bool playable: row.interactive && table.legal.includes(card)
                readonly property bool lifted: row.interactive && table.picked.includes(card)
                objectName: row.interactive ? "handCard_"+index : "dealtCard_"+index
                selected: lifted
                Rectangle {
                    anchors.fill: parent; radius: width*.07; color: "#7612282a"
                    visible: row.interactive && !piece.playable && table.legal.length>0
                }
                readonly property bool second: row.splitHand && index>=row.rowLength
                x: row.firstX+(second ? index-row.rowLength+(row.cards.length%2)*.5 : index)*row.step
                y: (second ? height+32 : 0)+(lifted?-24:0)+(row.trick && table.crib && table.game.phase==="peg" && (table.game.owners || [])[index] ? -14:0)
                Behavior on y { NumberAnimation { duration: 125 } }
                Behavior on x { NumberAnimation { duration: 175; easing.type: Easing.OutCubic } }
                Component.onCompleted: arrive.start()
                NumberAnimation { id: arrive; target: piece; property: "scale"; from: .68; to: 1; duration: 190; easing.type: Easing.OutCubic }
                Caption {
                    visible: row.trick && table.hearts
                    anchors.horizontalCenter: parent.horizontalCenter; anchors.bottom: parent.top; anchors.bottomMargin: 6
                    text: table.seats[((table.game.leader || 0)+piece.index)%4]
                    color: table.game.winner===((table.game.leader+piece.index)%4) ? "#ffda8c" : "#e0ede7"
                }
                MouseArea {
                    anchors.fill: parent; enabled: row.interactive; preventStealing: true
                    Accessible.name: piece.label; Accessible.role: Accessible.Button
                    // Share empty space, never the face of a neighbouring card.
                    anchors.leftMargin: -Math.max(0,(row.step-piece.width)/2)
                    anchors.rightMargin: anchors.leftMargin
                    anchors.topMargin: row.splitHand ? -4 : -8
                    anchors.bottomMargin: anchors.topMargin
                    property int pressedCard
                    property point start
                    onPressed: mouse => {
                        pressedCard=piece.playable ? piece.card : -1
                        start=Qt.point(mouse.x,mouse.y)
                    }
                    onReleased: mouse => {
                        if(pressedCard===piece.card && (containsMouse || Math.hypot(mouse.x-start.x,mouse.y-start.y)<=18))
                            table.tap(pressedCard)
                    }
                }
            }
        }
    }
    RowLayout {
        id: heartScores; visible: table.hearts
        anchors { left: parent.left; right: parent.right; top: parent.top }
        height: 80; spacing: 10
        Repeater {
            model: table.hearts?4:0
            Rectangle {
                required property int index
                Layout.fillWidth: true; Layout.fillHeight: true; Layout.preferredWidth: 1
                color: "#38071920"; radius: 14
                border.width: 2; border.color: table.game.phase==="play" && table.game.turn===index?"#ffcf7c":"#40ffffff"
                Column {
                    anchors.centerIn: parent; spacing: 3
                    Caption { text: table.seats[parent.parent.index]+"   "+table.points[parent.parent.index]; anchors.horizontalCenter: parent.horizontalCenter; font.bold: true }
                    Caption { text: "This hand   "+(table.game.taken||[])[parent.parent.index]; font.pixelSize: 16; color: "#d4e8e4" }
                }
            }
        }
    }
    Item {
        id: pegBoard
        visible: table.crib
        anchors.top: parent.top; width: table.width; height: table.wide?112:202
        Rectangle {
            anchors.fill: parent; radius: 16; color: "#57092023"
            Repeater {
                model: 2
                Caption {
                    required property int index
                    objectName: "pegScore_"+index
                    color: index ? "#a5e3ff" : "#ffcf70"; font.bold: true
                    x: 14; y: parent.height*(index ? .75 : .25)-height/2
                    text: (index?"Rival   ":"You   ")+table.points[index]
                }
            }
            Canvas {
                id: holes; anchors.fill: parent; anchors.margins: 10
                property var scores: table.points
                property var previous: table.game.previous || [0,0]
                onScoresChanged: requestPaint()
                onPreviousChanged: requestPaint()
                onWidthChanged: requestPaint()
                onHeightChanged: requestPaint()
                onPaint: {
                    if(!table.crib)return
                    let c=getContext("2d");c.reset()
                    let cols=table.wide ? 60 : 30, steps=(width-150)/(cols+cols/5*.65+2)
                    let lines=120/cols, dy=height/(lines*2)
                    for(let p=0;p<2;p++){
                        let ink=p ? "#a5e3ff" : "#ffcf70"
                        for(let i=0;i<=121;i++){
                            let row=Math.min(lines-1,Math.max(0,Math.floor((i-1)/cols)))
                            let n=i-row*cols
                            let x=124+(n+Math.max(0,Math.floor((n-1)/5))*.65)*steps
                            let y=(p*lines+row+.5)*dy
                            let front=i===Math.min(121,holes.scores[p]),rear=i===holes.previous[p]
                            c.fillStyle=front?ink:rear?"#ffffff":"#53ffffff"
                            c.beginPath();c.arc(x,y,front?7:rear?5:3,0,Math.PI*2);c.fill()
                        }
                    }
                }
            }
        }
    }
    BlackjackTraining {
        id: trainer
        visible: table.black
        width: table.width
        stats: table.training
        wide: table.wide
        onRetry: coach.show("retry")
    }
    Caption {
        anchors.horizontalCenter: parent.horizontalCenter
        y: trainer.height+10
        visible: table.black; text: "Dealer   ·   "+table.game.houseTotal
    }
    Spread {
        id: dealerHand
        visible: table.black; cards: table.game.house || []; width: parent.width
        y: trainer.height+48
    }
    Caption {
        id: feedback
        objectName: "trainerFeedback"
        visible: table.black
        anchors { top: dealerHand.bottom; bottom: bar.top; left: parent.left; right: parent.right }
        verticalAlignment: Text.AlignVCenter
        font.pixelSize: table.wide ? 21 : 24
        font.bold: true
        wrapMode: Text.WordWrap
        readonly property bool missed: table.training.recent?.endsWith("0") ?? false
        color: table.training.assisted || table.training.grading || !table.game.moves || table.training.lastAssisted
               ? "#fff1c8" : missed ? "#ffcab8" : "#9fffe2"
        text: {
            if(!table.black)return ""
            if(table.training.grading)return "Checking your play…"
            if(table.training.assisted)return "Hint used   ·   This decision is unscored"
            if(!table.game.moves && table.game.finished)return "Instant blackjack   ·   No decision to score"
            if(table.game.moves && table.training.lastAssisted)return "Assisted play   ·   Accuracy unchanged"
            if(!table.game.moves || !table.training.recent)return "Choose the best play   ·   Hints are unscored"
            return missed ? "Missed play   ·   Tap Retry last miss to practise" : "Correct play   ·   "+table.training.streak+" in a row"
        }
    }
    Item {
        id: middle
        visible: !table.black
        anchors { top: table.crib?pegBoard.bottom:heartScores.bottom; bottom: bar.top; left: parent.left; right: parent.right }
        readonly property real cardSize: Math.min(!table.wide&&table.hearts ? 134 : table.cardWidth,(height-50)/1.4)
        Column {
            visible: table.crib; spacing: 5; x: 6; anchors.verticalCenter: parent.verticalCenter
            Caption { text: "Cut"; anchors.horizontalCenter: parent.horizontalCenter; font.pixelSize: 17 }
            CardFace { card: table.game.cut ?? -1; width: middle.cardSize*.84 }
        }
        Spread {
            id: trick
            cards: table.game.table || []; trick: true; faceWidth: middle.cardSize
            width: parent.width-(table.crib?middle.cardSize*2.4:0)
            anchors.centerIn: parent; anchors.verticalCenterOffset: table.hearts ? 10 : 2
        }
        Column {
            anchors.centerIn: parent; spacing: 12
            visible: !trick.cards.length
            Row {
                spacing: -middle.cardSize*.57; anchors.horizontalCenter: parent.horizontalCenter
                Repeater {
                    model: table.crib ? (table.game.opponent||0) : 3
                    CardFace { width: middle.cardSize*.8 }
                }
            }
            Caption {
                anchors.horizontalCenter: parent.horizontalCenter; font.pixelSize: 17
                text: table.crib ? "Rival’s hand" : (table.game.broken ? "Hearts broken" : "Hearts unbroken")
            }
        }
        Column {
            visible: table.crib && table.game.phase==="peg"
            anchors.right: parent.right; anchors.verticalCenter: parent.verticalCenter; width: middle.cardSize
            Caption { text: "Count"; anchors.horizontalCenter: parent.horizontalCenter; font.pixelSize: 17 }
            Caption { text: table.game.count || 0; anchors.horizontalCenter: parent.horizontalCenter; font.pixelSize: 34 }
        }
    }
    RowLayout {
        id: bar; height: 58
        anchors { left: parent.left; right: parent.right; bottom: hand.top; bottomMargin: table.selecting?38:18 }
        Caption { Layout.fillWidth: true; wrapMode: Text.Wrap; text: table.status(); font.pixelSize: 21 }
        UiButton {
            visible: !!table.selecting; enabled: table.picked.length===table.selecting
            text: table.hearts?"Pass cards":"To crib"; objectName: "cardsPass"
            primary: true; implicitHeight: 56; onClicked: table.client.act(table.picked)
        }
        UiButton {
            visible: table.game.phase==="peg" && !table.game.turn && !table.legal.length
            text: "Go"; primary: true; implicitHeight: 56; onClicked: table.client.act([-1])
        }
        UiButton {
            visible: table.game.phase==="count" || table.game.phase==="round"
            text: table.game.phase==="round"?"Next hand":table.game.turn===2?"Count crib":"Count hand"
            primary: true; implicitHeight: 56; onClicked: table.client.act([table.game.phase==="round"?-2:-1])
        }
        UiButton {
            objectName: "blackjackCoach"
            visible: table.black && (!table.game.finished || table.game.moves>0)
            text: table.game.finished ? "Review" : "Hint"
            implicitHeight: 56
            enabled: !table.training.grading
            onClicked: coach.show(table.game.finished ? "review" : "hint")
        }
        Repeater {
            model: table.black && !table.game.finished ? ["Stand","Hit","Double"] : []
            UiButton {
                required property int index; required property string modelData
                objectName: "blackjack_"+index; text: modelData; implicitHeight: 56
                enabled: !table.training.grading && (index!==2 || hand.cards.length===2); onClicked: table.client.act([index])
            }
        }
        UiButton {
            visible: table.game.finished; text: table.black?"Deal again":"New game"; implicitHeight: 56
            primary: true; onClicked: table.client.start(0,table.game.variant)
        }
    }
    Spread {
        id: hand; anchors.bottom: parent.bottom; anchors.bottomMargin: 4
        interactive: !table.black; cards: table.game.hand || []; width: parent.width
    }
}
