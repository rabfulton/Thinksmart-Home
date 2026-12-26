import QtQuick
import QtQuick.Layouts

Item {
    id: root
    required property var client
    signal newDeal()
    readonly property var dataSet: client.state
    readonly property var piles: dataSet.piles || []
    readonly property int columns: dataSet.columns || 8
    readonly property bool spider: columns === 10
    readonly property bool classic: columns === 7
    readonly property int cw: Math.floor(Math.min(board.width/columns-7,board.height/(spider ? 2.5 : 4.4),144))
    readonly property real ch: cw*1.4
    readonly property real pitch: Math.min(cw*1.25,board.width/columns)
    readonly property real startOffset: (board.width-pitch*columns)/2+(pitch-cw)/2
    readonly property real rowTop: spider ? 0 : ch+16
    property int sourcePile: -1
    property int sourceIndex: -1
    property var destinations: []
    property int suggestion: -1
    property string note: ""
    property real dx: 0
    property real dy: 0
    property bool dragging: false
    property int dropPile: -1
    readonly property real tolerance: Math.max(18,Math.min(24,cw*.21))
    readonly property var positions: {
        let slots=[], cards=[]
        if (!piles.length) return {slots:[],cards:[]}
        for(let p=0;p<16;p++){
            let stack=piles[p], bottom=p<columns
            if(!bottom && (spider || (classic && p<10)))continue
            let x=startOffset+pitch*(bottom?p:classic?(p<12?p-10:p-9):p-8)
            let y=bottom?rowTop:0
            let down=bottom?dataSet.covered[p]:0
            let room=board.height-y-ch-4
            let backGap=Math.min(cw*(board.height>board.width ? .36 : .15),room/Math.max(stack.length,1))
            let gap=Math.min(cw*(board.height>board.width ? .86 : .47),(room-down*backGap)/Math.max(1,stack.length-1-down))
            let waste=classic && p===11
            const faces=[]
            slots.push({faces:faces,p:p,x:x,y:y,h:bottom?board.height-y:ch,w:waste?cw+pitch*.85:cw})
            let first=bottom?0:Math.max(0,stack.length-(waste?dataSet.variant:1))
            for(let i=first;i<stack.length;i++){
                let face=i<down || (classic && p===10) ? -1 : stack[i]
                const exposed=bottom && i+1<stack.length ? gap : ch
                const pos={
                    p:p, i:i, c:face, exposed:exposed,
                    strip:face>=0 && exposed<cw*.236 ? exposed : 0,
                    x:x+(waste?(i-first)*cw*.41:0),
                    y:y+(bottom?Math.min(i,down)*backGap+Math.max(0,i-down)*gap:0)
                }
                faces.push(pos)
                // Keep a stable delegate per card in single-deck games. Spider has duplicate faces.
                cards[spider ? cards.length : stack[i]]=pos
            }
        }
        return {slots:slots,cards:cards}
    }
    function endDrag() {
        dragging=false; dx=0; dy=0; dropPile=-1
    }
    function clear() {
        endDrag()
        sourcePile=-1; sourceIndex=-1; destinations=[]; suggestion=-1; note=""
    }
    onDataSetChanged: clear()
    function select(p,i){
        const legal=client.targets(p,i)
        if(!legal.length){
            note=sourcePile>=0 ? "Tap a highlighted pile" : "No legal move for this card"
            return
        }
        clear()
        destinations=legal; sourcePile=p; sourceIndex=i
    }

    // Measure from the visible edges. Never break a near tie by pile order.
    function nearestSlot(x,y,legalOnly,radius){
        let best=Infinity, next=Infinity, pile=-1
        for(const s of positions.slots){
            if(legalOnly && !destinations.includes(s.p))continue
            const distance=Math.hypot(Math.max(s.x-x,0,x-s.x-s.w), Math.max(s.y-y,0,y-s.y-s.h))
            if(distance===0)return s.p
            if(distance<best){
                next=best; best=distance; pile=s.p
            } else next=Math.min(next,distance)
        }
        return best<=radius && next-best>5 ? pile : -1
    }
    function sourceAt(p,y){
        const slot=positions.slots.find(s=>s.p===p)
        if(!slot)return null
        // Prefer the exact strip. Only borrow a nearby edge if the touched card is blocked.
        let best=Infinity, next=Infinity, result=null
        for(let k=slot.faces.length-1;k>=0;--k){
            const a=slot.faces[k]
            const distance=Math.max(a.y-y,0,y-a.y-a.exposed)
            if(a.c<0 || distance>Math.min(14,cw*.15) || !client.targets(p,a.i).length)continue
            if(distance===0)return a
            if(distance<best){
                next=best; best=distance; result=a
            } else next=Math.min(next,distance)
        }
        return next-best>4 ? result : null
    }
    function moveTo(p){
        return destinations.includes(p) && client.act([sourcePile,sourceIndex,p])
    }
    function hint(){
        clear()
        let m=client.hint()
        if(m.length===3){select(m[0],m[1]);suggestion=m[2];note="Move to the gold outline"}
        else note=m.length ? "Tap the deck to deal" : "No suggestion · try Undo"
    }
    Item {
        id: board
        anchors { left: parent.left; right: parent.right; top: parent.top; bottom: controls.top; bottomMargin: 10 }
        Repeater {
            model: root.positions.slots
            delegate: Rectangle {
                required property var modelData
                readonly property int pile: modelData.p
                readonly property bool target: root.destinations.includes(pile)
                x: modelData.x; y: modelData.y; width: root.cw; height: root.ch
                color: target ? "#307cf8dc" : "#25041921"; radius: width*.08
                border.width: 2; border.color: target ? "#abffdf" : "#52d9f5e6"
                Text {
                    anchors.centerIn: parent; color: "#97ffffff"
                    font.pixelSize: parent.width*.4
                    text: parent.pile>=12 ? "♣♦♥♠"[parent.pile-12] : parent.pile<root.columns ? (root.classic?"K":"") : (root.classic ? (parent.pile===10?"↻":"") : "◇")
                }
            }
        }
        Repeater {
            // Covering a foundation card must not recreate the table and replay the deal.
            model: root.spider ? 104 : 52
            delegate: CardFace {
                id: playingCard
                required property int index
                readonly property var pos: root.positions.cards[index] || {p:-2,i:-2,c:-1,x:0,y:0}
                readonly property bool held: pos.p===root.sourcePile && pos.i>=root.sourceIndex
                visible: pos.p>=0
                card: pos.p<0 ? 0 : pos.c; width: root.cw
                x: pos.x+(held?root.dx:0); y: pos.y+(held?root.dy:0)
                z: held ? 150+pos.i : pos.i
                selected: held
                objectName: "playingCard_"+pos.p+"_"+pos.i
                // Keep both rank and suit visible even in a tall column.
                Rectangle {
                    visible: pos.strip>0; width: parent.width-2; x: 1; y: 1
                    height: Math.max(0,(pos.strip || 0)-1); radius: 5
                    color: parent.held ? "#ffe4a5" : "#fffdf5"
                    Text {
                        anchors.centerIn: parent
                        text: parent.visible ? ["A","2","3","4","5","6","7","8","9","10","J","Q","K"][pos.c%13]+" "+"♣♦♥♠"[Math.floor(pos.c/13)] : ""
                        font.pixelSize: Math.max(1,Math.floor(parent.height*.91)); font.bold: true
                        color: (root.client.preferences.four ? ["#107552","#1a62a4","#c13440","#142d46"] : ["#142d46","#c13440","#c13440","#142d46"])[Math.floor(pos.c/13)] || "#142d46"
                    }
                }
                property real dealProgress: 1
                opacity: dealProgress
                transform: Translate { y: -28*(1-dealProgress) }
                Component.onCompleted: intro.start()
                NumberAnimation { id: intro; target: playingCard; property: "dealProgress"; from: 0; to: 1; duration: 140+playingCard.index*4; easing.type: Easing.OutCubic }
            }
        }
        Repeater {
            model: root.positions.slots
            delegate: Rectangle {
                required property var modelData
                readonly property int pile: modelData.p
                visible: root.destinations.includes(pile)
                x: modelData.x-2; y: modelData.y-2; width: root.cw+4; height: modelData.h+4
                radius: 10; color: "transparent"
                objectName: "cardTarget_"+pile
                readonly property bool preview: root.dragging && root.dropPile===pile
                z: preview ? 280 : 140
                border.width: preview ? 6 : 4
                border.color: preview || (!root.dragging && root.suggestion===pile) ? "#ffcc55" : "#7affda"
            }
        }
        MouseArea {
            id: surface; objectName: "solitaireBoard"; anchors.fill: parent; z: 300; preventStealing: true
            enabled: !root.dataSet.finished
            property real startX
            property real startY
            property var origin
            property int tapPile
            property bool deck
            property bool moved
            onPressed: mouse => {
                startX=mouse.x; startY=mouse.y; moved=false
                const direct=root.nearestSlot(startX,startY,false,0)
                const pile=direct>=0 ? direct : root.nearestSlot(startX,startY,false,root.tolerance)
                deck=root.classic && pile===10
                origin=root.sourceAt(pile,startY)
                tapPile=root.destinations.includes(direct) ? direct : -1
                if(tapPile<0 && !deck && (direct<0 || !origin))
                    tapPile=root.nearestSlot(startX,startY,true,root.tolerance)
            }
            function track(x,y){
                const tx=x-startX, ty=y-startY
                if(!moved && Math.hypot(tx,ty)>root.tolerance){
                    moved=true
                    if(!origin || tapPile>=0 || deck)return
                    root.select(origin.p,origin.i)
                    root.dragging=root.sourcePile===origin.p && root.sourceIndex===origin.i
                }
                if(!root.dragging)return
                root.dx=tx; root.dy=ty
                // A corner grip can leave the finger well outside the card's intended pile.
                const direct=root.nearestSlot(x,y,true,0)
                const centre=root.nearestSlot(origin.x+tx+root.cw/2,origin.y+ty+root.ch/2,true,0)
                root.dropPile=direct>=0 ? direct : centre>=0 ? centre : root.nearestSlot(x,y,true,root.tolerance)
            }
            onPositionChanged: mouse => { if(pressed)track(mouse.x,mouse.y) }
            onCanceled: root.endDrag()
            onReleased: mouse => {
                track(mouse.x,mouse.y)
                if(moved){
                    // A second tap can drift within a large outlined column.
                    const samePile=tapPile>=0 && root.nearestSlot(mouse.x,mouse.y,true,0)===tapPile
                    const target=samePile ? tapPile : root.dropPile
                    root.endDrag()
                    if(!root.moveTo(target) && root.sourcePile>=0)root.note="Tap a highlighted pile"
                    return
                }
                if(deck){root.clear();root.client.act([-1]);return}
                if(root.moveTo(tapPile))return
                if(!origin){
                    root.note=root.sourcePile>=0 ? "Tap a highlighted pile" : "Choose a movable card"
                    return
                }
                if(origin.p===root.sourcePile && origin.i===root.sourceIndex){
                    const foundation=root.destinations.find(v=>v>=12)
                    if(foundation!==undefined)root.moveTo(foundation)
                    root.clear();return
                }
                root.select(origin.p,origin.i)
            }
        }
    }
    RowLayout {
        id: controls; height: 56; spacing: 8
        anchors { bottom: parent.bottom; left: parent.left; right: parent.right }
        Text {
            Layout.fillWidth: true; color: "#fff6dc"; font.pixelSize: 18; wrapMode: Text.WordWrap
            text: root.dataSet.finished ? "You won in "+root.dataSet.moves+" moves!" :
                root.note || (root.dataSet.moves+" moves   ·   "+root.dataSet.progress+(root.spider?" / 8 runs":" / 52 home"))
        }
        UiButton { visible: !root.dataSet.finished; objectName: "cardsUndo"; text: "Undo"; implicitHeight: 56; enabled: root.dataSet.moves>0; onClicked: root.client.undo() }
        UiButton { visible: !root.dataSet.finished; text: "Redo"; implicitHeight: 56; enabled: root.dataSet.redo; onClicked: root.client.redo() }
        UiButton { visible: !root.dataSet.finished; objectName: "cardsHint"; text: "Hint"; implicitHeight: 56; onClicked: root.hint() }
        UiButton {
            visible: !root.dataSet.finished && root.spider; implicitHeight: 56; primary: true
            text: "Deal row · "+(root.piles[10] || []).length/10; enabled: !!(root.piles[10] || []).length
            onClicked: if (!root.client.act([-1])) root.note="Fill all columns to deal"
        }
        UiButton {
            visible: !root.dataSet.finished && !root.spider; implicitHeight: 56; text: "Auto"
            onClicked: { let previous=root.dataSet.moves; root.client.finish();if(previous===root.dataSet.moves)root.note="No safe moves home" }
        }
        UiButton { visible: root.dataSet.finished; primary: true; text: "New deal"; onClicked: root.newDeal() }
    }
}
