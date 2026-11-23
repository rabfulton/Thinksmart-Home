import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Item {
    id: page
    signal back()
    property bool active: false
    readonly property var games: home.games
    readonly property var bluetooth: phoneAudio
    property string selectedGameId: ""
    function selectGame(index) {
        if(!games.games.length)return
        index=Math.max(0,Math.min(games.games.length-1,index))
        selectedGameId=games.games[index].id
        gameList.currentIndex=index
        gameList.positionViewAtIndex(index,ListView.Contain)
    }
    function restoreSelection() {
        let index=games.games.findIndex(game => game.id===selectedGameId)
        selectGame(index<0 ? 0 : index)
    }
    function playSelected() {
        const game=games.games[gameList.currentIndex]
        if(game && game.installed && games.controllerConnected && !games.busy && !home.calls.busy && !home.cast.busy)games.play(game.id)
    }
    function overlayBlocksNavigation() {
        const overlay=page.Overlay.overlay
        if(!overlay)return false
        // The persistent, hidden virtual keyboard keeps Overlay.visible true.
        // Only an actually visible panel should block the game list.
        for(let i=0;i<overlay.children.length;i++)if(overlay.children[i].visible)return true
        return false
    }
    Component.onCompleted: { games.refresh();games.setActive(page.active) }
    onActiveChanged: { games.setActive(page.active);if(!page.active)controllers.close() }
    Component.onDestruction: { games.setTesting(false);games.setActive(false);bluetooth.setControllerSetup(false) }

    ColumnLayout {
        anchors.fill: parent; anchors.margins: 12; spacing: 12
        RowLayout {
            Layout.fillWidth: true; Layout.minimumHeight: 64
            UiButton { objectName: "gamesBackButton"; iconName: "back"; onClicked: page.back() }
            Text { text: "Games"; color: Theme.ink; font.pixelSize: 26; Layout.leftMargin: 8 }
            Text { objectName: "gamesExitHint"; text: games.controllerConnected ? "↑/↓ select · A play · B back\nHold Back + Start (1s) to exit games" : "Hold Back + Start or both volume buttons for 1s to exit"; color: Theme.muted; font.pixelSize: 17; horizontalAlignment: Text.AlignHCenter; Layout.fillWidth: true; Layout.minimumWidth: 0; wrapMode: Text.WordWrap }
            UiButton { visible: games.busy; iconName: "close"; onClicked: games.stop() }
            UiButton { objectName: "gamesControllersButton"; iconName: "gamepad"; text: games.controllerConnected ? "Controllers" : "Connect controller"; onClicked: controllers.open() }
        }
        Text { objectName: "gamesProblemLabel"; visible: text.length>0; text: games.problem; color: Theme.danger; font.pixelSize: 20; Layout.fillWidth: true; wrapMode: Text.WordWrap }
        ListView {
            id: gameList; objectName: "gamesLibraryList"
            Layout.fillWidth: true; Layout.fillHeight: true; clip: true; spacing: 10
            model: games.games
            onModelChanged: Qt.callLater(page.restoreSelection)
            boundsBehavior: Flickable.StopAtBounds
            ScrollBar.vertical: ScrollBar {}
            delegate: Rectangle {
                required property var modelData
                required property int index
                objectName: "gamesGameRow_"+modelData.id
                width: gameList.width; height: Math.max(96,gameContent.implicitHeight+24)
                radius: Theme.radius; color: Theme.surface
                border.width: games.controllerConnected && gameList.currentIndex===index ? 1.5 : 0
                border.color: Theme.accent
                TapHandler { onTapped: page.selectGame(index) }
                RowLayout {
                    id: gameContent
                    anchors.left: parent.left; anchors.right: parent.right; anchors.verticalCenter: parent.verticalCenter; anchors.margins: 18; spacing: 20
                    ColumnLayout {
                        Layout.fillWidth: true; Layout.minimumWidth: 0; spacing: 8
                        Text { objectName: "gamesGameTitle_"+modelData.id; text: modelData.title; color: Theme.ink; font.pixelSize: 27; Layout.fillWidth: true; Layout.preferredWidth: 0; Layout.minimumWidth: 0; wrapMode: Text.WordWrap }
                        Text { objectName: "gamesGameControls_"+modelData.id; text: modelData.controls; color: Theme.muted; font.pixelSize: 20; Layout.fillWidth: true; Layout.preferredWidth: 0; Layout.minimumWidth: 0; wrapMode: Text.WordWrap }
                        Text { visible: !modelData.installed; text: "Original game data required"; color: Theme.muted; font.pixelSize: 19; Layout.fillWidth: true; wrapMode: Text.WordWrap }
                    }
                    UiButton { objectName: "gamePlay_"+modelData.id; iconName: "play"; text: "Play"; Layout.preferredWidth: 120; Layout.minimumWidth: 120; enabled: modelData.installed && games.controllerConnected && !games.busy && !home.calls.busy && !home.cast.busy; onClicked: { page.selectGame(index);page.playSelected() } }
                }
            }
            Text { anchors.centerIn: parent; width: Math.min(600,parent.width-40); visible: !gameList.count; text: "Choose games in games.json on your build computer, then run the Games build and install scripts."; color: Theme.muted; font.pixelSize: 23; horizontalAlignment: Text.AlignHCenter; wrapMode: Text.WordWrap }
        }

    }
    Connections {
        target: games
        function onGameEnded() { const win=page.Window.window;if(win)win.requestActivate();page.restoreSelection() }
        function onNavigationAction(action) {
            if(!page.active || games.busy || controllers.visible || page.overlayBlocksNavigation())return
            screenControl.activity()
            if(action==="up")page.selectGame(gameList.currentIndex-1)
            else if(action==="down")page.selectGame(gameList.currentIndex+1)
            else if(action==="play")page.playSelected()
            else if(action==="back")page.back()
        }
    }

    Dialog {
        id: controllers; objectName: "gamesControllersDialog"
        parent: Overlay.overlay; anchors.centerIn: parent
        width: Math.min(parent.width-24,900); height: Math.min(parent.height-24,720)
        modal: true; padding: 20; background: Rectangle { color: Theme.surface; radius: Theme.radius }
        onOpened: { bluetooth.setControllerSetup(true);games.setTesting(true) }
        onClosed: { games.setTesting(false);bluetooth.setControllerSetup(false) }
        contentItem: ColumnLayout {
            spacing: 16
            RowLayout {
                objectName: "gamesControllerHeader"
                Layout.fillWidth: true; Layout.minimumHeight: 64
                Text { text: "Controllers"; color: Theme.ink; font.pixelSize: 28; Layout.fillWidth: true }
                UiButton { objectName: "gamesScanButton"; text: bluetooth.controllerScanning ? "Scanning…" : "Pair new"; enabled: bluetooth.available && !bluetooth.controllerScanning; onClicked: bluetooth.scanControllers() }
                UiButton { iconName: "close"; onClicked: controllers.close() }
            }
            ScrollView {
                id: controllerScroll; objectName: "gamesControllerScroll"
                Layout.fillWidth: true; Layout.fillHeight: true; clip: true
                contentWidth: availableWidth
                Column {
                    width: controllerScroll.availableWidth; spacing: 20
                    Text { width: parent.width; text: "Use the controller’s Bluetooth pairing mode. USB receivers also work without pairing."; color: Theme.muted; font.pixelSize: 20; wrapMode: Text.WordWrap }
                    Column {
                        objectName: "gamesControllerList"
                        width: parent.width; spacing: 10
                        Repeater {
                            model: bluetooth.controllers
                            Rectangle {
                                required property var modelData
                                required property int index
                                objectName: "gamesControllerRow"+index
                                width: parent.width; height: 80; radius: 12; color: Theme.raised
                                RowLayout {
                                    anchors.fill: parent; anchors.margins: 8; spacing: 12
                                    Text { text: modelData.name; color: Theme.ink; font.pixelSize: 22; Layout.fillWidth: true; Layout.minimumWidth: 0; elide: Text.ElideRight }
                                    UiButton { text: modelData.connected ? "Disconnect" : modelData.paired ? "Connect" : "Pair"; onClicked: modelData.connected ? bluetooth.disconnectController(modelData.path) : bluetooth.pairController(modelData.path) }
                                    UiButton { visible: modelData.paired; iconName: "trash"; onClicked: bluetooth.forgetController(modelData.path) }
                                }
                            }
                        }
                        Text { visible: !bluetooth.controllers.length; width: parent.width; height: 80; verticalAlignment: Text.AlignVCenter; text: bluetooth.controllerScanning ? "Looking for controllers…" : "No controllers found"; color: Theme.muted; font.pixelSize: 22 }
                    }
                    Rectangle { width: parent.width; height: 1; color: Theme.border }
                    Text { width: parent.width; text: games.input.connected ? games.input.name + (games.input.mapped ? " · ready" : " · raw input") : "Press a button or move a stick to test"; color: games.input.connected ? Theme.accent : Theme.muted; font.pixelSize: 22; wrapMode: Text.WordWrap }
                    Text { objectName: "gamesInputButtons"; width: parent.width; text: games.input.buttons && games.input.buttons.length ? games.input.buttons.join(" · ").toUpperCase() : "—"; color: Theme.ink; font.pixelSize: 23; wrapMode: Text.WordWrap }
                    GridLayout {
                        width: parent.width; height: implicitHeight; columns: width>640 ? 3 : 2; columnSpacing: 20; rowSpacing: 18
                        Repeater {
                            model: games.input.axes || []
                            ColumnLayout {
                                required property int index
                                required property int modelData
                                Layout.fillWidth: true; Layout.minimumWidth: 0; spacing: 8
                                Rectangle {
                                    Layout.fillWidth: true; Layout.preferredHeight: 12; Layout.minimumHeight: 12; radius: 6; color: Theme.background
                                    Rectangle { x: parent.width/2 + Math.min(0,modelData/16*parent.width/2); width: Math.min(1,Math.abs(modelData)/16)*parent.width/2; height: parent.height; radius: 6; color: Theme.accent }
                                }
                                Text { text: games.input.mapped && index<6 ? ["Left X","Left Y","Right X","Right Y","L trigger","R trigger"][index] : "Axis "+(index+1); color: Theme.muted; font.pixelSize: 18; Layout.alignment: Qt.AlignHCenter }
                            }
                        }
                    }
                    Text { width: parent.width; visible: bluetooth.problem.length>0 || !!games.input.error; text: bluetooth.problem || games.input.error || ""; color: Theme.danger; font.pixelSize: 20; wrapMode: Text.WordWrap }
                }
            }
            RowLayout {
                objectName: "gamesPairConfirmation"
                visible: bluetooth.confirmationPending; Layout.fillWidth: true; Layout.minimumHeight: 64
                Text { text: "Pair with "+bluetooth.confirmationName+"? "+bluetooth.confirmationCode; color: Theme.ink; font.pixelSize: 22; Layout.fillWidth: true; wrapMode: Text.WordWrap }
                UiButton { text: "Decline"; onClicked: bluetooth.confirmPairing(false) }
                UiButton { text: "Pair"; primary: true; onClicked: bluetooth.confirmPairing(true) }
            }
        }
    }
}
