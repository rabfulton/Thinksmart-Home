import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

ApplicationWindow {
    id: window
    visible: true
    width: 800; height: 1280
    visibility: Window.FullScreen
    title: "ThinkSmart Home"
    color: Theme.background
    font.family: Theme.font
    readonly property bool wide: width > height
    readonly property bool inCallView: selectedApp === "calls" && home.calls.busy
    readonly property bool inCastView: selectedApp === "cast" && home.cast.streaming
    property string selectedApp: ""
    property bool conversationAppOpen: false
    property var wakeReturnTarget: null
    onSelectedAppChanged: if(selectedApp !== "assistant")wakeReturnTarget = null
    readonly property var pageNames: home.dashboardPages
    readonly property var pageDefinitions: home.pageDefinitions
    function pageForModule(name) { for(let i=0;i<pageDefinitions.length;i++)if(pageDefinitions[i].module === name)return i;return -1 }
    function pageIndex(name) { return pageNames.indexOf(name) }
    function showDashboardPage(index) { if(index < 0)return; selectedApp = ""; dashboardPages.setCurrentIndex(index) }
    function showWakeConversation() {
        wakeReturnTarget = selectedApp === "assistant" ? null : ({app: selectedApp, page: currentPage.id})
        selectedApp = "assistant"
    }
    function returnFromWakeConversation() {
        const target = wakeReturnTarget
        wakeReturnTarget = null
        if(!target || selectedApp !== "assistant")return
        const index = pageIndex(target.page)
        if(index >= 0 && dashboardPages.currentIndex !== index)dashboardPages.setCurrentIndex(index)
        selectedApp = target.app
    }
    function weatherValue(n, unit) { return typeof n === "number" && isFinite(n) ? Math.round(n) + unit : "—" }
    readonly property color ink: Theme.ink
    readonly property color quiet: Theme.muted
    readonly property color gold: Theme.accent
    function openApplicationView(app) {
        // Widget page IDs are user-defined and can also be application names.
        // Only a dedicated module page substitutes for the expanded app view.
        const index=app === "home" ? pageIndex("home") : pageForModule(app)
        if(index>=0)showDashboardPage(index);else selectedApp=app
    }
    Connections {
        target: home
        function onOpenAppRequested(app) { window.openApplicationView(app) }
        function onApplicationOpenRequested(app,fromAssistant) {
            window.conversationAppOpen=fromAssistant && assistant.active
            window.openApplicationView(app)
        }
    }
    Connections {
        target: assistant
        function onWakeConversationStarted() { window.showWakeConversation() }
        function onChanged() { if(!assistant.active) { window.conversationAppOpen=false;window.returnFromWakeConversation() } }
    }
    Binding { target: Theme; property: "paletteName"; value: home.themeName }
    Binding { target: Theme; property: "palette"; value: home.themePalette }
    Binding { target: Theme; property: "names"; value: home.personal.themeNames }
    Binding {
        target: home.systemStats; property: "active"
        value: home.modules.assistant && window.selectedApp === "" && window.pageDefinitions[dashboardPages.currentIndex] && (window.pageDefinitions[dashboardPages.currentIndex].widgets || []).indexOf("assistant") >= 0 && !dashboardPages.transitioning && !screenControl.sleeping
    }
    Binding { target: home.iptv; property: "active"; value: home.modules.iptv && !screenControl.sleeping && !home.video.visible && (window.selectedApp === "iptv" || (window.pageRunning && window.currentPage.module === "iptv")) }
    Binding { target: home.markets; property: "active"; value: home.modules.markets && !screenControl.sleeping && !dashboardPages.transitioning && (window.selectedApp === "markets" || (window.selectedApp === "" && (window.currentPage.module === "markets" || (window.currentPage.widgets || []).indexOf("markets") >= 0))) }
    Binding { target: home.audiobooks; property: "active"; value: home.modules.audiobooks && !screenControl.sleeping && !dashboardPages.transitioning && (window.selectedApp === "audiobooks" || (window.selectedApp === "" && (window.currentPage.widgets || []).indexOf("audiobooks") >= 0)) }
    Binding { target: home.tvArchive; property: "active"; value: home.modules.tvarchive && !screenControl.sleeping && (window.selectedApp === "tvarchive" || (window.selectedApp === "" && !dashboardPages.transitioning && (window.currentPage.widgets || []).indexOf("tvarchive") >= 0)) }
    // Services have one owner even when several pages show the same module.
    readonly property var currentPage: pageDefinitions[dashboardPages.currentIndex] || ({})
    readonly property bool browsingTv: selectedApp === "tvarchive" || selectedApp === "iptv" || (selectedApp === "" && currentPage.module === "iptv")
    readonly property bool musicQueueControls: home.modules.navidrome && musicLibrary.queueCount>0 && (home.source==="navidrome" || window.selectedApp==="music")
    readonly property bool playingCards: selectedApp === "cards" || (selectedApp === "" && currentPage.module === "cards")
    readonly property bool fullScreenCards: playingCards && home.cards.state.id !== "" && !home.calls.busy
    readonly property bool edgeToEdge: inCallView || inCastView || fullScreenCards
    Binding { target: home.cards; property: "active"; value: home.modules.cards && !screenControl.sleeping && (window.selectedApp === "cards" || (window.pageRunning && window.currentPage.module === "cards")) }
    readonly property bool playingPuzzle: selectedApp === "puzzles" || (selectedApp === "" && currentPage.module === "puzzles")
    readonly property bool readingRecipe: selectedApp === "recipes" || (selectedApp === "" && currentPage.module === "recipes")
    readonly property bool pageRunning: selectedApp === "" && !dashboardPages.transitioning && !screenControl.sleeping
    // Apply after active-state changes finish: display notifications also drive
    // puzzle activation, so restoring a lock during wake must not re-enter it.
    Binding { target: screenControl; property: "idleInhibited"; delayed: true; value: (home.modules.cards && home.cards.active && home.cards.state.id !== "" && home.cards.preferences.awake === 1) || (home.modules.puzzles && home.puzzles.active && !home.puzzles.choosing && home.puzzles.keepAwake) }
    Binding { target: home.puzzles; property: "active"; value: home.modules.puzzles && !screenControl.sleeping && (window.selectedApp === "puzzles" || (window.pageRunning && window.currentPage.module === "puzzles")) }
    Binding { target: chessGame; property: "active"; value: home.modules.chess && !screenControl.sleeping && (window.selectedApp === "chess" || (window.pageRunning && window.currentPage.module === "chess")) }
    Binding { target: home.newsSettings; property: "active"; value: home.modules.news && !screenControl.sleeping && (window.selectedApp === "news" || (window.pageRunning && window.currentPage.module === "news")) }


    ColumnLayout {
        anchors.fill: parent; anchors.margins: window.edgeToEdge ? 0 : 24; spacing: window.edgeToEdge ? 0 : 18
        visible: window.selectedApp !== "layout-settings"
        enabled: !screenControl.sleeping && !screenControl.powerPending
        Item {
            id: topBar; objectName: "systemTopBar"
            visible: !window.edgeToEdge && window.selectedApp !== "video" && !home.video.visible
            Layout.fillWidth: true; Layout.preferredHeight: 70
            RowLayout {
                anchors.fill: parent; spacing: 12
                ColumnLayout {
                    spacing: 3
                    Text { text: home.clock; color: Theme.ink; font.pixelSize: 36; font.weight: Font.Medium }
                    Text { text: home.date; color: Theme.muted; font.pixelSize: 15 }
                }
                Item { Layout.fillWidth: true }
                UiButton { objectName: "returnToCall"; visible: home.calls.busy && window.selectedApp !== "calls"; iconName: "call"; description: "Return to call"; onClicked: window.selectedApp="calls" }
                UiButton { objectName: "powerButton"; implicitWidth: 96; iconName: "settings"; description: "Device settings"; onClicked: screenControl.showPowerMenu() }
                UiButton { objectName: "screenOffButton"; implicitWidth: 96; iconName: "power"; description: "Screen off"; onClicked: screenControl.sleep() }
            }
            Flickable {
                objectName: "dashboardPageSelector"
                anchors.centerIn: parent
                width: Math.min(pageTabs.implicitWidth, parent.width - (home.calls.busy ? 500 : 420)); height: 54
                contentWidth: pageTabs.implicitWidth; clip: true; flickableDirection: Flickable.HorizontalFlick
                Row {
                    id: pageTabs; spacing: 6
                    Repeater {
                        model: window.pageDefinitions
                        UiButton {
                            id: pageTab
                            required property var modelData
                            required property int index
                            objectName: modelData.id === "news" ? "moreAppsPageButton" : modelData.id === "home" ? "homePageButton" : modelData.id === "chess" ? "chessPageButton" : modelData.id === "notes" ? "notesPageButton" : "pageButton_" + modelData.id
                            text: modelData.title; implicitHeight: 54; implicitWidth: Math.max(70, Math.min(180, implicitContentWidth + 24)); font.pixelSize: 17
                            contentItem: Text { text: pageTab.text; textFormat: Text.PlainText; elide: Text.ElideRight; font: pageTab.font; color: Theme.ink; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
                            selected: window.selectedApp === "" && dashboardPages.currentIndex === index
                            onClicked: window.showDashboardPage(index)
                        }
                    }
                }
            }
        }
        Text { visible: !(window.inCallView || window.inCastView) && home.configProblem.length > 0; text: home.configProblem; color: Theme.danger; wrapMode: Text.WordWrap; Layout.fillWidth: true }
        StackLayout {
            Layout.fillWidth: true; Layout.fillHeight: true
            currentIndex: window.selectedApp === "cards" ? 19 : window.selectedApp === "puzzles" ? 18 : window.selectedApp === "games" ? 17 : window.selectedApp === "cast" ? 16 : window.selectedApp === "calls" ? 15 : window.selectedApp === "chess" ? 12 : window.selectedApp === "notes" ? 13 : window.selectedApp === "news" ? 14 : window.selectedApp === "recipes" ? 11 : window.selectedApp === "tvarchive" ? 10 : window.selectedApp === "audiobooks" ? 9 : window.selectedApp === "markets" ? 8 : window.selectedApp === "iptv" ? 7 : window.selectedApp === "solar" ? 2 : (window.selectedApp === "music" ? 3 : (window.selectedApp === "video" ? 4 : (window.selectedApp === "weather" ? 5 : (window.selectedApp === "radio" ? 6 : (window.selectedApp.length ? 1 : 0)))))
            PathView {
                id: dashboardPages; objectName: "dashboardPages"
                clip: true; currentIndex: window.pageIndex("home"); model: window.pageNames.length; pathItemCount: count
                // Finger left: Home -> Chess -> Notes -> News -> Home.
                preferredHighlightBegin: 0.5; preferredHighlightEnd: 0.5
                highlightRangeMode: PathView.StrictlyEnforceRange
                highlightMoveDuration: 220; interactive: false
                readonly property bool transitioning: swipe.active || pageSnap.running || moving || Math.abs(offset - Math.round(offset)) > 0.001
                function settleAt(target) {
                    pageSnap.stop(); pageSnap.from = offset; pageSnap.to = target; pageSnap.start()
                }
                function setCurrentIndex(index) {
                    const target = (count - index) % count
                    let distance = target - offset
                    distance -= Math.round(distance / count) * count
                    settleAt(offset + distance)
                }
                NumberAnimation {
                    id: pageSnap; target: dashboardPages; property: "offset"
                    duration: 220; easing.type: Easing.OutCubic
                }
                // Qt 6.8 PathView only filters mouse grabs from child controls.
                // An axis-locked handler also supports touchscreen buttons and
                // leaves vertical feed scrolling to the news lists.
                DragHandler {
                    id: swipe; target: null; yAxis.enabled: false; enabled: dashboardPages.count > 1 && !(window.currentPage.module === "cards" && home.cards.state.id !== "") && !(window.currentPage.module === "puzzles" && !home.puzzles.choosing && ["2048","letterlinks","wordfall"].indexOf(home.puzzles.gameId) >= 0)
                    property real origin: 0
                    property real draggedOffset: 0
                    onActiveChanged: {
                        if(active) { pageSnap.stop(); origin = dashboardPages.offset; draggedOffset = origin }
                        else {
                            const distance = (draggedOffset - origin) * dashboardPages.width
                            const commit = Math.abs(distance) > dashboardPages.width * 0.18 || (Math.abs(distance) > 32 && Math.abs(centroid.velocity.x) > 600)
                            const step = commit ? (distance > 0 ? 1 : -1) : 0
                            pageSnap.stop(); pageSnap.from = draggedOffset; pageSnap.to = Math.round(origin) + step; pageSnap.start()
                        }
                    }
                    onActiveTranslationChanged: if(active) {
                        draggedOffset = origin + Math.max(-1, Math.min(1, activeTranslation.x / dashboardPages.width))
                        dashboardPages.offset = draggedOffset
                    }
                }
                path: Path {
                    startX: (1-dashboardPages.count)*dashboardPages.width/2; startY: dashboardPages.height / 2
                    PathLine { x: (1+dashboardPages.count)*dashboardPages.width/2; y: dashboardPages.height / 2 }
                }
                delegate: Loader {
                    required property int index
                    width: dashboardPages.width; height: dashboardPages.height
                    property var pageData: window.pageDefinitions[index] || ({})
                    property bool pageActive: window.selectedApp === "" && dashboardPages.currentIndex === index && !screenControl.sleeping
                    sourceComponent: pageData.kind === "widgets" ? homeComponent : pageData.module === "cards" ? cardsComponent : pageData.module === "puzzles" ? puzzlesComponent : pageData.module === "chess" ? chessComponent : pageData.module === "news" ? newsComponent : pageData.module === "notes" ? notesComponent : pageData.module === "iptv" ? iptvComponent : pageData.module === "markets" ? marketsComponent : pageData.module === "recipes" ? recipesComponent : null
                }
                Component { id: cardsComponent; CardsPage { objectName: "cardsFullPage"; active: parent.pageActive && !dashboardPages.transitioning } }
                Component { id: puzzlesComponent; PuzzlesPage { objectName: "puzzlesFullPage"; active: parent.pageActive && !dashboardPages.transitioning } }
                Component { id: recipesComponent; RecipesPage { objectName: "recipesFullPage"; active: parent.pageActive && !dashboardPages.transitioning } }
                Component { id: marketsComponent; MarketsPage { objectName: "marketsFullPage"; active: parent.pageActive && !dashboardPages.transitioning; keyboardHeight: virtualKeyboard.item ? virtualKeyboard.item.visibleHeight : 0; onBack: window.showDashboardPage(window.pageIndex("home")) } }
                Component { id: notesComponent; NotesPage { objectName: "notesPage" } }
                Component { id: iptvComponent; IptvPage { objectName: "iptvFullPage"; active: parent.pageActive && !dashboardPages.transitioning; keyboardHeight: virtualKeyboard.item ? virtualKeyboard.item.visibleHeight : 0; onBack: window.showDashboardPage(window.pageIndex("home")) } }
                Component {
                    id: chessComponent
                    ChessPage {
                        objectName: "chessPage"
                        active: parent.pageActive && !dashboardPages.transitioning
                    }
                }
                Component {
                    id: newsComponent
                    NewsPage {
                        objectName: "newsPage"
                        active: parent.pageActive && !dashboardPages.transitioning
                    }
                }
                Component {
                    id: homeComponent
                    WidgetDeck {
                        hostWindow: window
                        widgets: parent.pageData.widgets || []
                        pageActive: parent.pageActive
                        transitioning: dashboardPages.transitioning
                    }
                }
            }

            AssistantPage {
                objectName: "assistantPage"
                active: window.selectedApp === "assistant" && !screenControl.sleeping
                backgroundPlayback: window.conversationAppOpen || window.readingRecipe || (home.source === "iptv" && home.video.visible)
                onBack: {
                    if(window.wakeReturnTarget) {
                        assistant.stop("page_navigation")
                        window.returnFromWakeConversation()
                    } else window.selectedApp = ""
                }
            }
            EnergyPage { onBack: window.selectedApp = "" }
            MusicPage { active: window.selectedApp === "music"; onBack: window.selectedApp = "" }
            VideoLibraryPage { library: videoLibrary; heading: "Video"; active: window.selectedApp === "video"; onBack: window.selectedApp = "" }
            WeatherPage { objectName: "weatherAppPage"; hostWindow: window; keyboardHeight: virtualKeyboard.item ? virtualKeyboard.item.visibleHeight : 0; onBack: window.selectedApp = "" }
            RadioPage { objectName: "radioAppPage"; active: window.selectedApp === "radio" && !screenControl.sleeping; keyboardHeight: virtualKeyboard.item ? virtualKeyboard.item.visibleHeight : 0; onBack: window.selectedApp = "" }
            IptvPage { objectName: "iptvAppPage"; active: window.selectedApp === "iptv" && !screenControl.sleeping; keyboardHeight: virtualKeyboard.item ? virtualKeyboard.item.visibleHeight : 0; onBack: window.selectedApp = "" }
            MarketsPage { objectName: "marketsAppPage"; active: window.selectedApp === "markets" && !screenControl.sleeping; keyboardHeight: virtualKeyboard.item ? virtualKeyboard.item.visibleHeight : 0; onBack: window.selectedApp = "" }
            AudiobooksPage { objectName: "audiobooksAppPage"; active: window.selectedApp === "audiobooks" && !screenControl.sleeping; keyboardHeight: virtualKeyboard.item ? virtualKeyboard.item.visibleHeight : 0; onBack: window.selectedApp="" }
            TvArchivePage { objectName: "tvArchiveAppPage"; active: window.selectedApp === "tvarchive" && !screenControl.sleeping; keyboardHeight: virtualKeyboard.item ? virtualKeyboard.item.visibleHeight : 0; onBack: window.selectedApp="" }
            Loader { active: window.selectedApp === "recipes"; sourceComponent: Component { RecipesPage { objectName: "recipesAppPage"; swipeToExit: true; onBack: window.selectedApp=""; active: window.selectedApp === "recipes" && !screenControl.sleeping } } }
            Loader { active: home.modules.chess && window.selectedApp === "chess"; sourceComponent: Component { ExpandedApplication { compact: true; onBack: window.selectedApp=""; view: Component { ChessPage { objectName: "chessAppPage"; topInset: wide ? 0 : 64; active: !screenControl.sleeping } } } } }
            Loader { active: home.modules.notes && window.selectedApp === "notes"; sourceComponent: Component { ExpandedApplication { title: "Notes"; onBack: window.selectedApp=""; view: Component { NotesPage { objectName: "notesAppPage" } } } } }
            Loader { active: home.modules.news && window.selectedApp === "news"; sourceComponent: Component { ExpandedApplication { title: "News"; onBack: window.selectedApp=""; view: Component { NewsPage { objectName: "newsAppPage"; active: !screenControl.sleeping } } } } }

            Loader { active: home.modules.calls && window.selectedApp === "calls"; sourceComponent: Component { CallsPage { objectName: "callsAppPage"; keyboardHeight: virtualKeyboard.item ? virtualKeyboard.item.visibleHeight : 0; active: window.selectedApp === "calls" && !screenControl.sleeping; onBack: window.selectedApp="" } } }
            Loader { active: home.modules.cast; sourceComponent: Component { CastPage { objectName: "castAppPage"; active: window.selectedApp === "cast" && !screenControl.sleeping; onBack: window.selectedApp="" } } }
            Loader { active: home.modules.games && window.selectedApp === "games"; sourceComponent: Component { GamesPage { objectName: "gamesAppPage"; active: window.selectedApp === "games" && !screenControl.sleeping; onBack: window.selectedApp="" } } }
            Loader { active: home.modules.puzzles && window.selectedApp === "puzzles"; sourceComponent: Component { PuzzlesPage { objectName: "puzzlesAppPage"; active: window.selectedApp === "puzzles" && !screenControl.sleeping; showBack: true; onBack: window.selectedApp="" } } }
            Loader { active: home.modules.cards && window.selectedApp === "cards"; sourceComponent: Component { CardsPage { objectName: "cardsAppPage"; active: window.selectedApp === "cards" && !screenControl.sleeping; showBack: true; onBack: window.selectedApp="" } } }



        }
        Rectangle {
            id: mediaBar
            Layout.fillWidth: true; Layout.preferredHeight: 96
            objectName: "mediaBottomBar"
            visible: !(window.inCallView || window.inCastView) && !window.browsingTv && !window.readingRecipe && !window.playingPuzzle && !window.playingCards && (home.modules.calls || home.modules.radio || home.modules.bluetooth || home.modules.navidrome || home.modules.jellyfin || home.modules.iptv)
            readonly property bool playbackActive: home.state === "playing" || home.state === "connecting" || home.state === "paused"
            readonly property bool controlsAvailable: visible && enabled && !home.video.visible
            onControlsAvailableChanged: {
                if (!controlsAvailable) {
                    volumePopup.close()
                    sleepTimerPopup.close()
                }
            }
            color: Theme.surface; border.color: Theme.border; radius: Theme.radius
            RowLayout {
                anchors.fill: parent; anchors.margins: 16; spacing: 12
                Rectangle {
                    width: 52; height: 52; radius: 14; color: Theme.tint
                    Text { visible: home.source === "radio" && home.radioId === "radio4"; anchors.centerIn: parent; text: "4"; color: Theme.accent; font.pixelSize: 36 }
                    UiIcon { visible: home.source !== "radio" || home.radioId !== "radio4"; anchors.centerIn: parent; name: home.source === "radio" ? "radio" : home.source === "bluetooth" ? "bluetooth" : (home.source === "tvarchive" ? "tv" : home.source === "audiobooks" ? "book" : home.source === "iptv" ? "tv" : home.source === "jellyfin" ? "video" : "music"); tint: Theme.accent; width: 30; height: 30 }
                }
                ColumnLayout {
                    Layout.fillWidth: true; Layout.minimumWidth: 100; spacing: 5
                    Text { text: home.title; color: Theme.ink; font.pixelSize: 21; font.weight: Font.Medium; Layout.fillWidth: true; elide: Text.ElideRight }
                    Text {
                        text: home.state === "playing" ? (home.subtitle.length ? home.subtitle : "Playing") : (home.state === "paused" ? "Paused" : (home.state === "connecting" ? "Connecting…" : home.message))
                        color: home.state === "error" ? Theme.danger : Theme.muted; font.pixelSize: 15; Layout.fillWidth: true; elide: Text.ElideRight
                    }
                }
                UiButton { objectName: "mediaPreviousButton"; visible: window.musicQueueControls || home.source === "bluetooth" || home.source === "navidrome" || home.source === "audiobooks"; enabled: !home.calls.busy && !home.cast.busy && !home.games.busy && !home.aquarium.busy && (home.source!=="navidrome" || musicLibrary.queueCanPrevious); iconName: "previous"; description: "Previous track"; onClicked: if(window.musicQueueControls)musicLibrary.advance(-1);else home.previous() }
                UiButton {
                    objectName: "radioPlayButton"; enabled: !home.calls.busy && !home.cast.busy && !home.games.busy && !home.aquarium.busy
                    readonly property bool stopping: home.state === "playing" || home.state === "connecting"
                    implicitWidth: 128; primary: home.state === "connecting"
                    iconName: stopping ? "stop" : "play"
                    description: stopping ? "Stop playback" : "Play"
                    onClicked: if(stopping)home.stop();else if(window.musicQueueControls)musicLibrary.playQueue();else home.play()
                }
                UiButton { objectName: "mediaNextButton"; visible: window.musicQueueControls || home.source === "bluetooth" || home.source === "navidrome" || home.source === "audiobooks"; enabled: !home.calls.busy && !home.cast.busy && !home.games.busy && !home.aquarium.busy && (home.source!=="navidrome" || musicLibrary.queueCanNext); iconName: "next"; description: "Next track"; onClicked: if(window.musicQueueControls)musicLibrary.advance(1);else home.next() }
                Rectangle { width: 1; height: 36; color: Theme.border }
                UiButton {
                    objectName: "mediaSleepTimerButton"
                    implicitWidth: 80
                    iconName: "alarm"; selected: home.sleepTimerActive
                    description: selected ? "Sleep timer (active)" : "Sleep timer"
                    enabled: mediaBar.playbackActive || home.sleepTimerActive
                    onClicked: sleepTimerPopup.open()
                }
                UiButton {
                    id: volumeButton
                    objectName: "mediaVolumeButton"
                    implicitWidth: 80
                    iconName: "volume"; selected: home.muted
                    description: home.muted ? "Volume (muted)" : "Volume"
                    onClicked: volumePopup.open()
                }
            }
            Popup {
                id: volumePopup
                objectName: "mediaVolumePopup"
                x: parent.width - width - 16; y: -height - 8
                width: volumeButton.width; height: 284; padding: 12
                modal: true; dim: false; focus: true
                closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside
                background: Rectangle { color: Theme.surface; radius: Theme.radius; border.color: Theme.border }
                contentItem: Slider {
                    id: volumeSlider
                    objectName: "mediaVolumeSlider"
                    Accessible.name: "Volume"
                    orientation: Qt.Vertical
                    padding: 0
                    from: 0; to: 100; stepSize: 1; value: home.volume
                    onMoved: home.setVolume(Math.round(value))
                    background: Rectangle {
                        x: (volumeSlider.width - width) / 2
                        y: volumeSlider.handle.height / 2
                        width: 8; height: volumeSlider.height - volumeSlider.handle.height
                        radius: 4; color: Theme.raised
                        Rectangle {
                            anchors.bottom: parent.bottom
                            width: parent.width; height: volumeSlider.position * parent.height
                            radius: 4; color: Theme.accent
                        }
                    }
                    handle: Rectangle {
                        x: (volumeSlider.width - width) / 2
                        y: volumeSlider.visualPosition * (volumeSlider.height - height)
                        width: 32; height: 32; radius: 16; color: Theme.accent
                    }
                }
            }
            Popup {
                id: sleepTimerPopup
                objectName: "mediaSleepTimerPopup"
                x: parent.width - width - 16; y: -height - 8
                width: Math.min(340, parent.width - 32); padding: 16
                modal: true; dim: false; focus: true
                closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside
                property int secondsLeft: 0
                onAboutToShow: secondsLeft = home.sleepTimerRemainingSeconds()
                background: Rectangle { color: Theme.surface; radius: Theme.radius; border.color: Theme.border }
                Connections {
                    target: home
                    function onSleepTimerChanged() { sleepTimerPopup.secondsLeft = home.sleepTimerRemainingSeconds() }
                }
                Timer {
                    interval: 1000; repeat: true
                    running: sleepTimerPopup.visible && home.sleepTimerActive
                    onTriggered: sleepTimerPopup.secondsLeft = home.sleepTimerRemainingSeconds()
                }
                contentItem: ColumnLayout {
                    spacing: 10
                    Text { text: "Sleep timer"; color: Theme.ink; font.pixelSize: 21 }
                    Text {
                        text: home.sleepTimerActive
                              ? "Stops in " + Math.floor(sleepTimerPopup.secondsLeft / 60) + ":"
                                + String(sleepTimerPopup.secondsLeft % 60).padStart(2, "0")
                              : "Stop playback after"
                        color: Theme.muted; font.pixelSize: 16
                    }
                    GridLayout {
                        columns: 3; uniformCellWidths: true
                        Repeater {
                            model: [15, 30, 45, 60, 90, 120]
                            UiButton {
                                required property int modelData
                                objectName: "mediaSleepMinutes" + modelData
                                Layout.fillWidth: true
                                enabled: mediaBar.playbackActive
                                text: modelData + " min"
                                onClicked: {
                                    home.setSleepTimer(modelData * 60)
                                    sleepTimerPopup.close()
                                }
                            }
                        }
                    }
                    UiButton {
                        objectName: "mediaCancelSleepTimer"
                        visible: home.sleepTimerActive
                        Layout.fillWidth: true
                        text: "Cancel timer"
                        onClicked: {
                            home.setSleepTimer(0)
                            sleepTimerPopup.close()
                        }
                    }
                }
            }
        }
        Text { visible: !(window.inCallView || window.inCastView) && screenControl.error.length > 0; text: screenControl.error; color: Theme.danger; font.pixelSize: 15; Layout.fillWidth: true }
    }
    VideoPlayerOverlay {}
    Popup {
        objectName: "alarmPopup"
        parent: Overlay.overlay; anchors.centerIn: parent
        width: Math.min(window.width - 48, 560); padding: 28
        modal: true; closePolicy: Popup.NoAutoClose
        visible: home.alarmText.length > 0
        background: Rectangle { color: Theme.surface; radius: Theme.radius; border.color: Theme.accent }
        contentItem: ColumnLayout {
            spacing: 24
            UiIcon { name: "alarm"; tint: Theme.accent; Layout.preferredWidth: 54; Layout.preferredHeight: 54; Layout.alignment: Qt.AlignHCenter }
            Text { text: home.alarmText; textFormat: Text.PlainText; color: Theme.ink; font.pixelSize: 28; wrapMode: Text.WordWrap; horizontalAlignment: Text.AlignHCenter; Layout.fillWidth: true }
            UiButton { objectName: "dismissAlarmButton"; text: "Dismiss"; primary: true; Layout.fillWidth: true; onClicked: home.dismissAlarm() }
        }
    }
    Loader {
        id: virtualKeyboard; active: home.virtualKeyboardEnabled
        Component.onCompleted: if(active)setSource("VirtualKeyboard.qml", {hostWindow: window})
    }
    LayoutSettingsPage {
        anchors.left: parent.left; anchors.right: parent.right; anchors.top: parent.top; anchors.margins: 24
        height: Math.max(200, window.height - 48 - (virtualKeyboard.item ? virtualKeyboard.item.visibleHeight : 0))
        visible: window.selectedApp === "layout-settings"
        onBack: { Qt.inputMethod.hide(); window.selectedApp = "" }
    }
    PowerDialogs { hostWindow: window; keyboardHeight: virtualKeyboard.item ? virtualKeyboard.item.visibleHeight : 0 }
    Rectangle {
        anchors.fill: parent; z: 10000
        visible: screenControl.sleeping || screenControl.powerPending
        color: screenControl.sleeping ? "black" : Theme.background
        Text { anchors.centerIn: parent; text: screenControl.powerMessage; visible: screenControl.powerPending; color: Theme.ink; font.pixelSize: 32 }
    }
    Dialog {
        parent: Overlay.overlay; anchors.centerIn: parent; width: Math.min(620,parent.width-48)
        visible: home.markets.notification.length>0; modal: false; closePolicy: Popup.NoAutoClose; padding: 24
        background: Rectangle { color: Theme.surface; radius: Theme.radius; border.color: Theme.accent }
        contentItem: ColumnLayout {
            spacing: 18
            Text { text: "Price alert"; color: Theme.accent; font.pixelSize: 25 }
            Text { text: home.markets.notification; color: Theme.ink; font.pixelSize: 23; textFormat: Text.PlainText; wrapMode: Text.WordWrap; Layout.fillWidth: true }
            UiButton { text: "Dismiss"; Layout.fillWidth: true; onClicked: home.markets.dismiss() }
        }
    }

}
