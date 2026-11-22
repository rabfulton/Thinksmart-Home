import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import ThinkSmart 1.0

Item {
    id: page
    property bool active: false
    property bool controlsVisible: false
    readonly property var cast: home.cast
    signal back()
    Component.onCompleted: cast.refresh()
    onActiveChanged: if(active)cast.refresh();else cast.stop()
    Component.onDestruction: cast.stop()
    Timer { id: hideControls; interval: 4000; onTriggered: page.controlsVisible=false }
    Connections {
        target: cast
        function onChanged() { if(!cast.streaming) { page.controlsVisible=false;hideControls.stop() } }
    }
    Rectangle {
        anchors.fill: parent; color: cast.busy ? "black" : Theme.surface; radius: cast.busy ? 0 : Theme.radius
        VideoSurface { anchors.fill: parent; player: cast.player; visible: cast.busy && cast.player.visible }
        MouseArea {
            objectName: "castShowControls"; anchors.fill: parent; enabled: cast.streaming
            onClicked: { page.controlsVisible=true;hideControls.restart() }
        }
        Column {
            anchors.centerIn: parent; width: Math.min(660,parent.width-64); spacing: 22; visible: !cast.streaming
            UiIcon { anchors.horizontalCenter: parent.horizontalCenter; name: "cast"; width: 90; height: 90; tint: Theme.accent }
            Text { width: parent.width; text: cast.busy ? cast.name : "Screen Cast"; color: Theme.ink; font.pixelSize: 32; horizontalAlignment: Text.AlignHCenter; wrapMode: Text.WordWrap }
            Text { width: parent.width; text: cast.status; color: cast.state === "error" ? Theme.danger : Theme.muted; font.pixelSize: 23; horizontalAlignment: Text.AlignHCenter; wrapMode: Text.WordWrap }
            Text { width: parent.width; visible: !cast.busy; text: "Mirror your phone using Miracast. Normal Wi-Fi pauses while casting and reconnects afterwards."; color: Theme.muted; font.pixelSize: 21; horizontalAlignment: Text.AlignHCenter; wrapMode: Text.WordWrap }
            Text { width: parent.width; visible: cast.busy && cast.state !== "restoring"; text: "On Motorola: Smart Connect → Display\nOn Samsung: Smart View"; color: Theme.muted; font.pixelSize: 21; horizontalAlignment: Text.AlignHCenter; wrapMode: Text.WordWrap }
            UiButton { objectName: "castStartButton"; anchors.horizontalCenter: parent.horizontalCenter; visible: !cast.busy; enabled: cast.available && !home.calls.busy; text: "Start receiving"; iconName: "cast"; onClicked: cast.start() }
        }
        UiButton { objectName: "castBackButton"; anchors.left: parent.left; anchors.top: parent.top; anchors.margins: 12; visible: !cast.streaming; iconName: "back"; onClicked: { cast.stop();page.back() } }
        Rectangle {
            anchors.right: parent.right; anchors.bottom: parent.bottom; anchors.margins: 18; visible: cast.busy && (!cast.streaming || page.controlsVisible)
            width: controls.implicitWidth+20; height: controls.implicitHeight+16; radius: height/2; color: Theme.surface; opacity: .94
            RowLayout {
                id: controls; anchors.centerIn: parent; spacing: 8
                UiButton { objectName: "castStopButton"; text: cast.state === "restoring" ? "Restoring Wi-Fi…" : "Stop"; iconName: "close"; enabled: cast.state !== "restoring"; onClicked: cast.stop() }
            }
        }
    }
}
