import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import ThinkSmart 1.0

Item {
    id: page
    property bool active: false
    property real keyboardHeight: 0
    readonly property var calls: home.calls
    readonly property bool landscape: width > height
    property string selectedContactId: ""
    property bool previewAllowed: false
    readonly property var selectedPeer: {
        const peers=calls.peers
        for(let i=0;i<peers.length;i++)if(peers[i].id===selectedContactId)return peers[i]
        return peers.length ? peers[0] : null
    }
    signal back()
    Component.onCompleted: { previewAllowed=!calls.busy;calls.refreshDevices() }
    Binding { target: calls; property: "previewActive"; restoreMode: Binding.RestoreNone; value: page.active && page.previewAllowed && videoChoice.checked && calls.ready && !calls.busy && !calls.saving }
    Component.onDestruction: calls.setPreviewActive(false)
    Connections {
        target: calls
        function onChanged() { if(calls.busy){contactEditor.close();callSettings.close();deleteContact.close()} }
    }
    function hideKeyboard() { page.forceActiveFocus();Qt.inputMethod.hide() }
    function editContact(peer) {
        contactEditor.contactId=peer ? peer.id : ""
        contactName.text=peer ? peer.name : "";contactAddress.text=peer ? peer.address : ""
        contactPort.text=String(peer && peer.port ? peer.port : 5060)
        contactEditor.open()
    }
    onActiveChanged: if(!active){contactEditor.close();callSettings.close();deleteContact.close()}
    component Label: Text { color: Theme.ink; font.pixelSize: 21; textFormat: Text.PlainText; wrapMode: Text.WordWrap; Layout.fillWidth: true }
    component Field: TextField {
        Layout.fillWidth: true; implicitHeight: 60; font.pixelSize: 22; color: Theme.ink; placeholderTextColor: Theme.faint
        selectionColor: Theme.accent; selectedTextColor: Theme.accentInk; selectByMouse: true
        inputMethodHints: Qt.ImhNoPredictiveText | Qt.ImhNoAutoUppercase
        background: Rectangle { color: Theme.raised; radius: 12; border.color: parent.activeFocus ? Theme.accent : Theme.border }
        onAccepted: page.hideKeyboard()
    }
    component Choice: ComboBox {
        id: choice; Layout.fillWidth: true; implicitHeight: 60; font.pixelSize: 22
        textRole: "name"; valueRole: "id"
        palette.button: Theme.raised; palette.buttonText: Theme.ink; palette.base: Theme.raised; palette.text: Theme.ink; palette.window: Theme.raised
        contentItem: Text { leftPadding: 14; text: choice.displayText; color: Theme.ink; font.pixelSize: 22; verticalAlignment: Text.AlignVCenter; elide: Text.ElideRight }
        delegate: ItemDelegate {
            required property int index; width: choice.width; height: 60
            contentItem: Text { text: choice.textAt(index); color: Theme.ink; font.pixelSize: 22; verticalAlignment: Text.AlignVCenter }
            background: Rectangle { color: parent.highlighted ? Theme.tint : Theme.raised }
        }
    }
    GridLayout {
        anchors.fill: parent; columns: page.landscape && !calls.busy ? 2 : 1; rowSpacing: 12; columnSpacing: 16
        Rectangle {
            id: picture; objectName: "callPictureArea"; Layout.fillWidth: true; Layout.fillHeight: true
            Layout.minimumHeight: 140; Layout.minimumWidth: 200
            color: calls.busy ? "black" : Theme.surface; radius: calls.busy ? 0 : Theme.radius
            border.width: calls.busy ? 0 : 1; border.color: Theme.border; clip: true
            CallVideo {
                id: video; objectName: "callVideo"; anchors.fill: parent
                path: calls.busy ? calls.framePath : calls.previewPath
                active: page.active && (calls.connected || calls.previewActive)
                transform: Scale { origin.x: video.width/2; xScale: !calls.busy ? -1 : 1 }
            }
            Column {
                anchors.centerIn: parent; width: Math.max(100,parent.width-48); spacing: 18; visible: !video.hasFrame
                UiIcon { anchors.horizontalCenter: parent.horizontalCenter; name: calls.connected ? "call" : "camera"; tint: Theme.accent; width: 68; height: 68 }
                Text { width: parent.width; text: calls.connected ? "Audio connected" : calls.busy ? calls.status : !calls.ready ? calls.status : !videoChoice.checked ? "Audio call" : calls.previewProblem || (calls.cameraAvailable ? "Position yourself in the camera preview" : "Camera setup pending"); color: Theme.ink; font.pixelSize: 25; horizontalAlignment: Text.AlignHCenter; wrapMode: Text.WordWrap; textFormat: Text.PlainText }
                UiButton { objectName: "callsRetryPreview"; anchors.horizontalCenter: parent.horizontalCenter; visible: !calls.busy && calls.ready && videoChoice.checked; text: "Preview"; iconName: "camera"; onClicked: { page.previewAllowed=true;calls.setPreviewActive(false);calls.setPreviewActive(true) } }
            }
            UiButton { objectName: "callsBack"; anchors.left: parent.left; anchors.top: parent.top; anchors.margins: 12; visible: !calls.busy; iconName: "back"; onClicked: page.back() }
            Rectangle {
                anchors.left: parent.left; anchors.bottom: parent.bottom; anchors.margins: 12
                visible: !calls.busy && (video.hasFrame || calls.settingsProblem.length>0 || calls.saving)
                width: Math.min(parent.width-24,caption.implicitWidth+24); height: caption.implicitHeight+20; radius: 12; color: Theme.surface
                Text { id: caption; anchors.fill: parent; anchors.margins: 10; text: calls.settingsProblem || (calls.saving ? "Saving…" : "Camera preview"); color: calls.settingsProblem ? Theme.danger : Theme.muted; font.pixelSize: 17; wrapMode: Text.WordWrap }
            }
        }
        Rectangle {
            objectName: "callsContactsPanel"; visible: !calls.busy
            Layout.fillWidth: !page.landscape; Layout.preferredWidth: page.landscape ? 260 : -1
            Layout.fillHeight: page.landscape; Layout.preferredHeight: page.landscape ? -1 : Math.min(350,page.height*.42)
            color: Theme.surface; radius: Theme.radius; border.color: Theme.border
            ColumnLayout {
                anchors.fill: parent; anchors.margins: 12; spacing: 12
                RowLayout {
                    Label { text: "Contacts"; font.pixelSize: 22; elide: Text.ElideRight; maximumLineCount: 1 }
                    UiButton { objectName: "callsAddContact"; implicitWidth: 48; implicitHeight: 56; iconName: "add"; description: "Add contact"; enabled: !calls.saving && calls.peers.length<16; onClicked: page.editContact(null) }
                    UiButton { objectName: "callsSettings"; implicitWidth: 48; implicitHeight: 56; iconName: "settings"; description: "Call settings"; enabled: !calls.saving; onClicked: callSettings.open() }
                }
                ListView {
                    objectName: "callsContactList"; Layout.fillWidth: true; Layout.fillHeight: true; clip: true; spacing: 6; model: calls.peers
                    ScrollBar.vertical: ScrollBar {}
                    delegate: ItemDelegate {
                        required property var modelData; required property int index
                        objectName: "callsContact"+index; width: ListView.view.width; height: 56
                        highlighted: page.selectedPeer && modelData.id===page.selectedPeer.id
                        contentItem: Text { text: modelData.name; color: Theme.ink; font.pixelSize: 21; textFormat: Text.PlainText; elide: Text.ElideRight; verticalAlignment: Text.AlignVCenter }
                        background: Rectangle { radius: 10; color: parent.highlighted ? Theme.tint : Theme.raised; border.color: parent.highlighted ? Theme.accent : Theme.border }
                        onClicked: page.selectedContactId=modelData.id
                    }
                    Label { anchors.centerIn: parent; width: parent.width; visible: calls.peers.length===0; text: "Add a contact to get started."; color: Theme.muted; horizontalAlignment: Text.AlignHCenter }
                }
                RowLayout {
                    Switch {
                        id: videoChoice; objectName: "callsVideoChoice"; text: "Video"; checked: calls.cameraAvailable; enabled: calls.cameraAvailable; font.pixelSize: 21; Layout.fillWidth: true; implicitHeight: 56
                        indicator: Rectangle { implicitWidth: 58; implicitHeight: 32; x: videoChoice.leftPadding; y: (videoChoice.height-height)/2; radius: 16; color: videoChoice.checked ? Theme.accent : Theme.raised; border.color: Theme.border
                            Rectangle { width: 24; height: 24; radius: 12; x: videoChoice.checked ? parent.width-width-4 : 4; y: 4; color: videoChoice.checked ? Theme.accentInk : Theme.ink }
                        }
                        contentItem: Text { text: videoChoice.text; color: Theme.ink; font: videoChoice.font; leftPadding: videoChoice.indicator.width+12; verticalAlignment: Text.AlignVCenter }
                    }
                    UiButton { objectName: "callsEditContact"; implicitWidth: 56; implicitHeight: 56; text: "…"; description: "Edit selected contact"; enabled: !!page.selectedPeer && !calls.saving; onClicked: page.editContact(page.selectedPeer) }
                }
                UiButton { objectName: "callsDial"; Layout.fillWidth: true; primary: true; text: "Call"; iconName: videoChoice.checked ? "camera" : "call"; enabled: calls.ready && !!page.selectedPeer && !calls.saving; onClicked: calls.dial(page.selectedPeer.id,videoChoice.checked) }
            }
        }
    }
    Rectangle {
        visible: calls.busy; anchors.horizontalCenter: parent.horizontalCenter; anchors.bottom: parent.bottom; anchors.bottomMargin: 20
        width: Math.min(parent.width-24,650); height: callControls.implicitHeight+24
        color: Theme.surface; radius: 20; border.color: Theme.border
        Flow {
            id: callControls; objectName: "callControls"; anchors.top: parent.top; anchors.left: parent.left; anchors.right: parent.right; anchors.margins: 12; spacing: 12
            UiButton { objectName: "callAnswer"; visible: calls.incoming; text: "Audio only"; primary: !calls.cameraAvailable; iconName: "call"; onClicked: calls.answer(false) }
            UiButton { objectName: "callAnswerVideo"; visible: calls.incoming && calls.cameraAvailable; text: "Answer with video"; primary: true; iconName: "camera"; onClicked: calls.answer(true) }
            UiButton { objectName: "callMute"; visible: calls.connected; text: calls.muted ? "Unmute" : "Mute"; selected: calls.muted; onClicked: calls.toggleMute() }
            UiButton { objectName: "callSpeakerMute"; visible: !calls.incoming; iconName: "volume"; selected: home.muted; description: "Mute speaker"; onClicked: home.toggleMute() }
            Slider {
                id: callVolume; objectName: "callVolume"; visible: !calls.incoming; width: Math.min(190,page.width*.24); height: 64
                from: 0; to: 100; stepSize: 1; value: home.volume; onMoved: home.setVolume(Math.round(value))
                background: Rectangle { x: callVolume.leftPadding; y: callVolume.topPadding+callVolume.availableHeight/2-3; width: callVolume.availableWidth; height: 6; radius: 3; color: Theme.raised
                    Rectangle { width: callVolume.visualPosition*parent.width; height: 6; radius: 3; color: Theme.accent }
                }
                handle: Rectangle { x: callVolume.leftPadding+callVolume.visualPosition*(callVolume.availableWidth-width); y: callVolume.topPadding+callVolume.availableHeight/2-height/2; width: 30; height: 30; radius: 15; color: Theme.accent }
            }
            UiButton { objectName: "callHangup"; visible: calls.busy; text: calls.incoming ? "Decline" : "Hang up"; iconName: "close"; onClicked: calls.hangup() }
        }
    }
    Dialog {
        id: contactEditor; objectName: "callContactEditor"; property string contactId: ""
        parent: Overlay.overlay; width: Math.min(620,parent.width-40); height: Math.min(440,parent.height-page.keyboardHeight-32)
        x: (parent.width-width)/2; y: Math.max(12,(parent.height-page.keyboardHeight-height)/2)
        modal: true; focus: true; padding: 20; closePolicy: Popup.CloseOnEscape
        onClosed: page.hideKeyboard()
        background: Rectangle { color: Theme.surface; radius: Theme.radius; border.color: Theme.border }
        contentItem: ColumnLayout {
            spacing: 12
            RowLayout {
                UiButton { objectName: "callContactCancel"; iconName: "back"; onClicked: contactEditor.close() }
                Label { text: contactEditor.contactId ? "Edit contact" : "Add contact"; font.pixelSize: 25 }
                UiButton { objectName: "callContactSave"; text: "Save"; primary: true; enabled: !calls.saving && !calls.busy && contactPort.acceptableInput; onClicked: { page.hideKeyboard();if(calls.saveContact(contactEditor.contactId,contactName.text,contactAddress.text,Number(contactPort.text)))contactEditor.close() } }
            }
            Flickable {
                id: contactFields; Layout.fillWidth: true; Layout.fillHeight: true; clip: true; contentHeight: fields.implicitHeight
                ScrollBar.vertical: ScrollBar {}
                function reveal(item) { const y=item.mapToItem(fields,0,0).y;contentY=Math.max(0,Math.min(contentHeight-height,y+item.height-height+12)) }
                onHeightChanged: if(contactPort.activeFocus)Qt.callLater(()=>reveal(contactPort));else if(contactAddress.activeFocus)Qt.callLater(()=>reveal(contactAddress));else if(contactName.activeFocus)Qt.callLater(()=>reveal(contactName))
                ColumnLayout {
                    id: fields; width: contactFields.width; spacing: 12
                    Field { id: contactName; objectName: "callContactName"; placeholderText: "Name"; maximumLength: 80; onActiveFocusChanged: if(activeFocus)Qt.callLater(()=>contactFields.reveal(contactName)) }
                    Field { id: contactAddress; objectName: "callContactAddress"; placeholderText: "Tailscale IPv4 · 100.x.x.x"; maximumLength: 15; inputMethodHints: Qt.ImhFormattedNumbersOnly; onActiveFocusChanged: if(activeFocus)Qt.callLater(()=>contactFields.reveal(contactAddress)) }
                    RowLayout {
                        Layout.fillWidth: true
                        Label { text: "SIP port" }
                        Field { id: contactPort; objectName: "callContactPort"; text: "5060"; Layout.preferredWidth: 160; Layout.fillWidth: false; maximumLength: 5; inputMethodHints: Qt.ImhDigitsOnly; validator: IntValidator { bottom: 1; top: 65535 }
                            onActiveFocusChanged: if(activeFocus)Qt.callLater(()=>contactFields.reveal(contactPort)) }
                    }
                    Label { text: calls.settingsProblem; visible: text.length>0; color: Theme.danger; font.pixelSize: 18 }
                    Label { text: "This device: "+calls.localAddress; font.pixelSize: 17; color: Theme.muted }
                    UiButton { objectName: "callContactDelete"; visible: contactEditor.contactId.length>0; iconName: "trash"; text: "Delete contact"; enabled: !calls.busy && !calls.saving; onClicked: { page.hideKeyboard();deleteContact.open() } }
                }
            }
        }
    }
    Dialog {
        id: deleteContact; objectName: "callContactDeleteConfirm"; parent: Overlay.overlay; anchors.centerIn: parent; width: Math.min(560,parent.width-40)
        modal: true; padding: 24; background: Rectangle { color: Theme.surface; radius: Theme.radius; border.color: Theme.border }
        contentItem: ColumnLayout {
            spacing: 20
            Label { text: "Delete "+contactName.text+" from Contacts?"; font.pixelSize: 25 }
            RowLayout {
                UiButton { text: "Cancel"; Layout.fillWidth: true; onClicked: deleteContact.close() }
                UiButton { objectName: "callContactDeleteAccept"; text: "Delete"; iconName: "trash"; Layout.fillWidth: true; onClicked: if(calls.removeContact(contactEditor.contactId)){deleteContact.close();contactEditor.close()} }
            }
        }
    }
    Dialog {
        id: callSettings; objectName: "callSettingsDialog"; parent: Overlay.overlay; anchors.centerIn: parent; width: Math.min(620,parent.width-40)
        modal: true; focus: true; padding: 24
        onOpened: { ringtoneChoice.currentIndex=Math.max(0,ringtoneChoice.indexOfValue(calls.ringtone));resolutionChoice.currentIndex=Math.max(0,resolutionChoice.indexOfValue(calls.resolution)) }
        background: Rectangle { color: Theme.surface; radius: Theme.radius; border.color: Theme.border }
        contentItem: ColumnLayout {
            spacing: 16
            Label { text: "Call settings"; font.pixelSize: 28 }
            Label { text: "Ringtone"; color: Theme.muted }
            Choice { id: ringtoneChoice; objectName: "callRingtone"; model: [{id:"soft",name:"Soft"},{id:"classic",name:"Classic"},{id:"chime",name:"Chime"},{id:"silent",name:"Silent"}] }
            Label { text: "Outgoing video · 15 fps"; color: Theme.muted }
            Choice { id: resolutionChoice; objectName: "callResolution"; model: [{id:"640x480",name:"640 × 480 · lower bandwidth"},{id:"1024x768",name:"1024 × 768 · recommended"},{id:"1280x960",name:"1280 × 960 · high"}] }
            Label { text: "Video keeps the camera’s 4:3 shape. Changes apply to the next call."; color: Theme.muted; font.pixelSize: 17 }
            RowLayout {
                UiButton { text: "Cancel"; Layout.fillWidth: true; onClicked: callSettings.close() }
                UiButton { objectName: "callSettingsSave"; text: "Save"; primary: true; Layout.fillWidth: true; enabled: !calls.busy && !calls.saving; onClicked: if(calls.configure(ringtoneChoice.currentValue,resolutionChoice.currentValue))callSettings.close() }
            }
        }
    }
}
