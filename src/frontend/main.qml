// Pegasus Frontend
// Copyright (C) 2017-2018  Mátyás Mustoha
//
// This program is free software: you can redistribute it and/or modify
// it under the terms of the GNU General Public License as published by
// the Free Software Foundation, either version 3 of the License, or
// (at your option) any later version.
//
// This program is distributed in the hope that it will be useful,
// but WITHOUT ANY WARRANTY; without even the implied warranty of
// MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
// GNU General Public License for more details.
//
// You should have received a copy of the GNU General Public License
// along with this program. If not, see <http://www.gnu.org/licenses/>.


import "qrc:/qmlutils" as PegasusUtils
import QtQuick 2.8
import QtQuick.Window 2.2


Window {
    id: appWindow
    visible: true
    width: 1280
    height: 720
    title: "Pegasus"
    color: "#000"

    visibility: Internal.settings.fullscreen
                ? Window.FullScreen : Window.AutomaticVisibility

    onClosing: {
        theme.source = "";
        Internal.system.quit();
    }

    FontLoader { id: sansFont; source: "/fonts/Roboto-Regular.ttf" }
    FontLoader { id: sansBoldFont; source: "/fonts/Roboto-Bold.ttf" }
    FontLoader { id: monoFont; source: "/fonts/RobotoMono-Regular.ttf" }
    FontLoader { id: condensedFont; source: "/fonts/RobotoCondensed-Regular.ttf" }
    FontLoader { id: condensedBoldFont; source: "/fonts/RobotoCondensed-Bold.ttf" }


    // a globally avalable utility object
    QtObject {
        id: global

        readonly property real winScale: Math.min(width / 1280.0, height / 720.0)

        property QtObject fonts: QtObject {
            readonly property string sans: sansFont.name
            readonly property string sansBold: sansBoldFont.name
            readonly property string condensed: condensedFont.name
            readonly property string condensedBold: condensedBoldFont.name
            readonly property string mono: monoFont.name
        }
    }


    // legacy global objects
    QtObject {
        id: globalFonts
        readonly property string sans: global.fonts.sans
        readonly property string condensed: global.fonts.condensed
    }
    function vpx(value) {
        return global.winScale * value;
    }


    // the main content
    FocusScope {
        id: content
        anchors.fill: parent
        enabled: focus

        Loader {
            id: theme
            anchors.fill: parent

            focus: true
            enabled: focus

            readonly property url apiThemePath: Internal.settings.themes.currentQmlPath

            function getThemeFile() {
                // Pegasus X: no theme while first-start setup is open (SetupState.h):
                // it loads once setup is finished or skipped
                if (Internal.settings.setupActive)
                    return "";
                if (Internal.scanner.running)
                    return "";
                if (api.collections.count === 0)
                    return "messages/NoGamesError.qml";

                return apiThemePath;
            }
            // Pegasus X: changing themes used to build the new one right away,
            // under the open menu, while the old one was still being torn
            // down (its videos and pictures still held). Now the old theme
            // goes first, its memory is collected, and the new one is built
            // once you leave the menu.
            property bool swapPending: false
            onApiThemePathChanged: {
                source = "";
                swapPending = true;
                themeSwap.restart();
            }
            function finishSwap() {
                if (!swapPending || mainMenu.focus)
                    return;
                // Pegasus X: setup is open: it keeps the screen (no theme, and
                // the splash doesn't take the focus); the theme loads after it
                if (Internal.settings.setupActive) {
                    swapPending = false;
                    source = Qt.binding(getThemeFile);
                    return;
                }
                swapPending = false;
                gc();
                splashScreen.restoreMenu = false;
                splashScreen.focus = true;  // until the new theme is ready
                source = Qt.binding(getThemeFile);
            }
            Timer {
                id: themeSwap
                interval: 120
                onTriggered: {
                    gc();
                    theme.finishSwap();
                }
            }

            Keys.onPressed: {
                if (api.keys.isCancel(event) || api.keys.isMenu(event)) {
                    event.accepted = true;
                    mainMenu.focus = true;
                }

                if (event.key === Qt.Key_F5) {
                    event.accepted = true;

                    theme.source = "";
                    Internal.meta.clearQMLCache();
                    theme.source = Qt.binding(getThemeFile);
                }
            }

            source: getThemeFile()
            asynchronous: true
            onStatusChanged: {
                if (status == Loader.Error)
                    source = "messages/ThemeError.qml";
            }
            onLoaded: {
                console.log("Theme: loaded " + source);
                item.focus = focus;
            }
            onFocusChanged: if (item) item.focus = focus
        }

        Loader {
            id: mainMenu
            anchors.fill: parent

            source: "MenuLayer.qml"
            asynchronous: true

            onLoaded: item.focus = focus
            onFocusChanged: if (item) item.focus = focus
            enabled: focus
        }
        Connections {
            target: mainMenu.item

            function onClose() {
                theme.focus = true;
                theme.finishSwap();  // a theme picked in the menu loads now
                romRefresh.tryReload();  // games a background refresh found, if any
            }

            function onRequestShutdown() {
                powerDialog.source = "dialogs/ShutdownDialog.qml"
                powerDialog.focus = true;
            }
            function onRequestSuspend() {
                Internal.system.suspend()
            }                        
            function onRequestReboot() {
                powerDialog.source = "dialogs/RebootDialog.qml"
                powerDialog.focus = true;
            }
            function onRequestQuit() {
                theme.source = "";
                Internal.system.quit();
            }
        }
        PegasusUtils.HorizontalSwipeArea {
            id: menuSwipe

            width: vpx(40)
            height: parent.height
            anchors.right: parent.right

            onSwipeLeft: {
                if (!mainMenu.focus)
                    mainMenu.focus = true;
            }
        }
    }


    // the test environment: one game scraped (PEGASUSX_TEST_SCRAPE=<title>)
    function testScrape(testTitle) {
        for (var g = 0; g < api.allGames.count; g++) {
            var tg = api.allGames.get(g);
            if (tg.title === testTitle) {
                var coll = tg.collections.count > 0 ? tg.collections.get(0).name : "";
                console.log("[test] scraping \"" + testTitle + "\" in \"" + coll + "\": "
                            + (Internal.settings.scrapeGame(tg, coll, true) || "started"));
                return;
            }
        }
        console.log("[test] no game called \"" + testTitle + "\"");
    }
    Connections {
        target: Internal.settings
        function onLaunchBoxFinished(status) {
            if (Internal.settings.testLaunchBox() && Internal.settings.testScrapeTitle() !== "") {
                console.log("[test] LaunchBox database: " + (status.error ? status.error : "ready, " + status.games + " games"));
                if (!status.error)
                    testScrape(Internal.settings.testScrapeTitle());
            }
        }
    }

    // Pegasus X: a scrape going on (Complete my library) while you're on the
    // theme: a thin line at the bottom, then what it did for a few seconds
    Rectangle {
        id: scrapeStrip
        property var runState: ({})
        property string doneText: ""
        readonly property bool working: !!runState.running
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        height: vpx(34)
        color: "#d0000000"
        z: 50
        visible: content.focus && theme.focus && (working || doneText !== "")
        Connections {
            target: Internal.settings
            function onScraperProgress(state) {
                scrapeStrip.runState = state;
                if (state.running)
                    scrapeStrip.doneText = "";
            }
            function onScraperFinished(state) {
                scrapeStrip.runState = state;
                if ((state.total || 0) > 1) {
                    scrapeStrip.doneText = qsTr("Done: %1 filled, %2 to check in Settings > Library")
                        .arg(state.saved || 0).arg((state.notFound || 0) + (state.failed || 0)) + api.tr;
                    stripHide.restart();
                }
            }
        }
        Timer { id: stripHide; interval: 6000; onTriggered: scrapeStrip.doneText = "" }
        Row {
            anchors.verticalCenter: parent.verticalCenter
            anchors.left: parent.left
            anchors.leftMargin: vpx(20)
            spacing: vpx(16)
            Text {
                text: scrapeStrip.working ? qsTr("Completing your library") + api.tr : scrapeStrip.doneText
                color: "#eee"
                font.family: globalFonts.sans
                font.pixelSize: vpx(15)
                anchors.verticalCenter: parent.verticalCenter
            }
            Rectangle {
                visible: scrapeStrip.working
                width: vpx(220)
                height: vpx(6)
                color: "#444"
                anchors.verticalCenter: parent.verticalCenter
                Rectangle {
                    height: parent.height
                    color: "#3aa"
                    width: parent.width * ((scrapeStrip.runState.total || 0) > 0
                        ? Math.min(1, (scrapeStrip.runState.done || 0) / scrapeStrip.runState.total) : 0)
                }
            }
            Text {
                visible: scrapeStrip.working
                text: qsTr("%1 of %2").arg(scrapeStrip.runState.done || 0).arg(scrapeStrip.runState.total || 0) + api.tr
                      + (scrapeStrip.runState.current ? " · " + scrapeStrip.runState.current : "")
                color: "#ccc"
                font.family: globalFonts.sans
                font.pixelSize: vpx(15)
                anchors.verticalCenter: parent.verticalCenter
            }
        }
    }

    // Pegasus X: updates found (Pegasus X, themes): a card in the corner of the
    // theme for a few seconds, one after another; it waits while a menu or a
    // game is open, and never takes a button press
    Rectangle {
        id: updateToast
        property var queue: []
        property var shown: null
        readonly property bool canShow: content.focus && theme.focus && Qt.application.state === Qt.ApplicationActive
        function add(title, where) {
            var q = queue.slice();
            q.push({ "title": title, "where": where });
            queue = q;
            next();
        }
        function next() {
            if (shown || !canShow || queue.length === 0)
                return;
            var q = queue.slice();
            shown = q.shift();
            queue = q;
            toastHide.restart();
        }
        onCanShowChanged: next()
        Timer {
            id: toastHide
            interval: 8000
            onTriggered: { updateToast.shown = null; toastGap.restart(); }
        }
        Timer { id: toastGap; interval: 600; onTriggered: updateToast.next() }

        anchors.right: parent.right
        anchors.top: parent.top
        anchors.margins: vpx(24)
        width: Math.max(toastTitle.implicitWidth, toastWhere.implicitWidth) + vpx(70)
        height: vpx(70)
        z: 51
        color: "#e6101410"
        border.color: "#107c10"
        border.width: vpx(2)
        opacity: shown && canShow ? 1 : 0
        visible: opacity > 0
        Behavior on opacity { NumberAnimation { duration: 220 } }
        Rectangle {
            anchors.left: parent.left
            anchors.top: parent.top
            anchors.bottom: parent.bottom
            width: vpx(8)
            color: "#5dc21e"
        }
        Column {
            anchors.verticalCenter: parent.verticalCenter
            anchors.left: parent.left
            anchors.leftMargin: vpx(30)
            spacing: vpx(4)
            Text {
                id: toastTitle
                text: updateToast.shown ? updateToast.shown.title : ""
                color: "#fff"
                font.family: globalFonts.sans
                font.pixelSize: vpx(18)
                font.bold: true
            }
            Text {
                id: toastWhere
                text: updateToast.shown ? updateToast.shown.where : ""
                color: "#b2e894"
                font.family: globalFonts.sans
                font.pixelSize: vpx(15)
            }
        }
    }

    Loader {
        id: powerDialog
        anchors.fill: parent
    }
    Connections {
        target: powerDialog.item
        function onCancel() { content.focus = true; }
    }


    Loader {
        id: multifileSelector
        anchors.fill: parent
    }
    Connections {
        target: multifileSelector.item
        function onCancel() { content.focus = true; }
    }


    Loader {
        id: genericMessage
        anchors.fill: parent
    }
    Connections {
        target: genericMessage.item
        function onClose() { content.focus = true; }
    }
    // Pegasus X: the first start's folder setup
    Loader {
        id: firstRunSetup
        anchors.fill: parent
        enabled: focus
        visible: focus && status === Loader.Ready
        // (the log shows setup never leaves the screen before it's finished)
        onVisibleChanged: console.log("Setup: " + (visible ? "on screen" : "off screen"))
        onLoaded: item.focus = true
        onFocusChanged: if (item && focus) item.focus = true
    }
    Connections {
        target: firstRunSetup.item
        // setup finished or skipped: the theme loads now (the splash until it's
        // ready, then what a start shows: update check, notices)
        function onClose() {
            firstRunSetup.source = "";
            splashScreen.focus = true;
            splashScreen.hideMaybe();
        }
    }
    // Pegasus X: damaged files fixed at the start (Recovery.h): which, and how
    Loader {
        id: recoveryNotice
        anchors.fill: parent
        enabled: focus
        visible: focus && status === Loader.Ready
        onLoaded: item.focus = true
        onFocusChanged: if (item && focus) item.focus = true
    }
    Connections {
        target: recoveryNotice.item
        function onClose() {
            content.focus = true;
            recoveryNotice.source = "";
        }
        // Restore from a backup: Settings > Backup & reset, picking the file
        function onRestoreRequested() {
            recoveryNotice.source = "";
            mainMenu.focus = true;
            mainMenu.item.openScreenWith("menu/settings/BackupResetScreen.qml", { "openRestore": true });
        }
    }
    // Pegasus X: a newer build found at start: Update now / Later
    Loader {
        id: updatePrompt
        anchors.fill: parent
        enabled: focus
        visible: focus && status === Loader.Ready
        onLoaded: item.focus = true
        onFocusChanged: if (item && focus) item.focus = true
    }
    Connections {
        target: updatePrompt.item
        function onClose() {
            content.focus = true;
            updatePrompt.source = "";
        }
    }


    Connections {
        target: api
        function onEventSelectGameFile(game) {
            multifileSelector.setSource("dialogs/MultifileSelector.qml", {"game": game})
            multifileSelector.focus = true;
        }
        function onEventLaunchError(msg) {
            genericMessage.setSource("dialogs/GenericOkDialog.qml",
                { "title": qsTr("Error"), "message": msg });
            genericMessage.focus = true;
        }
    }
    // Pegasus X: the watched ROM folders are checked in the background once
    // the library is up. If lists were made again (games added or removed),
    // the library read that shows them (a splash, the theme built again) is
    // never done while the theme is in use: it waits for the return from a
    // game (Pegasus X back from the background), for the menu to be closed,
    // or for the next start (the lists are already written).
    Connections {
        id: romRefresh
        target: Internal.settings
        property bool pending: false
        property bool wasAway: false   // Pegasus X went to the background (a game, the home screen)
        function tryReload() {
            if (!pending || !theme.activeFocus || Internal.scanner.running)
                return;
            pending = false;
            console.log("ROM folders: new or removed games, the library is read again");
            Internal.settings.reloadLibrary();
        }
        function onRomFoldersRefreshed(lists) {
            if (lists <= 0)
                return;
            pending = true;  // (read later: see above)
            console.log("ROM folders: new or removed games, read when the theme is next left and returned to");
        }
    }
    Connections {
        target: Qt.application
        function onStateChanged() {
            // (only the background counts: not the notification shade, which
            // makes the app inactive while the theme is still in use)
            if (Qt.application.state === Qt.ApplicationSuspended || Qt.application.state === Qt.ApplicationHidden)
                romRefresh.wasAway = true;
            else if (Qt.application.state === Qt.ApplicationActive && romRefresh.wasAway) {
                romRefresh.wasAway = false;
                romRefreshOnReturn.restart();
            }
        }
    }
    // back from a game: once the theme has its focus again
    Timer {
        id: romRefreshOnReturn
        interval: 300
        onTriggered: romRefresh.tryReload()
    }
    // Pegasus X: the device's Home button (DeviceInfo; a press while Pegasus X
    // is already in front). Pegasus X's own screens go first:
    // - its menu (Settings, any screen or dialog in it), or a power dialog
    //   opened from it: all of it closes (nothing saved that wasn't: screens
    //   save as you confirm, an open one is just dropped), the theme gets the
    //   focus back, and homeButtonClosedMenu() for it to show its Home;
    // - the theme in front: homeButtonPressed() (its Guide);
    // - another Pegasus X screen over the theme (setup, the splash, a notice,
    //   the update prompt, the file picker, a message): left as it is, the
    //   theme behind it isn't told.
    Connections {
        target: api.device
        ignoreUnknownSignals: true
        function onHomeButtonRequested() {
            if (powerDialog.focus && mainMenu.focus) {
                powerDialog.source = "";
                content.focus = true;
            }
            if (content.focus && mainMenu.focus && mainMenu.item) {
                console.log("Home button: Pegasus X's menu closed, the theme shows its Home");
                mainMenu.item.closeAll();  // (its close: the theme gets the focus)
                if (!theme.focus)
                    theme.focus = true;
                api.device.deliverHomeButton(true);
                return;
            }
            if (content.focus && theme.focus && theme.item) {
                api.device.deliverHomeButton(false);
                return;
            }
            console.log("Home button: a Pegasus X screen is open over the theme, left as it is");
        }
    }

    // Pegasus X: "Reload all games" lands on the theme (its home screen), the
    // menu closed; other reloads from the settings give the menu back
    Connections {
        target: Internal.settings
        function onReloadAllRequested() { splashScreen.toTheme = true; }
        // Pegasus X: Backup & reset: Run setup again: the theme closes (setupActive)
        // and setup opens now; it loads again when setup is finished or skipped
        function onSetupRequested(reload) {
            if (mainMenu.item)
                mainMenu.item.closeAll();
            splashScreen.openSetup();
        }
        // a theme picked in the theme downloader: the menu closes, it loads
        function onCloseMenuRequested() {
            if (mainMenu.item)
                mainMenu.item.closeAll();
        }
        // the theme in use was updated: built again from its new files
        function onCurrentThemeUpdated() {
            theme.source = "";
            Internal.meta.clearQMLCache();
            theme.swapPending = true;
            themeSwap.restart();
        }
    }
    Connections {
        target: Internal.scanner
        function onRunningChanged() {
            // Pegasus X: setup reads the library itself (its last step): it
            // stays on screen, with its own "Reading your games"
            if (Internal.settings.setupActive)
                return;
            if (Internal.scanner.running) {
                // Pegasus X: remember if the menu was open (eg. a reload from
                // the settings), to give it back the focus afterwards
                // Pegasus X: a reload started from the menu (Reload all games,
                // leaving Library or an editor with changes) lands on the theme's
                // home screen, the menu closed
                if (!splashScreen.focus) {
                    if (mainMenu.focus)
                        splashScreen.toTheme = true;
                    splashScreen.restoreMenu = false;
                }
                splashScreen.focus = true;
            }
        }
    }


    SplashLayer {
        id: splashScreen
        focus: true
        enabled: false
        visible: focus

        readonly property bool dataLoading: Internal.scanner.running
        readonly property bool skinLoading: !Internal.settings.setupActive
            && (theme.status === Loader.Null || theme.status === Loader.Loading)

        showDataProgressText: dataLoading
        progress: Internal.scanner.progress
        stage: Internal.scanner.stage

        property bool restoreMenu: false
        property bool toTheme: false
        function openSetup() {
            firstRunSetup.source = "";
            firstRunSetup.setSource("menu/settings/FirstRunWizard.qml");
            firstRunSetup.focus = true;
        }
        // Pegasus X: setup not done: it opens at once, before any theme, sound,
        // toast or update check (they come when it's finished or skipped)
        Component.onCompleted: {
            if (Internal.settings.setupActive) {
                console.log("Setup: open (no theme until it's finished or skipped)");
                Qt.callLater(openSetup);
            }
        }

        // Pegasus X: --pegasusx-open=<screen> (testing): that menu screen,
        // once the library is read
        property bool startupScreenDone: false
        Timer {
            id: startupScreenTimer
            interval: 1500
            onTriggered: {
                if (!mainMenu.item)
                    return restart();
                mainMenu.focus = true;
                mainMenu.item.openScreen(Internal.settings.startupScreen());
            }
        }

        // Pegasus X: "Check for updates": Pegasus X and the installed themes,
        // a few seconds after the start and every 6 hours after. At the start a
        // newer Pegasus X asks (Update now / Later); otherwise, and for themes,
        // a note on the theme, once per new version (nothing downloaded by itself)
        Timer {
            id: updateCheck
            interval: 3000
            onTriggered: splashScreen.checkForUpdates()
        }
        // (not while Pegasus X is away, eg. a game running: a check due then
        // is made when it's back in front)
        Timer {
            id: updateCheckEvery
            interval: 6 * 60 * 60 * 1000
            repeat: true
            running: splashScreen.startupScreenDone && Internal.settings.checkUpdatesOnStart
            property bool due: false
            onTriggered: {
                if (Qt.application.state !== Qt.ApplicationActive) {
                    due = true;
                    return;
                }
                splashScreen.checkForUpdates();
            }
        }
        Connections {
            target: Qt.application
            function onStateChanged() {
                if (Qt.application.state === Qt.ApplicationActive && updateCheckEvery.due) {
                    updateCheckEvery.due = false;
                    splashScreen.checkForUpdates();
                }
            }
        }
        property bool firstCheck: true
        function checkForUpdates() {
            if (!Internal.settings.checkUpdatesOnStart)
                return;
            Internal.settings.updater.check();
            Internal.settings.themeStore.checkUpdates();
        }
        property int notifiedBuild: 0      // the newest build told about this session
        property var notifiedThemes: ({})  // theme name -> true, told about this session
        Connections {
            target: Internal.settings.updater
            function onChanged() {
                var u = Internal.settings.updater;
                if (u.state === "uptodate" || u.state === "error")
                    splashScreen.firstCheck = false;  // only the start's check asks
                if (u.state !== "available" || !Internal.settings.checkUpdatesOnStart)
                    return;
                var latest = (u.info || {}).latest || 0;
                if (latest <= splashScreen.notifiedBuild)
                    return;
                splashScreen.notifiedBuild = latest;
                // the start: asked right away (Update now / Later)
                if (splashScreen.firstCheck && !mainMenu.focus && !recoveryNotice.focus) {
                    splashScreen.firstCheck = false;
                    updatePrompt.setSource("menu/settings/UpdatePrompt.qml");
                    updatePrompt.focus = true;
                    return;
                }
                updateToast.add(qsTr("Pegasus X build %1 is out").arg(latest) + api.tr,
                                qsTr("Settings > Check for updates") + api.tr);
            }
        }
        Connections {
            target: Internal.settings.themeStore
            function onUpdatesChecked(names) {
                var fresh = [];
                var told = splashScreen.notifiedThemes;
                for (var i = 0; i < names.length; i++) {
                    if (!told[names[i]]) {
                        told[names[i]] = true;
                        fresh.push(names[i]);
                    }
                }
                splashScreen.notifiedThemes = told;
                if (fresh.length === 0)
                    return;
                updateToast.add(fresh.length === 1 ? qsTr("Theme update: %1").arg(fresh[0]) + api.tr
                                                   : qsTr("%1 theme updates: %2").arg(fresh.length).arg(fresh.join(", ")) + api.tr,
                                qsTr("Settings > Theme downloader > Updates") + api.tr);
            }
        }

        function hideMaybe() {
            // Pegasus X: setup is open: it keeps the screen (nothing of a
            // start's happens until it's finished or skipped)
            if (Internal.settings.setupActive) {
                if (!dataLoading)
                    Internal.scanner.reset();
                return;
            }
            if (focus && !dataLoading && !skinLoading) {
                content.focus = true;
                if (!startupScreenDone) {
                    startupScreenDone = true;
                    if (Internal.settings.startupScreen() !== "")
                        startupScreenTimer.start();
                    // Pegasus X: a newer build and theme updates looked for, if that's turned on
                    if (Internal.settings.checkUpdatesOnStart)
                        updateCheck.start();
                    // the test environment: the art each game has (PEGASUSX_TEST_DUMP)
                    var dump = [];
                    var kinds = ["boxFront", "boxBack", "boxSpine", "banner", "logo", "screenshot", "titlescreen",
                                 "background", "cartridge", "steam", "video"];
                    for (var dg = 0; dg < api.allGames.count; dg++) {
                        var dgame = api.allGames.get(dg);
                        var lines = [dgame.title];
                        for (var dk = 0; dk < kinds.length; dk++) {
                            var dl = dgame.assets[kinds[dk] + "List"] || [];
                            for (var df = 0; df < dl.length; df++)
                                lines.push("  " + kinds[dk] + ": " + String(dl[df]).replace("file:" + "//", ""));
                        }
                        if (dgame.extra && dgame.extra.box3d)
                            lines.push("  extra.box3d: " + dgame.extra.box3d);
                        dump.push(lines.join("\n"));
                    }
                    Internal.settings.testDump(dump.join("\n"));
                    // the test environment: each game's details, edits saved as the
                    // metadata editor saves them, the details again (PEGASUSX_TEST_DETAILS)
                    var details = function() {
                        var out = [];
                        for (var tg = 0; tg < api.allGames.count; tg++) {
                            var t = api.allGames.get(tg);
                            var colls = [];
                            for (var tc = 0; t.collections && tc < t.collections.count; tc++)
                                colls.push(t.collections.get(tc).name);
                            out.push(t.title + " | genre: " + (t.genreList || []).join(", ") + " | players: " + t.players
                                     + " | file: " + (t.files.count > 0 ? t.files.get(0).path : "") + " | in: " + colls.join(", ")
                                     + " | players set: " + (t.playersSet ? "yes" : "no"));
                        }
                        out.sort();
                        return out.join("\n") + "\n";
                    };
                    Internal.settings.testDetails("", details());
                    var testEdits = Internal.settings.testEdits();
                    for (var te = 0; te < testEdits.length; te++) {
                        var want = testEdits[te];
                        var found = null;
                        for (var tf = 0; tf < api.allGames.count && !found; tf++) {
                            var cand = api.allGames.get(tf);
                            if (cand.title === want.title && (!want.file || (cand.files.count > 0 && cand.files.get(0).path.indexOf(want.file) >= 0)))
                                found = cand;
                        }
                        if (!found) {
                            console.log("[test] edit: \"" + want.title + "\" not found");
                            continue;
                        }
                        var newTitle = want.changes.title || found.title;
                        var err = Internal.settings.saveGameMetadata(want.coll, found.files.get(0).path, newTitle, want.changes, found);
                        console.log("[test] edit: \"" + want.title + "\" in " + want.coll + ": " + (err === "" ? "saved" : err));
                    }
                    if (testEdits.length > 0)
                        Internal.settings.testDetails(".after-save", details());
                    // the test environment: one game scraped (PEGASUSX_TEST_SCRAPE=<title>)
                    var testTitle = Internal.settings.testScrapeTitle();
                    if (testTitle !== "" && Internal.settings.testLaunchBox()) {
                        // the LaunchBox database first; the scrape when it's read (below)
                        console.log("[test] LaunchBox database: reading in");
                        Internal.settings.launchBoxUpdate(api.collections, false);
                    }
                    else if (testTitle !== "") {
                        testScrape(testTitle);
                    }
                    // (the first start's setup opens before all this: Component.onCompleted)
                    // damaged files fixed at the start: which, and how (once)
                    if (Internal.settings.recoveryReport().length > 0 && Internal.settings.startupScreen() === "") {
                        recoveryNotice.setSource("menu/settings/RecoveryNotice.qml");
                        recoveryNotice.focus = true;
                    }
                    // the Pegasus X folder couldn't be used (SD card missing?): say so,
                    // nothing done in this session is kept there
                    else if (Internal.settings.rootMissing !== "" && Internal.settings.startupScreen() === "") {
                        genericMessage.setSource("dialogs/GenericOkDialog.qml", {
                            "title": qsTr("Pegasus X folder not found") + api.tr,
                            "message": qsTr("%1 isn't there right now (SD card not mounted?). Pegasus X is using its own storage for this session, so what you change now isn't kept in that folder. Put the card back and start Pegasus X again, or pick another folder in Settings > Pegasus X folder.")
                                .arg(Internal.settings.rootMissing) + api.tr });
                        genericMessage.focus = true;
                    }
                }
                // Reload all games: the theme, not the menu (content would
                // give the focus back to the menu, still on the settings)
                if (toTheme && mainMenu.item)
                    mainMenu.item.closeAll();
                // The theme reloads under the open menu and may take the focus
                // while doing so, leaving the menu visible but deaf to the keys
                if (restoreMenu)
                    mainMenu.forceActiveFocus();
                restoreMenu = false;
                toTheme = false;
                Internal.scanner.reset();
            }
        }

        onSkinLoadingChanged: hideMaybe()
        onDataLoadingChanged: hideMaybe()
    }
}
