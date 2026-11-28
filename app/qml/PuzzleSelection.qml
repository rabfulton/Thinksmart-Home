import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

Item {
    id: selection
    property bool showBack: false
    property var client
    signal back()
    signal choose(string gameId)
    ColumnLayout {
        anchors.fill: parent; anchors.margins: 24; spacing: 24
        RowLayout {
            Layout.fillWidth: true; spacing: 16
            UiButton { objectName: "puzzlesBack"; visible: selection.showBack; iconName: "back"; description: "Back to dashboard"; onClicked: selection.back() }
            ColumnLayout {
                Layout.fillWidth: true; spacing: 6
                Text { text: "Puzzles"; color: Theme.ink; font.pixelSize: 32 }
                Text { text: "Recently played first"; color: Theme.muted; font.pixelSize: 17 }
            }
        }
        ListView {
            objectName: "puzzleSelectionList"
            Layout.fillWidth: true; Layout.fillHeight: true
            clip: true; spacing: 14
            model: selection.client ? selection.client.games : []
            boundsBehavior: Flickable.StopAtBounds
            ScrollBar.vertical: ScrollBar { }
            delegate: UiButton {
                required property var modelData
                objectName: "puzzleChoice_" + modelData.id
                width: ListView.view.width; height: 116
                enabled: selection.client && !selection.client.busy
                description: "Play " + modelData.title
                contentItem: RowLayout {
                    spacing: 22
                    Rectangle {
                        Layout.preferredWidth: 84; Layout.preferredHeight: 84
                        color: Theme.tint; radius: 18
                        Text { anchors.centerIn: parent; text: modelData.badge; color: Theme.accent; font.pixelSize: 25; font.weight: Font.DemiBold }
                    }
                    ColumnLayout {
                        Layout.fillWidth: true; spacing: 9
                        Text { text: modelData.title; color: Theme.ink; font.pixelSize: 27; font.weight: Font.Medium }
                        Text { text: modelData.description; color: Theme.muted; font.pixelSize: 18; Layout.fillWidth: true; elide: Text.ElideRight }
                    }
                    UiIcon { name: "next"; tint: Theme.muted; Layout.rightMargin: 12 }
                }
                onClicked: selection.choose(modelData.id)
            }
        }
    }
}
