import QtQuick
import QtQuick.Layouts

Rectangle {
    id: panel
    required property var stats
    required property bool wide
    signal retry()
    readonly property int attempts: stats.attempts || 0
    readonly property string recent: stats.recent || ""
    readonly property int lastTen: recent.split("1").length-1
    readonly property bool goal: recent.length===10 && lastTen>=9
    height: wide ? 114 : 218
    color: "#75041921"
    radius: 16
    border.color: goal ? "#ffda8c" : "#33ffffff"
    component Metric: Column {
        required property string title
        required property string value
        property color ink: "#fffdf5"
        Layout.fillWidth: true
        Layout.alignment: Qt.AlignVCenter
        spacing: 5
        Text {
            text: parent.title
            color: "#def1ed"
            font.pixelSize: 18
        }
        Text {
            text: parent.value
            color: parent.ink
            font.bold: true
            font.pixelSize: 30
        }
    }
    GridLayout {
        anchors.fill: parent
        anchors.margins: 20
        columns: panel.wide ? 2 : 1
        columnSpacing: 30
        rowSpacing: 14
        RowLayout {
            Layout.fillWidth: true
            spacing: 20
            Metric {
                title: "Accuracy"
                value: panel.attempts ? (100*panel.stats.correct/panel.attempts).toFixed(1)+"%" : "—"
                ink: "#ffda8c"
            }
            Metric {
                title: "Correct"
                value: (panel.stats.correct || 0)+" / "+panel.attempts
            }
            Metric { title: "Streak"; value: String(panel.stats.streak || 0) }
            Metric { title: "Best streak"; value: String(panel.stats.best || 0) }
        }
        RowLayout {
            Layout.fillWidth: true
            spacing: 20
            Column {
                Layout.fillWidth: true
                spacing: 9
                Text {
                    text: (panel.goal ? "Goal reached" : "Goal  9 of 10")+"    ·    Last ten"+(panel.recent.length ? "   "+panel.lastTen+"/"+panel.recent.length : "")
                    color: panel.goal ? "#ffda8c" : "#def1ed"
                    font.pixelSize: 18
                }
                Row {
                    spacing: 6
                    Repeater {
                        model: 10
                        Rectangle {
                            required property int index
                            readonly property string result: panel.recent.charAt(index)
                            width: 29; height: 29; radius: 15
                            color: !result ? "#20ffffff" : result==="1" ? "#89edc9" : "#ffb7a3"
                            Text {
                                anchors.centerIn: parent
                                text: !parent.result ? "" : parent.result==="1" ? "✓" : "×"
                                font.bold: true; font.pixelSize: 20; color: "#092a29"
                            }
                        }
                    }
                }
            }
            UiButton {
                objectName: "trainerRetry"
                text: "Retry last miss"
                enabled: !!panel.stats.retry && !panel.stats.grading
                implicitHeight: 58
                onClicked: panel.retry()
            }
        }
    }
}
