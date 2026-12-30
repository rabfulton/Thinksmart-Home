import QtQuick
import QtQuick.Layouts

Item {
    id: table
    required property var client
    required property bool playing
    readonly property var game: client.state
    readonly property bool hearts: game.id==="hearts"
    readonly property bool heartsResult: hearts && (game.phase === "round" || game.finished)
    readonly property int moon: heartsResult ? (game.taken || []).indexOf(26) : -1
    readonly property bool crib: game.id==="cribbage"
    readonly property bool cribTrainer: crib && client.preferences.cribTrainer === 1
    readonly property bool showingCount: cribTrainer && !!game.breakdown
    readonly property bool black: game.id==="blackjack"
    readonly property var training: game.training || ({})
    readonly property bool wide: width>height
    readonly property var seats: ["You","Iris","Theo","Rose"]
    readonly property int selecting: game.phase==="pass" ? 3 : game.phase==="discard" ? 2 : 0
    readonly property var points: game.points || [0,0,0,0]
    readonly property var legal: game.legal || []
    property var picked: []
    readonly property real cardWidth: Math.min(126,height*.22,width/(hearts?7.6:5.8))
    property var cribTip: null
    readonly property bool comparing: cribTrainer && game.phase === "discard" && !!cribTip?.choices
    onGameChanged: {
        picked = []
        cribTip = null
    }
    function label(card) {
        return ["A","2","3","4","5","6","7","8","9","10","J","Q","K"][card%13]
                + "♣♦♥♠"[Math.floor(card/13)]
    }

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
        if (cribTrainer && game.phase === "peg" && cribTip) {
            if (!cribTip.cards) return cribTip.reason
            return "Try "+label(cribTip.cards[0])+"   ·   Count "+game.count+" → "+cribTip.count+"    "
                    +cribTip.reason
        }
        if (showingCount) {
            if (game.finished) return game.won ? "You won!" : "Rival won"
            if (game.phase==="round") return "All three hands counted"
            return "One card can count more than once."
        }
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
                readonly property bool suggested: playable && !!table.cribTip?.cards?.includes(card)
                Rectangle {
                    visible: piece.suggested
                    anchors.fill: parent; anchors.margins: -2
                    radius: width * .08; color: "transparent"
                    border.width: 5; border.color: "#53ebed"
                }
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
                    font.pixelSize: 23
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
        height: 90; spacing: 10
        Repeater {
            model: table.hearts?4:0
            Rectangle {
                required property int index
                Layout.fillWidth: true; Layout.fillHeight: true; Layout.preferredWidth: 1
                color: "#38071920"; radius: 14
                border.width: 2
                border.color: table.moon===index || (table.game.phase==="play" && table.game.turn===index) ? "#ffcf7c" : "#40ffffff"
                Column {
                    anchors.centerIn: parent; spacing: 3
                    Caption {
                        anchors.horizontalCenter: parent.horizontalCenter
                        text: table.seats[parent.parent.index]+"   "+table.points[parent.parent.index]
                        font.bold: true; font.pixelSize: 25
                    }
                    Caption {
                        anchors.horizontalCenter: parent.horizontalCenter
                        text: table.moon >= 0 ? "Added   +"+(table.moon===parent.parent.index ? 0 : 26)
                                              : "This hand   "+(table.game.taken||[])[parent.parent.index]
                        font.pixelSize: 20; color: "#d4e8e4"
                    }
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
    Timer {
        id: nextHand
        property int seconds: 3
        interval: 1000
        repeat: true
        running: table.black && table.playing && table.visible && table.client.active
                 && table.game.finished && autoDeal.selected && !coach.visible && !table.client.problem
                 && !advice.pressed && !autoDeal.pressed && !dealAgain.pressed
        onRunningChanged: seconds = 3
        onTriggered: {
            if (seconds > 1) --seconds
            else deal()
        }
        function deal() {
            // A natural blackjack can finish the new hand immediately.
            seconds = 3
            table.client.start(0, table.game.variant)
        }
    }
    UiButton {
        id: advice
        objectName: "blackjackCoach"
        anchors { left: parent.left; top: trainer.bottom; topMargin: 12 }
        visible: table.black && (!table.game.finished || table.game.moves>0)
        text: table.game.finished ? "Review" : "Hint"
        width: autoDeal.width
        enabled: !table.training.grading
        onClicked: coach.show(table.game.finished ? "review" : "hint")
    }
    UiButton {
        id: autoDeal
        objectName: "blackjackAutoDeal"
        anchors { right: parent.right; top: advice.top }
        visible: table.black
        width: 168
        selected: table.client.preferences.blackjackAutoDeal === 1
        text: selected ? "Auto deal on" : "Auto deal off"
        onClicked: table.client.preference("blackjackAutoDeal", selected ? 0 : 1)
    }
    Caption {
        id: feedback
        objectName: "trainerFeedback"
        visible: table.black
        anchors {
            top: advice.top; bottom: advice.bottom
            left: advice.right; right: autoDeal.left; leftMargin: 10; rightMargin: 10
        }
        verticalAlignment: Text.AlignVCenter
        font.pixelSize: table.wide ? 24 : 21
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
            return missed ? "Missed play   ·   Tap Retry last miss" : "Correct play   ·   "+table.training.streak+" in a row"
        }
    }
    GridLayout {
        visible: table.black
        anchors { top: advice.bottom; bottom: actions.top; left: parent.left; right: parent.right }
        columns: table.wide ? 2 : 1
        columnSpacing: 24
        Repeater {
            model: table.black ? 2 : 0
            Item {
                required property int index
                Layout.fillWidth: true
                Layout.fillHeight: true
                Layout.preferredWidth: 1
                Layout.preferredHeight: 1
                Caption {
                    anchors { horizontalCenter: parent.horizontalCenter; bottom: cardsRow.top; bottomMargin: 12 }
                    font.pixelSize: 26
                    font.bold: true
                    text: parent.index ? "Your total   ·   "+table.game.total : "Dealer   ·   "+table.game.houseTotal
                }
                Spread {
                    id: cardsRow
                    width: parent.width
                    anchors { verticalCenter: parent.verticalCenter; verticalCenterOffset: 22 }
                    cards: (parent.index ? table.game.hand : table.game.house) || []
                    faceWidth: Math.max(0, Math.min(190, (parent.height-76)/1.4, width/3))
                }
            }
        }
    }
    RowLayout {
        id: actions
        visible: table.black
        anchors { left: parent.left; right: parent.right; bottom: parent.bottom }
        height: table.wide ? 100 : 116
        spacing: 16
        Repeater {
            model: table.black && !table.game.finished ? ["Stand", "Hit", "Double"] : []
            UiButton {
                required property int index
                required property string modelData
                objectName: "blackjack_"+index
                Layout.fillWidth: true
                Layout.fillHeight: true
                Layout.preferredWidth: 1
                text: modelData
                font.pixelSize: 30
                font.bold: true
                enabled: !table.training.grading && (index!==2 || table.game.hand.length===2)
                onClicked: table.client.act([index])
            }
        }
        Caption {
            visible: table.black && table.game.finished
            Layout.fillWidth: true
            wrapMode: Text.WordWrap
            font.pixelSize: 26
            font.bold: true
            text: table.game.message+"   ·   "+(table.points[0]>0 ? "+" : "")+table.points[0]/2
                  +(Math.abs(table.points[0])===2 ? " point" : " points")
        }
        UiButton {
            id: dealAgain
            objectName: "blackjackDeal"
            visible: table.black && table.game.finished
            Layout.preferredWidth: Math.max(300, actions.width/3)
            Layout.fillHeight: true
            primary: true
            text: nextHand.running ? "Deal again ("+nextHand.seconds+")" : "Deal again"
            font.pixelSize: 28
            font.bold: true
            onClicked: nextHand.deal()
        }
    }
    Loader {
        anchors { top: heartScores.bottom; bottom: parent.bottom; left: parent.left; right: parent.right }
        active: table.heartsResult
        sourceComponent: Component {
            HeartsResult {
                game: table.game
                shooter: table.moon < 0 ? "" : table.seats[table.moon]
                onContinueGame: {
                    if (table.game.finished) table.client.start(0, table.game.variant)
                    else table.client.act([-2])
                }
            }
        }
    }
    Loader {
        anchors { top: pegBoard.bottom; bottom: bar.top; left: parent.left; right: parent.right; topMargin: 14; bottomMargin: 14 }
        active: table.showingCount
        sourceComponent: Component { CribbageTrainer { game: table.game; wide: table.wide; label: table.label } }
    }
    Loader {
        anchors.fill: middle
        active: table.comparing
        sourceComponent: Component {
            CribbageDiscards {
                choices: table.cribTip?.choices || []
                hand: table.game.hand || []
                picked: table.picked
                rival: !!table.game.dealer
                label: table.label
                wide: table.wide
            }
        }
    }
    Item {
        id: middle
        visible: !table.black && !table.heartsResult && !table.showingCount && !table.comparing
        anchors { top: table.crib?pegBoard.bottom:heartScores.bottom; bottom: bar.top; left: parent.left; right: parent.right }
        readonly property real cardSize: Math.min(!table.wide&&table.hearts ? 134 : table.cardWidth,(height-50)/1.4)
        Column {
            visible: table.crib; spacing: 5; x: 6; anchors.verticalCenter: parent.verticalCenter
            Caption { text: "Starter"; anchors.horizontalCenter: parent.horizontalCenter; font.pixelSize: 17 }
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
                anchors.horizontalCenter: parent.horizontalCenter
                text: table.crib ? "Rival’s hand" : (table.game.broken ? "Hearts broken" : "Hearts unbroken")
                font.pixelSize: table.hearts ? 23 : 17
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
        id: bar; visible: !table.black && !table.heartsResult; height: table.hearts || table.showingCount ? 76 : 58
        anchors { left: parent.left; right: parent.right; bottom: table.showingCount ? parent.bottom : hand.top; bottomMargin: table.showingCount ? 0 : table.selecting?38:18 }
        UiButton {
            objectName: "cribHint"
            visible: table.cribTrainer && (table.selecting || (table.game.phase==="peg" && !table.game.turn))
            text: table.cribTip ? "Hide hint" : "Show hint"
            selected: !!table.cribTip
            implicitHeight: 56
            onClicked: table.cribTip = table.cribTip ? null : table.client.cribHint()
        }
        Caption {
            objectName: "cardStatus"
            Layout.fillWidth: true; wrapMode: Text.Wrap
            text: table.status(); font.pixelSize: table.hearts ? 28 : 21
            color: table.cribTip && !table.selecting ? "#97ffff" : "#fffcf2"
        }
        UiButton {
            visible: !!table.selecting; enabled: table.picked.length===table.selecting
            text: table.hearts?"Pass cards":"To crib"; objectName: "cardsPass"
            primary: true; implicitHeight: table.hearts ? 74 : 56; font.pixelSize: table.hearts ? 25 : 19
            onClicked: table.client.act(table.picked)
        }
        UiButton {
            visible: table.game.phase==="peg" && !table.game.turn && !table.legal.length
            text: "Go"; primary: true; implicitHeight: 56; onClicked: table.client.act([-1])
        }
        UiButton {
            objectName: "cardsCount"
            visible: table.game.phase==="count" || table.game.phase==="round"
            text: {
                if (table.game.phase==="round") return "Next hand"
                if (!table.cribTrainer) return table.game.turn===2 ? "Count crib" : "Count hand"
                const crib = table.game.turn===2
                const rival = crib ? table.game.dealer : table.game.turn
                return "Count "+(rival ? "rival’s " : "your ")+(crib ? "crib" : "hand")
            }
            primary: true; implicitHeight: table.showingCount ? 76 : 56
            font.pixelSize: table.cribTrainer ? 23 : 19
            onClicked: table.client.act([table.game.phase==="round"?-2:-1])
        }
        UiButton {
            visible: table.game.finished; text: "New game"; implicitHeight: 56
            primary: true; onClicked: table.client.start(0,table.game.variant)
        }
    }
    Spread {
        id: hand; anchors.bottom: parent.bottom; anchors.bottomMargin: 4
        interactive: true; cards: table.black ? [] : table.game.hand || []; width: parent.width
    }
}
