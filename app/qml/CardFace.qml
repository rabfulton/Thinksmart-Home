import QtQuick

Item {
    id: face
    property int card: -1
    property bool selected: false
    property int design: home.cards.preferences.back || 0
    readonly property string label: card < 0 ? "Face down" : ["Ace","2","3","4","5","6","7","8","9","10","Jack","Queen","King"][card%13]+" of "+["clubs","diamonds","hearts","spades"][Math.floor(card/13)]
    height: width * 1.4
    property bool wasHidden: false
    onCardChanged: {
        if (wasHidden && card >= 0 && visible) reveal.restart()
        wasHidden=card<0
    }
    Component.onCompleted: wasHidden=card<0
    NumberAnimation { id: reveal; target: flip; property: "xScale"; from: .08; to: 1; duration: 160; easing.type: Easing.OutCubic }
    Rectangle {
        x: 1; y: 3; width: parent.width; height: parent.height
        radius: width * .07; color: "#44071820"
    }
    Image {
        transform: Scale { id: flip; origin.x: face.width/2 }
        anchors.fill: parent
        source: "image://cards/" + face.card + "/" + (face.card < 0 ? face.design : (home.cards.preferences.four || 0))
        smooth: true
    }
    Rectangle {
        visible: face.selected
        anchors.fill: parent; anchors.margins: -2
        radius: width * .08; color: "#24ffcd61"; border.width: 4; border.color: "#ffcf61"
    }
}
