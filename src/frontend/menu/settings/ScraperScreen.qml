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


import "common"
import QtQuick 2.6


// Pegasus X: Settings > Gaming > Scraper. Laid out like a classic scraper
// menu (where from, which games, which systems, accounts, content...), in
// Pegasus' style. Every change is saved right away.
FocusScope {
    id: root

    signal close

    anchors.fill: parent

    property string page: "main"   // main, systems, accounts, content, miximage, other, running, log
    // Pegasus X: setup's Log ins step: only the ScreenScraper login (the
    // Accounts page without LaunchboxDB); B leaves, Start doesn't scrape
    property bool loginOnly: false
    property var logLines: []
    property var s: Internal.settings.scraperSettings()
    property string message: ""
    property var accounts: ({})    // what the last check said
    property bool checking: false

    function set(key, value) {
        Internal.settings.setScraperSetting(key, value);
        var next = Object.assign({}, s);
        next[key] = value;
        keepPosition(function() { s = next; });
        if (key === "ssUser" || key === "ssPassword" || key === "ssUse")
            checkAccounts();
    }
    function checkAccounts() {
        checking = true;
        Internal.settings.checkScraperAccounts();
    }
    // Pegasus X: Find solid-colour art (Other settings > Pictures): the
    // scraped art looked through, the placeholder pictures listed with a
    // count, deleted only after you say so
    property string solidState: ""        // "", "scanning", "found"
    property var solidFound: []
    property var solidProgress: ({ "done": 0, "total": 0 })
    function solidSize(bytes) {
        return bytes >= 1048576 ? (bytes / 1048576).toFixed(1) + " MB" : (bytes / 1024).toFixed(1) + " KB";
    }
    function startSolidScan() {
        var error = Internal.settings.scanSolidArt();
        if (error !== "") {
            message = error;
            return;
        }
        solidFound = [];
        solidProgress = { "done": 0, "total": 0 };
        solidState = "scanning";
        message = "";
    }
    Connections {
        target: Internal.settings
        function onSolidArtProgress(done, total) {
            root.solidProgress = { "done": done, "total": total };
        }
        function onSolidArtScanned(found) {
            root.solidFound = found;
            root.solidState = "found";
            if (root.page === "solidart")
                root.message = found.length > 0
                    ? qsTr("%1 solid-colour pictures found. Nothing is deleted until you say so.").arg(found.length) + api.tr
                    : qsTr("No solid-colour pictures among the scraped art.") + api.tr;
        }
    }

    Connections {
        target: Internal.settings
        function onScraperAccountsChecked(result) {
            root.checking = false;
            root.keepPosition(function() { root.accounts = result; });
        }
    }
    Component.onCompleted: {
        checkAccounts();
        if (loginOnly) {
            openPage("accounts");
            return;
        }
        // still scraping from before: its progress
        var st = Internal.settings.scraperState();
        if (st.running) {
            run = st;
            page = "running";
        }
    }

    // -- Scraping ------------------------------------------------------------------

    property var run: ({})         // the scraper's last state
    property var results: []       // the last games: { title, result, ok }
    Connections {
        target: Internal.settings
        function onScraperProgress(state) {
            // a game finished: on top of the list
            if (state.title && (state.done || 0) > (root.run.done || 0)) {
                var next = [ { "title": state.title, "result": state.result, "ok": state.ok } ].concat(root.results);
                root.results = next.slice(0, 8);
            }
            root.run = state;
        }
        function onScraperFinished(state) {
            root.run = state;
            root.message = state.stopReason
                ? state.stopReason + " · " + qsTr("%1 saved").arg(state.saved) + api.tr
                : state.esrbOnly
                ? qsTr("ESRB descriptors: %1 saved, %2 with nothing to write, %3 left for next time.").arg(state.saved).arg(state.notFound).arg(state.failed) + api.tr
                : qsTr("Done: %1 saved, %2 not found, %3 failed.").arg(state.saved).arg(state.notFound).arg(state.failed) + api.tr;
            // the ESRB descriptors step after the games: its own counts
            if (!state.esrbOnly && (state.esrbTotal || 0) > 0)
                root.message += " · " + qsTr("ESRB descriptors: %1 saved, %2 left").arg(state.esrbSaved || 0).arg(state.esrbLeft || 0) + api.tr;
            if (state.esrbMessage)
                root.message += " · " + state.esrbMessage;
        }
    }

    function keepPosition(change) {
        var index = list.currentIndex;
        var y = list.contentY;
        change();
        list.currentIndex = index;
        list.contentY = y;
    }

    // -- What each page lists ----------------------------------------------------

    readonly property var sourceChoices: [
        { "v": "screenscraper", "t": "ScreenScraper" },
        { "v": "launchbox", "t": "LaunchboxDB" },
    ]
    property var lb: Internal.settings.launchBoxStatus()   // the LaunchBox database
    property var lbPlatforms: []   // Extra systems for Android: every LaunchBox platform (Settings.launchBoxPlatforms)
    Connections {
        target: Internal.settings
        function onLaunchBoxProgress(status) { root.lb = status; }
        function onLaunchBoxFinished(status) {
            root.keepPosition(function() {
                root.lb = status;
                if (root.page === "android")
                    root.lbPlatforms = Internal.settings.launchBoxPlatforms();
            });
            root.message = status.error ? qsTr("LaunchboxDB: %1").arg(status.error) + api.tr
                                        : qsTr("LaunchboxDB ready: %1 games on %2 platforms").arg(status.games).arg(Object.keys(status.platforms || {}).length) + api.tr;
        }
    }
    readonly property string lbSummary: {
        var l = lb || {};
        if (l.working)
            return (l.stage === "downloading" ? qsTr("Downloading... %1%") : qsTr("Reading... %1%")).arg(l.progress || 0) + api.tr;
        if (l.present)
            return qsTr("%1 games on %2 platforms · %3").arg(l.games || 0).arg(Object.keys(l.platforms || {}).length)
                .arg(String(l.date || "").slice(0, 10)) + api.tr;
        return qsTr("not downloaded") + api.tr;
    }
    readonly property var gamesChoices: [
        { "v": "all", "t": qsTr("All games") + api.tr },
        { "v": "favorites", "t": qsTr("Favorite games") + api.tr },
        { "v": "nometadata", "t": qsTr("No metadata") + api.tr },
        { "v": "noimage", "t": qsTr("No game image") + api.tr },
        { "v": "novideo", "t": qsTr("No game video") + api.tr },
        { "v": "missing", "t": qsTr("Missing anything") + api.tr },
    ]
    readonly property var regionChoices: [
        { "v": "us", "t": "USA" }, { "v": "eu", "t": qsTr("Europe") + api.tr },
        { "v": "wor", "t": qsTr("World") + api.tr }, { "v": "jp", "t": qsTr("Japan") + api.tr },
        { "v": "uk", "t": "UK" }, { "v": "fr", "t": qsTr("France") + api.tr },
        { "v": "de", "t": qsTr("Germany") + api.tr }, { "v": "sp", "t": qsTr("Spain") + api.tr },
        { "v": "it", "t": qsTr("Italy") + api.tr }, { "v": "br", "t": qsTr("Brazil") + api.tr },
        { "v": "kr", "t": qsTr("Korea") + api.tr }, { "v": "au", "t": qsTr("Australia") + api.tr },
    ]
    readonly property var languageChoices: [
        { "v": "en", "t": "English" }, { "v": "es", "t": "Español" }, { "v": "fr", "t": "Français" },
        { "v": "de", "t": "Deutsch" }, { "v": "it", "t": "Italiano" }, { "v": "pt", "t": "Português" },
        { "v": "nl", "t": "Nederlands" }, { "v": "sv", "t": "Svenska" }, { "v": "pl", "t": "Polski" },
        { "v": "ru", "t": "Русский" }, { "v": "ja", "t": "日本語" }, { "v": "ko", "t": "한국어" },
        { "v": "zh", "t": "中文" },
    ]
    readonly property var sizeChoices: [
        { "v": "small", "t": qsTr("Small") + api.tr },
        { "v": "medium", "t": qsTr("Medium") + api.tr },
        { "v": "large", "t": qsTr("Large") + api.tr },
    ]
    readonly property var fitChoices: [
        { "v": "contain", "t": qsTr("Contain") + api.tr },
        { "v": "crop", "t": qsTr("Crop") + api.tr },
        { "v": "stretch", "t": qsTr("Stretch") + api.tr },
    ]

    // -- How to get each login (a popup from Account settings) -------------------
    readonly property var helpTexts: ({
        "ss": {
            "title": qsTr("ScreenScraper account") + api.tr,
            "steps": [
                qsTr("On screenscraper.fr, tap \"Inscription\" (sign up) at the top. Pick a username and password and enter your email.") + api.tr,
                qsTr("Open the email ScreenScraper sends and confirm your account.") + api.tr,
                qsTr("Enter the same username and password here, and leave \"Use this account\" on.") + api.tr,
                qsTr("Free accounts get a set number of games a day; supporting ScreenScraper raises it. The Status row shows how many are left today.") + api.tr,
            ],
            "site": "screenscraper.fr"
        },
    })
    readonly property var contentToggles: [
        ["getNames", qsTr("Game names") + api.tr],
        ["getRatings", qsTr("Ratings") + api.tr],
        ["getDetails", qsTr("Other metadata") + api.tr],
        ["getVideos", qsTr("Videos") + api.tr],
        ["getScreenshots", qsTr("Screenshot images") + api.tr],
        ["getTitlescreens", qsTr("Title screen images") + api.tr],
        ["getCovers", qsTr("Box cover images") + api.tr],
        ["getBackcovers", qsTr("Box back cover images") + api.tr],
        ["getBox3d", qsTr("3D box images") + api.tr],
        ["getPhysical", qsTr("Physical media images") + api.tr],
        ["getFanart", qsTr("Fan art images") + api.tr],
        ["getLogos", qsTr("Logos (marquees)") + api.tr],
        ["getBanners", qsTr("Banner images") + api.tr],
        ["getSpines", qsTr("Box spine images") + api.tr],
        ["getManuals", qsTr("Game manuals") + api.tr],
    ]

    function labelOf(choices, value) {
        for (var i = 0; i < choices.length; i++) {
            if (choices[i].v === value)
                return choices[i].t;
        }
        return String(value);
    }

    // every collection, A to Z
    readonly property var collectionNames: {
        var out = [];
        for (var i = 0; i < api.collections.count; i++)
            out.push(api.collections.get(i).name);
        out.sort(function(a, b) { return a.toLowerCase() < b.toLowerCase() ? -1 : 1; });
        return out;
    }
    function isPicked(name) {
        return (s.systems || []).indexOf(name) >= 0;
    }
    function togglePicked(name) {
        var list_in = (s.systems || []).slice();
        var at = list_in.indexOf(name);
        if (at >= 0)
            list_in.splice(at, 1);
        else
            list_in.push(name);
        set("systems", list_in);
    }

    // which games the filter takes, in the systems picked
    function wanted(g) {
        var a = g.assets;
        var noDetails = !g.description && !g.summary && !g.developer;
        var noImage = a.boxFrontList.length === 0 && a.screenshotList.length === 0;
        var noVideo = a.videoList.length === 0;
        // (no x-esrb is a gap too, with Details on: as the scraper counts it)
        var esrb = g.extra ? g.extra["esrb"] : undefined;
        var noEsrb = s.getDetails !== false && (!esrb || String(esrb).trim() === "");
        switch (s.games) {
            case "favorites": return g.favorite;
            case "nometadata": return noDetails;
            case "noimage": return noImage;
            case "novideo": return noVideo;
            case "missing": return noDetails || noImage || noVideo || a.logoList.length === 0 || noEsrb;
        }
        return true;
    }
    readonly property int gameCount: {
        var n = 0;
        var picked = s.systems || [];
        for (var i = 0; i < api.collections.count; i++) {
            var c = api.collections.get(i);
            if (picked.indexOf(c.name) < 0)
                continue;
            for (var j = 0; j < c.games.count; j++) {
                if (wanted(c.games.get(j)))
                    n++;
            }
        }
        return n;
    }

    function startScraper() {
        if ((s.systems || []).length === 0) {
            message = qsTr("Pick the systems to scrape first.") + api.tr;
            return;
        }
        var error = Internal.settings.startScraper(api.collections);
        if (error !== "") {
            message = error;
            return;
        }
        results = [];
        run = Internal.settings.scraperState();
        message = "";
        page = "running";
        list.currentIndex = 0;
    }

    // Pegasus X: the ESRB descriptors step alone (Content settings): the picked
    // systems' games with an ESRB letter and no descriptors line (Overwrite:
    // every one with a letter), as Settings.startEsrbDescriptors takes them
    function esrbText(v) {
        return v === undefined || v === null ? "" : String(v).trim();
    }
    // the games remembered as "nothing found" (skipped unless Retry / Overwrite)
    readonly property var esrbRemembered: {
        var out = {};
        if (page !== "content" || !s.getEsrbDescriptors)
            return out;
        var paths = Internal.settings.esrbNothingPaths();
        for (var i = 0; i < paths.length; i++)
            out[paths[i]] = true;
        return out;
    }
    readonly property int esrbGameCount: esrbCounts.ask
    readonly property int esrbSkipCount: esrbCounts.skip
    readonly property var esrbCounts: {
        if (page !== "content" || !s.getEsrbDescriptors)
            return { "ask": 0, "skip": 0 };
        var n = 0, skip = 0;
        var retry = s.overwrite || s.esrbRetryNothing;
        var picked = s.systems || [];
        for (var i = 0; i < api.collections.count; i++) {
            var c = api.collections.get(i);
            if (picked.indexOf(c.name) < 0)
                continue;
            for (var j = 0; j < c.games.count; j++) {
                var g = c.games.get(j);
                var x = g.extra || ({});
                if (esrbText(x["esrb"]) === "" || (!s.overwrite && esrbText(x["esrb-descriptors"]) !== ""))
                    continue;
                var path = g.files.count > 0 ? g.files.get(0).path : "";
                if (!retry && esrbRemembered[path])
                    skip++;
                else
                    n++;
            }
        }
        return { "ask": n, "skip": skip };
    }
    // 10 games a request, 2.2 s apart at least (the server takes 30 a minute)
    function esrbMinutes(games) {
        return Math.max(1, Math.ceil(Math.ceil(games / 10) * 2.2 / 60));
    }
    function startEsrb() {
        if ((s.systems || []).length === 0) {
            message = qsTr("Pick the systems to scrape first.") + api.tr;
            return;
        }
        var error = Internal.settings.startEsrbDescriptors(api.collections);
        if (error !== "") {
            message = error;
            return;
        }
        results = [];
        run = Internal.settings.scraperState();
        message = "";
        page = "running";
        list.currentIndex = 0;
    }

    function startGenerator() {
        if ((s.systems || []).length === 0) {
            message = qsTr("Pick the systems on the Scraper page first.") + api.tr;
            return;
        }
        var error = Internal.settings.startMiximageGenerator(api.collections);
        if (error !== "") {
            message = error;
            return;
        }
        results = [];
        run = Internal.settings.scraperState();
        message = "";
        page = "running";
        list.currentIndex = 0;
    }

    // Pegasus X: what the running page's rows need from `run` and `results`,
    // as values that only notify when they change
    readonly property bool runRunning: !!run.running
    readonly property bool runHasPreview: !!(run.preview && run.preview.title)
    readonly property int resultCount: results.length
    // a running-page row as it is now (the others as they are)
    function liveRow(r) {
        if (!r.live)
            return r;
        if (r.live === "progress") {
            var total = run.total || 0;
            return { "kind": "progress", "text": run.running
                ? qsTr("%1 of %2").arg(run.done || 0).arg(total) + api.tr
                : qsTr("Finished · %1 of %2").arg(run.done || 0).arg(total) + api.tr,
                "value": run.running && run.current ? run.current : "" };
        }
        if (r.live === "counts")
            return { "kind": "info", "text": r.text,
                     "value": (run.saved || 0) + " · " + (run.notFound || 0) + " · " + (run.failed || 0) };
        if (r.live === "preview")
            return { "kind": "preview", "text": "", "preview": run.preview || ({}), "result": run.result || "", "ok": run.ok };
        if (r.live === "result") {
            var g = results[r.slot] || ({});
            return { "kind": "info", "text": g.title || "", "value": g.result || "", "ok": g.ok };
        }
        return r;
    }

    readonly property var rows: {
        var out = [];
        var i;
        var onOff = function(b) { return b ? qsTr("On") + api.tr : qsTr("Off") + api.tr; };
        if (page === "main") {
            out.push({ "kind": "choice", "key": "source", "text": qsTr("Scrape from") + api.tr, "choices": sourceChoices });
            out.push({ "kind": "choice", "key": "games", "text": qsTr("Scrape these games") + api.tr, "choices": gamesChoices });
            out.push({ "kind": "page", "to": "systems", "text": qsTr("Scrape these systems") + api.tr,
                       "value": qsTr("%1 selected").arg((s.systems || []).length) + api.tr });
            out.push({ "kind": "page", "to": "accounts", "text": qsTr("Account settings") + api.tr,
                       "value": checking ? qsTr("checking...") + api.tr : "" });
            out.push({ "kind": "page", "to": "content", "text": qsTr("Content settings") + api.tr, "value": "" });
            out.push({ "kind": "page", "to": "miximage", "text": qsTr("Miximage settings") + api.tr, "value": "" });
            out.push({ "kind": "page", "to": "other", "text": qsTr("Other settings") + api.tr, "value": "" });
            out.push({ "kind": "page", "to": "log", "text": qsTr("Log") + api.tr,
                       "value": qsTr("what the scraper did") + api.tr });
            out.push({ "kind": "start", "text": (s.systems || []).length > 0
                ? qsTr("Start · %1 games").arg(gameCount) + api.tr : qsTr("Start") + api.tr });
            return out;
        }
        if (page === "systems") {
            out.push({ "kind": "all", "text": qsTr("Select all") + api.tr, "value": "" });
            out.push({ "kind": "none", "text": qsTr("Select none") + api.tr, "value": "" });
            out.push({ "kind": "section", "text": qsTr("Systems") + api.tr });
            for (i = 0; i < collectionNames.length; i++)
                out.push({ "kind": "system", "text": collectionNames[i], "check": isPicked(collectionNames[i]) });
            return out;
        }
        if (page === "accounts" && loginOnly) {
            out = out.concat(ssRows());
            return out;
        }
        if (page === "accounts") {
            out.push({ "kind": "section", "text": "LaunchboxDB" });
            out.push({ "kind": "info", "text": qsTr("Status") + api.tr, "value": lbSummary, "ok": !!(lb && lb.present) });
            out.push({ "kind": "lbupdate", "text": (lb && lb.working) ? qsTr("Stop") + api.tr
                       : (lb && lb.present) ? qsTr("Update the database") + api.tr : qsTr("Download the database") + api.tr,
                       "value": (lb && lb.working) ? "" : qsTr("over 100 MB, once") + api.tr });
            out.push({ "kind": "toggle", "key": "launchboxFill", "text": qsTr("Fill in what the main source doesn't have") + api.tr });
            out.push({ "kind": "page", "to": "android", "text": qsTr("Extra systems for Android") + api.tr,
                       "value": (s.androidExtra || []).length > 0 ? qsTr("%1 ticked").arg((s.androidExtra || []).length) + api.tr : "" });
            out = out.concat(ssRows());
            return out;
        }
        // Pegasus X: the LaunchBox systems your Android collections are also
        // compared with (a native port's console or PC original), each saved
        // as a list of a few MB
        if (page === "android") {
            out.push({ "kind": "info", "text": qsTr("Android games are compared with your other systems' LaunchboxDB lists, and with the ones ticked here (each one saved, a few MB). About as close on two systems: Needs your check.") + api.tr, "value": "" });
            out.push({ "kind": "info", "text": qsTr("Status") + api.tr, "value": lbSummary, "ok": !!(lb && lb.present) });
            if (lbPlatforms.length === 0) {
                out.push({ "kind": "info", "text": qsTr("Download the database first (Account settings).") + api.tr, "value": "" });
                return out;
            }
            var ticked = s.androidExtra || [];
            var unsaved = 0;
            for (i = 0; i < lbPlatforms.length; i++) {
                if (ticked.indexOf(lbPlatforms[i].name) >= 0 && !lbPlatforms[i].saved)
                    unsaved++;
            }
            out.push({ "kind": "lbextra", "text": (lb && lb.working) ? qsTr("Stop") + api.tr : qsTr("Save the ticked systems now") + api.tr,
                       "value": (lb && lb.working) ? "" : (unsaved > 0 ? qsTr("%1 to save").arg(unsaved) + api.tr : qsTr("all saved") + api.tr) });
            out.push({ "kind": "section", "text": qsTr("LaunchboxDB systems") + api.tr });
            for (i = 0; i < lbPlatforms.length; i++) {
                var lp = lbPlatforms[i];
                var on = ticked.indexOf(lp.name) >= 0;
                // (a saved list takes about 1.7 KB a game: an estimate)
                var mb = Math.max(1, Math.round(lp.games * 1.7 / 1024));
                out.push({ "kind": "lbplatform", "text": lp.name, "check": on,
                           "value": qsTr("%1 games · about %2 MB").arg(lp.games).arg(mb) + api.tr
                                    + (lp.saved ? qsTr(" · saved") + api.tr : "") + "   " + (on ? "☑" : "☐") });
            }
            return out;
        }
        if (page === "content") {
            for (i = 0; i < contentToggles.length; i++)
                out.push({ "kind": "toggle", "key": contentToggles[i][0], "text": contentToggles[i][1] });
            // Pegasus X: ESRB content descriptors (IGDB, through the Pegasus X server)
            out.push({ "kind": "section", "text": qsTr("ESRB descriptors") + api.tr });
            out.push({ "kind": "toggle", "key": "getEsrbDescriptors", "text": qsTr("ESRB descriptors (after scraping)") + api.tr });
            if (s.getEsrbDescriptors)
                out.push({ "kind": "toggle", "key": "esrbRetryNothing", "text": qsTr("Retry games with nothing found") + api.tr });
            out.push({ "kind": "text", "key": "esrbServer", "text": qsTr("Server address") + api.tr,
                       "value": esrbText(s.esrbServer) !== "" ? esrbText(s.esrbServer) : qsTr("the Pegasus X server") + api.tr });
            if (s.getEsrbDescriptors)
                out.push({ "kind": "esrbrun", "text": qsTr("Get ESRB descriptors now · %1 games").arg(esrbGameCount) + api.tr
                               + (esrbSkipCount > 0 ? " · " + qsTr("%1 skipped (nothing found before)").arg(esrbSkipCount) + api.tr : ""),
                           "value": esrbGameCount > 0 ? qsTr("about %1 min").arg(esrbMinutes(esrbGameCount)) + api.tr : "" });
            out.push({ "kind": "info", "text": qsTr("For games that have an ESRB letter: what the rating is for (Blood and Gore, Strong Language...), from IGDB. Nothing else changes. No login.") + api.tr, "value": "" });
            return out;
        }
        if (page === "miximage") {
            out.push({ "kind": "toggle", "key": "getMiximages", "text": qsTr("Generate miximages when scraping") + api.tr });
            out.push({ "kind": "toggle", "key": "mixOverwrite", "text": qsTr("Overwrite miximages (scraper/offline generator)") + api.tr });
            out.push({ "kind": "offline", "text": qsTr("Offline generator") + api.tr,
                       "value": qsTr("%1 systems").arg((s.systems || []).length) + api.tr });
            out.push({ "kind": "section", "text": qsTr("Layout") + api.tr });
            out.push({ "kind": "choice", "key": "mixResolution", "text": qsTr("Miximage resolution") + api.tr, "choices": [
                { "v": "1280x960", "t": "1280×960" }, { "v": "1920x1440", "t": "1920×1440" }, { "v": "640x480", "t": "640×480" } ] });
            out.push({ "kind": "choice", "key": "mixFormat", "text": qsTr("Miximage file format") + api.tr, "choices": [
                { "v": "png", "t": "PNG" }, { "v": "webp", "t": qsTr("WEBP (PNG where not supported)") + api.tr } ] });
            out.push({ "kind": "choice", "key": "mixHorizontalFit", "text": qsTr("Horizontal screenshot fit") + api.tr, "choices": fitChoices });
            out.push({ "kind": "choice", "key": "mixVerticalFit", "text": qsTr("Vertical screenshot fit") + api.tr, "choices": fitChoices });
            out.push({ "kind": "choice", "key": "mixThreshold", "text": qsTr("Screenshot aspect ratio threshold") + api.tr, "choices": [
                { "v": "high", "t": qsTr("High") + api.tr }, { "v": "low", "t": qsTr("Low") + api.tr } ] });
            out.push({ "kind": "choice", "key": "mixBlankColor", "text": qsTr("Blank areas fill color") + api.tr, "choices": [
                { "v": "black", "t": qsTr("Black") + api.tr }, { "v": "frame", "t": qsTr("Frame") + api.tr } ] });
            out.push({ "kind": "choice", "key": "mixScaling", "text": qsTr("Screenshot scaling method") + api.tr, "choices": [
                { "v": "sharp", "t": qsTr("Sharp") + api.tr }, { "v": "smooth", "t": qsTr("Smooth") + api.tr } ] });
            out.push({ "kind": "choice", "key": "mixBoxSize", "text": qsTr("Box size") + api.tr, "choices": sizeChoices });
            out.push({ "kind": "choice", "key": "mixPhysicalSize", "text": qsTr("Physical media size") + api.tr, "choices": sizeChoices });
            out.push({ "kind": "toggle", "key": "mixRemoveLetterboxes", "text": qsTr("Remove letterboxes from screenshots") + api.tr });
            out.push({ "kind": "toggle", "key": "mixRemovePillarboxes", "text": qsTr("Remove pillarboxes from screenshots") + api.tr });
            out.push({ "kind": "toggle", "key": "mixRotateBoxes", "text": qsTr("Rotate horizontally oriented boxes") + api.tr });
            out.push({ "kind": "toggle", "key": "mixIncludeMarquee", "text": qsTr("Include marquee image") + api.tr });
            out.push({ "kind": "toggle", "key": "mixIncludeBox", "text": qsTr("Include box image") + api.tr });
            out.push({ "kind": "toggle", "key": "mixCoverFallback", "text": qsTr("Use cover image if 3D box is missing") + api.tr });
            out.push({ "kind": "toggle", "key": "mixIncludePhysical", "text": qsTr("Include physical media image") + api.tr });
            out.push({ "kind": "info", "text": qsTr("The offline generator makes miximages for the systems picked on the Scraper page from the art the games already have, without going online.") + api.tr, "value": "" });
            return out;
        }
        if (page === "log") {
            if (logLines.length === 0)
                out.push({ "kind": "info", "text": qsTr("Nothing yet: scrape a game first.") + api.tr, "value": "" });
            for (i = logLines.length - 1; i >= 0; i--)
                out.push({ "kind": "info", "text": logLines[i], "value": "" });
            return out;
        }
        if (page === "running") {
            // Pegasus X: the rows that change while scraping are filled in
            // by liveRow(), so a progress update doesn't rebuild the list
            // (only these three, which change rarely, do)
            out.push({ "kind": "progress", "live": "progress", "text": "" });
            out.push({ "kind": "info", "live": "counts", "text": qsTr("Saved · not found · failed") + api.tr, "value": "" });
            // the last game: its picture and what was found
            if (runHasPreview)
                out.push({ "kind": "preview", "live": "preview", "text": "" });
            out.push({ "kind": "section", "text": qsTr("Last games") + api.tr });
            for (i = 0; i < resultCount; i++)
                out.push({ "kind": "info", "live": "result", "slot": i, "text": "" });
            if (resultCount === 0)
                out.push({ "kind": "info", "text": qsTr("Starting...") + api.tr, "value": "" });
            out.push({ "kind": runRunning ? "stop" : "done", "text": runRunning ? qsTr("Stop") + api.tr : qsTr("Back to the scraper") + api.tr });
            return out;
        }
        if (page === "other") {
            out.push({ "kind": "choice", "key": "region", "text": qsTr("Region") + api.tr, "choices": regionChoices });
            out.push({ "kind": "choice", "key": "language", "text": qsTr("Preferred language") + api.tr, "choices": languageChoices });
            out.push({ "kind": "number", "key": "retries", "text": qsTr("Automatic retries on error") + api.tr, "min": 0, "max": 10, "step": 1, "suffix": "" });
            out.push({ "kind": "number", "key": "retryDelay", "text": qsTr("Retry attempt timer") + api.tr, "min": 1, "max": 30, "step": 1, "suffix": "s" });
            out.push({ "kind": "number", "key": "hashMaxMiB", "text": qsTr("Hash searches max file size") + api.tr, "min": 0, "max": 2000, "step": 50, "suffix": " MiB" });
            out.push({ "kind": "toggle", "key": "overwrite", "text": qsTr("Overwrite files and data") + api.tr });
            out.push({ "kind": "toggle", "key": "useHashes", "text": qsTr("Search using file hashes") + api.tr });
            out.push({ "kind": "toggle", "key": "useMetadataNames", "text": qsTr("Search using metadata names") + api.tr });
            out.push({ "kind": "toggle", "key": "useHasheous", "text": qsTr("Identify games by checksum (Hasheous, free)") + api.tr });
            out.push({ "kind": "toggle", "key": "useLibretro", "text": qsTr("Free boxes and screenshots (libretro)") + api.tr });
            out.push({ "kind": "number", "key": "minMatch", "text": qsTr("How sure a name match must be") + api.tr, "min": 0, "max": 100, "step": 5, "suffix": "%" });
            out.push({ "kind": "toggle", "key": "interactive", "text": qsTr("Interactive mode (pick each match)") + api.tr });
            out.push({ "kind": "toggle", "key": "autoAcceptSingle", "text": qsTr("Auto-accept a single match") + api.tr });
            out.push({ "kind": "section", "text": qsTr("Pictures") + api.tr });
            out.push({ "kind": "choice", "key": "imageMaxSize", "text": qsTr("Biggest picture size") + api.tr, "choices": [
                { "v": "2560", "t": qsTr("2560×1440") + api.tr },
                { "v": "1920", "t": "1920×1080" },
                { "v": "1280", "t": "1280×720" },
                { "v": "640", "t": qsTr("640×480 (smallest files)") + api.tr },
                { "v": "original", "t": qsTr("Original (as downloaded)") + api.tr },
            ] });
            out.push({ "kind": "choice", "key": "fanartFit", "text": qsTr("Fan art shape") + api.tr, "choices": [
                { "v": "original", "t": qsTr("As downloaded") + api.tr },
                { "v": "16:9", "t": qsTr("Cropped to 16:9 (sides cut)") + api.tr },
                { "v": "stretch", "t": qsTr("Stretched to 16:9 (nothing cut)") + api.tr },
            ] });
            out.push({ "kind": "choice", "key": "trimBorders", "text": qsTr("Trim empty borders") + api.tr, "choices": [
                { "v": "off", "t": qsTr("Off") + api.tr },
                { "v": "logos", "t": qsTr("Logos only") + api.tr },
                { "v": "all", "t": qsTr("All pictures") + api.tr },
            ] });
            out.push({ "kind": "info", "text": qsTr("Logos are kept at 1000×600 at most. Smaller pictures load faster in themes.") + api.tr, "value": "" });
            out.push({ "kind": "page", "to": "solidart", "text": qsTr("Find solid-colour art") + api.tr,
                       "value": qsTr("placeholders scraped before") + api.tr });
            out.push({ "kind": "info", "text": qsTr("Pictures that are one solid colour (or empty) are never saved now: the next source's is tried. This finds the ones scraped before.") + api.tr, "value": "" });
            return out;
        }
        if (page === "solidart") {
            if (solidState === "scanning") {
                out.push({ "kind": "info", "text": solidProgress.total > 0
                    ? qsTr("Looking... %1 of %2 pictures").arg(solidProgress.done).arg(solidProgress.total) + api.tr
                    : qsTr("Looking...") + api.tr, "value": "" });
                return out;
            }
            out.push({ "kind": "solidscan", "text": solidState === "found" ? qsTr("Look again") + api.tr : qsTr("Look through the scraped art") + api.tr,
                       "value": "" });
            if (solidState === "found" && solidFound.length > 0) {
                out.push({ "kind": "soliddelete", "text": qsTr("Delete these %1 pictures...").arg(solidFound.length) + api.tr, "value": "" });
                out.push({ "kind": "section", "text": qsTr("%1 solid-colour pictures").arg(solidFound.length) + api.tr });
                for (i = 0; i < solidFound.length; i++) {
                    var f = solidFound[i];
                    out.push({ "kind": "solidfile", "text": f.rel,
                               "value": (f.colour === "transparent" ? qsTr("transparent") + api.tr : (f.colour || f.why)) + " · " + solidSize(f.bytes) });
                }
            }
            else if (solidState === "found") {
                out.push({ "kind": "info", "text": qsTr("None found.") + api.tr, "value": "" });
            }
            out.push({ "kind": "info", "text": qsTr("Only Pegasus X's scraped art is looked through: %1").arg(Internal.settings.dataDir) + api.tr, "value": "" });
            return out;
        }
        return out;
    }

    function valueText(row) {
        if (row.kind === "choice") return labelOf(row.choices, s[row.key]);
        if (row.kind === "toggle") return s[row.key] ? qsTr("On") + api.tr : qsTr("Off") + api.tr;
        if (row.kind === "number") return String(s[row.key]) + row.suffix;
        if (row.kind === "system") return row.check ? "☑" : "☐";
        return row.value || "";
    }
    readonly property var pageTitles: ({
        "main": qsTr("Scraper"), "systems": qsTr("Scraper > Systems"),
        "accounts": qsTr("Scraper > Accounts"), "content": qsTr("Scraper > Content"),
        "miximage": qsTr("Scraper > Miximages"), "other": qsTr("Scraper > Other settings"),
        "running": qsTr("Scraper > Scraping"), "log": qsTr("Scraper > Log"),
        "android": qsTr("Scraper > Accounts > Extra systems for Android"),
        "solidart": qsTr("Scraper > Other settings > Find solid-colour art"),
    })

    // -- Doing things ------------------------------------------------------------

    function openPage(to) {
        if (to === "log")
            logLines = Internal.settings.scraperLog();
        if (to === "android")
            lbPlatforms = Internal.settings.launchBoxPlatforms();
        page = to;
        message = "";
        list.currentIndex = 0;
        list.positionViewAtBeginning();
        if (!list.selectable(0))
            list.currentIndex = 1;
    }
    // the ScreenScraper login (Accounts; all of setup's Scraper log in)
    function ssRows() {
        var out = [];
        out.push({ "kind": "section", "text": "ScreenScraper" });
        out.push({ "kind": "text", "key": "ssUser", "text": qsTr("Username") + api.tr,
                   "value": s.ssUser !== "" ? s.ssUser : qsTr("not set") + api.tr, "muted": s.ssUser === "" });
        out.push({ "kind": "text", "key": "ssPassword", "secret": true, "text": qsTr("Password") + api.tr,
                   "value": s.ssPassword !== "" ? "••••••••" : qsTr("not set") + api.tr, "muted": s.ssPassword === "" });
        out.push({ "kind": "toggle", "key": "ssUse", "text": qsTr("Use this account") + api.tr });
        out.push({ "kind": "help", "key": "ss", "text": qsTr("How to get an account") + api.tr, "value": "" });
        out.push({ "kind": "info", "text": qsTr("Status") + api.tr,
                   "value": checking ? qsTr("checking...") + api.tr : (accounts.ss || ""), "ok": !!accounts.ssOk });
        return out;
    }
    function back() {
        // setup's Scraper log in: B leaves
        if (loginOnly && page === "accounts") {
            root.close();
            return;
        }
        // scraping goes on in the background: back from its page leaves it running
        if (page === "main" || page === "running") {
            root.close();
            return;
        }
        // Find solid-colour art: back to Other settings, on its row
        if (page === "solidart") {
            openPage("other");
            for (var o = 0; o < rows.length; o++) {
                if (rows[o].to === "solidart")
                    list.currentIndex = o;
            }
            return;
        }
        // Extra systems for Android: back to Account settings, on its row
        if (page === "android") {
            openPage("accounts");
            for (var a = 0; a < rows.length; a++) {
                if (rows[a].to === "android")
                    list.currentIndex = a;
            }
            return;
        }
        var from = page;
        page = "main";
        message = "";
        for (var i = 0; i < rows.length; i++) {
            if (rows[i].to === from) {
                list.currentIndex = i;
                return;
            }
        }
        list.currentIndex = 0;
    }
    // left / right on a row: the value before or after
    function step(row, dir) {
        if (row.kind === "choice") {
            var at = 0;
            for (var i = 0; i < row.choices.length; i++) {
                if (row.choices[i].v === s[row.key])
                    at = i;
            }
            at = (at + dir + row.choices.length) % row.choices.length;
            set(row.key, row.choices[at].v);
        }
        else if (row.kind === "toggle") {
            set(row.key, !s[row.key]);
        }
        else if (row.kind === "number") {
            set(row.key, Math.max(row.min, Math.min(row.max, s[row.key] + dir * row.step)));
        }
    }
    function activate(row) {
        if (row.kind === "page") openPage(row.to);
        else if (row.kind === "choice") picker.openFor(row);
        else if (row.kind === "toggle") step(row, 1);
        else if (row.kind === "system") togglePicked(row.text);
        else if (row.kind === "all") set("systems", collectionNames.slice());
        else if (row.kind === "none") set("systems", []);
        else if (row.kind === "text") textDialog.openFor(row);
        else if (row.kind === "start") startScraper();
        else if (row.kind === "help") helpDialog.openFor(row.key);
        else if (row.kind === "lbupdate") {
            if (lb && lb.working)
                Internal.settings.launchBoxCancel();
            else
                Internal.settings.launchBoxUpdate(api.collections, !!(lb && lb.present));
            lb = Internal.settings.launchBoxStatus();
        }
        else if (row.kind === "offline") startGenerator();
        else if (row.kind === "esrbrun") startEsrb();
        else if (row.kind === "solidscan") startSolidScan();
        else if (row.kind === "soliddelete") {
            solidConfirm.choice = 1;   // (Cancel first)
            solidConfirm.focus = true;
        }
        else if (row.kind === "lbplatform") {
            var list2 = (s.androidExtra || []).slice();
            var at = list2.indexOf(row.text);
            if (at < 0) {
                list2.push(row.text);
                set("androidExtra", list2);
                message = qsTr("%1 ticked: Save the ticked systems now (or Update the database) saves it.").arg(row.text) + api.tr;
            }
            else {
                list2.splice(at, 1);
                set("androidExtra", list2);
                var error = Internal.settings.launchBoxRemovePlatform(api.collections, row.text);
                message = error !== "" ? error : qsTr("%1 unticked.").arg(row.text) + api.tr;
                keepPosition(function() { root.lbPlatforms = Internal.settings.launchBoxPlatforms(); });
            }
        }
        else if (row.kind === "lbextra") {
            if (lb && lb.working)
                Internal.settings.launchBoxCancel();
            else if ((s.androidExtra || []).length > 0)
                Internal.settings.launchBoxAddPlatforms(s.androidExtra);
            lb = Internal.settings.launchBoxStatus();
        }
        else if (row.kind === "stop") Internal.settings.stopScraper();
        else if (row.kind === "done") { page = "main"; message = ""; list.currentIndex = 0; }
    }

    Keys.onPressed: {
        if (event.isAutoRepeat)
            return;
        if (api.keys.isCancel(event)) {
            event.accepted = true;
            back();
        }
        else if ((event.key === 1048587 || event.key === Qt.Key_F5) && page !== "running" && !loginOnly) {
            // Start: start scraping, from any page
            event.accepted = true;
            startScraper();
        }
    }

    Rectangle {
        anchors.fill: parent
        color: "#222"
        MouseArea {
            anchors.fill: parent
            acceptedButtons: Qt.RightButton
            onClicked: root.back()
        }
    }

    ScreenHeader {
        id: header
        text: root.loginOnly && root.page === "accounts" ? qsTr("Setup > Scraper log in") + api.tr
            : (root.pageTitles[root.page] || "") + api.tr
        z: 2
    }

    ListView {
        id: list

        anchors.top: header.bottom
        anchors.bottom: messageBar.top
        anchors.horizontalCenter: parent.horizontalCenter
        width: parent.width * 0.7
        clip: true
        focus: true
        model: root.rows

        highlightRangeMode: ListView.ApplyRange
        preferredHighlightBegin: height * 0.3
        preferredHighlightEnd: height * 0.7
        // Pegasus X: focus moves at once (no slide to catch up with a held D-pad)
        highlightMoveDuration: 0

        function selectable(i) {
            return i >= 0 && i < count && root.rows[i].kind !== "section" && root.rows[i].kind !== "info"
                && root.rows[i].kind !== "preview";
        }
        // quick moves in a long list: LB / RB 10 rows (stopping at the ends), LT top, RT bottom
        function jumpTo(end) {
            var i = end ? count - 1 : 0;
            while (i >= 0 && i < count && !selectable(i))
                i += end ? -1 : 1;
            if (i >= 0 && i < count)
                currentIndex = i;
        }
        function jumpBy(delta) {
            var step = delta > 0 ? 1 : -1;
            var i = currentIndex, moved = 0, last = currentIndex;
            while (moved < Math.abs(delta)) {
                i += step;
                if (i < 0 || i >= count)
                    break;
                if (selectable(i)) {
                    last = i;
                    moved++;
                }
            }
            currentIndex = last;
        }
        function pageKeys(event) {
            if (api.keys.isPrevPage(event)) jumpBy(-10);
            else if (api.keys.isNextPage(event)) jumpBy(10);
            else if (api.keys.isPageUp(event)) jumpTo(false);
            else if (api.keys.isPageDown(event)) jumpTo(true);
            else return false;
            event.accepted = true;
            return true;
        }
        Keys.onUpPressed: {
            var i = currentIndex - 1;
            while (i >= 0 && !selectable(i))
                i--;
            if (i >= 0)
                currentIndex = i;
        }
        Keys.onDownPressed: {
            var i = currentIndex + 1;
            while (i < count && !selectable(i))
                i++;
            if (i < count)
                currentIndex = i;
        }
        Keys.onLeftPressed: if (selectable(currentIndex)) root.step(root.rows[currentIndex], -1)
        Keys.onRightPressed: if (selectable(currentIndex)) root.step(root.rows[currentIndex], 1)
        Keys.onPressed: {
            if (pageKeys(event))
                return;
            if (api.keys.isAccept(event) && !event.isAutoRepeat && selectable(currentIndex)) {
                event.accepted = true;
                root.activate(root.rows[currentIndex]);
            }
        }

        delegate: Item {
            // Pegasus X: the row as it is now (running page: live from `run`)
            readonly property var row: root.liveRow(modelData)
            readonly property bool isSection: row.kind === "section"
            readonly property bool isInfo: row.kind === "info"
            readonly property bool isStart: row.kind === "start" || row.kind === "stop" || row.kind === "done"
            readonly property bool isProgress: row.kind === "progress"
            readonly property bool isMix: row.kind === "preview"
            readonly property bool steps: row.kind === "choice" || row.kind === "number"
            readonly property bool highlighted: !isSection && !isInfo && !isMix
                && ((ListView.isCurrentItem && ListView.view.activeFocus) || rowMouse.containsMouse)

            width: ListView.view.width
            height: isSection ? sectionText.height : isStart ? vpx(76) : isProgress ? vpx(84) : isMix ? vpx(300)
                  : isInfo ? (row.value ? vpx(42) : rowLabel.implicitHeight + vpx(16)) : vpx(22) * 2.4

            // the game just scraped: its picture and what was found
            Item {
                visible: parent.isMix
                anchors.fill: parent
                anchors.leftMargin: vpx(30)
                anchors.rightMargin: vpx(30)
                anchors.topMargin: vpx(10)
                anchors.bottomMargin: vpx(10)
                readonly property var p: row.preview || ({})

                Rectangle {
                    id: previewBox
                    anchors.top: parent.top
                    anchors.bottom: parent.bottom
                    anchors.left: parent.left
                    width: height * 0.8
                    color: "#333"
                    Image {
                        id: previewImage
                        anchors.fill: parent
                        anchors.margins: vpx(6)
                        source: parent.parent.p.picture || ""
                        sourceSize.width: vpx(320)
                        fillMode: Image.PreserveAspectFit
                        asynchronous: true
                        cache: false
                    }
                    Text {
                        anchors.centerIn: parent
                        visible: previewImage.status !== Image.Ready
                        text: qsTr("No picture") + api.tr
                        color: "#777"
                        font.family: globalFonts.sans
                        font.pixelSize: vpx(16)
                    }
                }
                Column {
                    anchors.left: previewBox.right
                    anchors.leftMargin: vpx(20)
                    anchors.right: parent.right
                    anchors.top: parent.top
                    anchors.bottom: parent.bottom
                    spacing: vpx(4)
                    clip: true
                    Text {
                        width: parent.width
                        text: parent.parent.p.title || ""
                        color: "#eee"
                        font.family: globalFonts.sans
                        font.pixelSize: vpx(22)
                        font.bold: true
                        elide: Text.ElideRight
                    }
                    Text {
                        width: parent.width
                        text: row.result || ""
                        color: row.ok ? "#9d9" : "#e8b06a"
                        font.family: globalFonts.sans
                        font.pixelSize: vpx(15)
                        elide: Text.ElideRight
                    }
                    Repeater {
                        model: [
                            [qsTr("Released") + api.tr, parent.parent.p.release],
                            [qsTr("Developer") + api.tr, parent.parent.p.developer],
                            [qsTr("Publisher") + api.tr, parent.parent.p.publisher],
                            [qsTr("Genre") + api.tr, parent.parent.p.genre],
                            [qsTr("Players") + api.tr, parent.parent.p.players],
                            [qsTr("Rating") + api.tr, parent.parent.p.rating],
                        ]
                        delegate: Row {
                            visible: !!modelData[1]
                            spacing: vpx(10)
                            Text {
                                width: vpx(110)
                                text: modelData[0]
                                color: "#999"
                                font.family: globalFonts.sans
                                font.pixelSize: vpx(16)
                            }
                            Text {
                                text: modelData[1] || ""
                                color: "#c0c0c0"
                                font.family: globalFonts.sans
                                font.pixelSize: vpx(16)
                            }
                        }
                    }
                    Text {
                        width: parent.width
                        text: parent.parent.p.description || ""
                        color: "#aaa"
                        font.family: globalFonts.sans
                        font.pixelSize: vpx(15)
                        wrapMode: Text.WordWrap
                        maximumLineCount: 4
                        elide: Text.ElideRight
                    }
                }
            }

            // how far it is
            Rectangle {
                visible: parent.isProgress
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.leftMargin: vpx(30)
                anchors.rightMargin: vpx(30)
                anchors.bottom: parent.bottom
                anchors.bottomMargin: vpx(12)
                height: vpx(8)
                color: "#333"
                Rectangle {
                    height: parent.height
                    color: "#3aa"
                    width: parent.width * ((root.run.total || 0) > 0 ? (root.run.done || 0) / root.run.total : 0)
                    Behavior on width { NumberAnimation { duration: 250 } }
                }
            }

            // a line between sections (above every section title but the first)
            Rectangle {
                visible: parent.isSection && index > 0
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.top: parent.top
                anchors.topMargin: sectionText.font.pixelSize * 0.7
                height: Math.max(1, vpx(1))
                color: "#3a3a3a"
            }
            Text {
                id: sectionText
                visible: parent.isSection
                text: row.text
                color: "#bbb"
                font.family: globalFonts.sans
                font.pixelSize: vpx(22)
                topPadding: font.pixelSize * (index === 0 ? 0.75 : 1.5)
                bottomPadding: font.pixelSize * 0.25
            }
            // Start
            Rectangle {
                visible: parent.isStart
                anchors.centerIn: parent
                width: Math.min(parent.width * 0.5, vpx(380))
                height: vpx(50)
                color: parent.highlighted ? (row.kind === "stop" ? "#f43" : "#3c4") : "#666"
                // Start: the Start button's picture in it (the button that runs the
                // scraper from anywhere on this page)
                Row {
                    anchors.centerIn: parent
                    spacing: vpx(12)
                    Image {
                        id: startIcon
                        visible: row.kind === "start" && status === Image.Ready
                        anchors.verticalCenter: parent.verticalCenter
                        width: vpx(30)
                        height: vpx(30)
                        source: row.kind === "start" ? "qrc:/frontend/assets/gamepad/x360/start.png" : ""
                        sourceSize.width: vpx(60)
                        sourceSize.height: vpx(60)
                        fillMode: Image.PreserveAspectFit
                        smooth: true
                        mipmap: true
                    }
                    Text {
                        anchors.verticalCenter: parent.verticalCenter
                        text: row.text
                        color: "#eee"
                        font.family: globalFonts.sans
                        font.pixelSize: vpx(21)
                    }
                }
            }
            Rectangle {
                width: parent.width
                height: vpx(3)
                anchors.bottom: parent.bottom
                color: "#3aa"
                visible: parent.highlighted && !parent.isStart
            }
            Text {
                id: rowLabel
                visible: !parent.isSection && !parent.isStart && !parent.isMix
                text: row.text
                color: parent.isInfo ? "#999" : "#eee"
                font.family: globalFonts.sans
                font.pixelSize: parent.isInfo ? vpx(17) : vpx(21)
                anchors.left: parent.left
                anchors.leftMargin: vpx(30)
                anchors.verticalCenter: parent.verticalCenter
                width: parent.isInfo && (row.value || "") === "" ? parent.width - vpx(60) : parent.width * 0.5
                // a note under the options: all of it, on several lines
                wrapMode: parent.isInfo && !row.value ? Text.WordWrap : Text.NoWrap
                elide: parent.isInfo && !row.value ? Text.ElideNone : Text.ElideRight
            }
            // a row ◂ ▸ change, highlighted: arrows drawn either side of its value
            // (not the ◂ ▸ characters: a font without them shows boxes)
            readonly property bool arrows: steps && highlighted && !isSection && !isStart && !isMix
            Item {
                visible: parent.arrows
                width: vpx(9)
                height: vpx(16)
                clip: true
                anchors.verticalCenter: parent.verticalCenter
                x: valueLabel.x + valueLabel.width - valueLabel.contentWidth - vpx(14) - width
                Rectangle { width: vpx(12); height: vpx(12); rotation: 45; x: vpx(3); y: vpx(2); color: "#c0c0c0" }
            }
            Item {
                visible: parent.arrows
                width: vpx(9)
                height: vpx(16)
                clip: true
                anchors.verticalCenter: parent.verticalCenter
                anchors.right: parent.right
                anchors.rightMargin: vpx(30)
                Rectangle { width: vpx(12); height: vpx(12); rotation: 45; x: -vpx(6); y: vpx(2); color: "#c0c0c0" }
            }
            Text {
                id: valueLabel
                visible: !parent.isSection && !parent.isStart && !parent.isMix
                text: root.valueText(row) + (row.kind === "page" ? "   ›" : "")
                color: row.kind === "info" && row.ok !== undefined ? (row.ok ? "#9d9" : "#e8b06a")
                     : row.muted ? "#888"
                     : row.kind === "system" && row.check ? "#5cc" : "#c0c0c0"
                font.family: globalFonts.sans
                font.pixelSize: parent.isInfo ? vpx(17) : vpx(21)
                anchors.left: rowLabel.right
                anchors.leftMargin: vpx(16)
                anchors.right: parent.right
                anchors.rightMargin: parent.arrows ? vpx(30 + 9 + 14) : vpx(30)
                anchors.verticalCenter: parent.verticalCenter
                horizontalAlignment: Text.AlignRight
                elide: Text.ElideLeft
            }
            MouseArea {
                id: rowMouse
                anchors.fill: parent
                enabled: !parent.isSection && !parent.isInfo && !parent.isMix
                hoverEnabled: true
                onClicked: {
                    list.currentIndex = index;
                    list.focus = true;
                    root.activate(row);
                }
            }
        }
    }

    RoundPromptBar {
        id: messageBar
        // (no d-pad prompts here: the arrows on a highlighted row show it changes;
        // Start is on the Start button itself)
        text: root.message !== "" ? root.message
            : root.page === "systems" ? qsTr("A Pick a system · B Back") + api.tr
            : root.page === "log" || root.page === "running" ? qsTr("B Back") + api.tr
            : qsTr("A Select · B Back") + api.tr
        anchors.bottom: parent.bottom
        anchors.left: parent.left
        anchors.right: parent.right
    }


    // -- A choice from a list --------------------------------------------------

    FocusScope {
        id: picker

        property var row: null
        anchors.fill: parent
        enabled: focus
        visible: focus
        z: 5

        function openFor(r) {
            row = r;
            var at = 0;
            for (var i = 0; i < r.choices.length; i++) {
                if (r.choices[i].v === root.s[r.key])
                    at = i;
            }
            pickerList.currentIndex = at;
            focus = true;
        }
        function done(index) {
            var r = row;
            list.focus = true;
            if (r)
                root.set(r.key, r.choices[index].v);
        }

        Keys.onPressed: {
            if (event.isAutoRepeat)
                return;
            if (api.keys.isCancel(event)) {
                event.accepted = true;
                list.focus = true;
            }
            else if (api.keys.isAccept(event)) {
                event.accepted = true;
                done(pickerList.currentIndex);
            }
        }

        Rectangle {
            anchors.fill: parent
            color: "#000"
            opacity: 0.5
            MouseArea {
                anchors.fill: parent
                acceptedButtons: Qt.LeftButton | Qt.RightButton
                onClicked: list.focus = true
            }
        }
        // as Pegasus' own option lists, a box on the right (dark and square)
        Rectangle {
            id: pickerBox
            width: Math.max(vpx(320), pickerWidest.width + vpx(80))
            height: Math.min(pickerList.count * vpx(48) + vpx(16), parent.height * 0.84)
            anchors.verticalCenter: parent.verticalCenter
            anchors.right: parent.right
            anchors.rightMargin: parent.height * 0.04
            color: "#333"
            border.color: "#555"
            border.width: vpx(1)
            MouseArea { anchors.fill: parent }
            Text {
                id: pickerWidest
                visible: false
                font.family: globalFonts.sans
                font.pixelSize: vpx(20)
                text: {
                    var w = "";
                    var c = picker.row ? picker.row.choices : [];
                    for (var i = 0; i < c.length; i++) {
                        if (c[i].t.length > w.length)
                            w = c[i].t;
                    }
                    return w + "   ✓";
                }
            }
            ListView {
                id: pickerList
                anchors.fill: parent
                anchors.topMargin: vpx(8)
                anchors.bottomMargin: vpx(8)
                clip: true
                focus: true
                keyNavigationWraps: true
                // Pegasus X: focus moves at once (no slide to catch up with a held D-pad)
                highlightMoveDuration: 0
                model: picker.row ? picker.row.choices : []
                delegate: Rectangle {
                    width: ListView.view.width
                    height: vpx(48)
                    color: ListView.isCurrentItem || pickMouse.containsMouse ? "#4ae" : "transparent"
                    Text {
                        anchors.right: parent.right
                        anchors.rightMargin: vpx(24)
                        anchors.verticalCenter: parent.verticalCenter
                        text: modelData.t + (picker.row && root.s[picker.row.key] === modelData.v ? "   ✓" : "")
                        color: "#eee"
                        font.family: globalFonts.sans
                        font.pixelSize: vpx(20)
                    }
                    MouseArea {
                        id: pickMouse
                        anchors.fill: parent
                        hoverEnabled: true
                        onClicked: picker.done(index)
                    }
                }
            }
        }
    }


    // -- Find solid-colour art: deleting, after you said so ---------------------------

    PegasusDialog {
        id: solidConfirm
        title: qsTr("Delete %1 pictures?").arg(root.solidFound.length) + api.tr
        text: qsTr("These %1 solid-colour pictures will be deleted from %2, and their games' art lines updated (the metadata is backed up first). This can't be undone.")
                .arg(root.solidFound.length).arg(Internal.settings.dataDir) + api.tr
        buttons: [ qsTr("Delete") + api.tr, qsTr("Cancel") + api.tr ]
        onPicked: {
            list.focus = true;
            if (index !== 0)
                return;
            var paths = [];
            for (var i = 0; i < root.solidFound.length; i++)
                paths.push(root.solidFound[i].path);
            var r = Internal.settings.deleteSolidArt(api.collections, paths);
            root.solidFound = [];
            root.solidState = "";
            list.currentIndex = 0;
            root.message = r.error
                ? r.error
                : qsTr("%1 deleted, %2 kept (no longer solid colour or not in the art folder), %3 games' metadata updated.")
                    .arg(r.deleted || 0).arg(r.skipped || 0).arg(r.games || 0) + api.tr;
        }
        onCancelled: list.focus = true
    }


    // -- How to get a login --------------------------------------------------------

    PegasusDialog {
        id: helpDialog

        property var help: ({})
        title: help.title || ""
        buttons: [ qsTr("Ok") + api.tr ]

        function openFor(key) {
            help = root.helpTexts[key] || ({});
            focus = true;
        }
        onPicked: list.focus = true
        onCancelled: list.focus = true

        Repeater {
            model: helpDialog.help.steps || []
            delegate: Row {
                spacing: vpx(12)
                width: parent.width
                Text {
                    width: vpx(28)
                    text: (index + 1) + "."
                    color: "#eee"
                    font.family: globalFonts.sans
                    font.pixelSize: vpx(18)
                    font.bold: true
                }
                Text {
                    width: parent.width - vpx(40)
                    text: modelData
                    color: "#eee"
                    font.family: globalFonts.sans
                    font.pixelSize: vpx(17)
                    wrapMode: Text.WordWrap
                    lineHeight: 1.1
                }
            }
        }
        Text {
            width: parent.width
            text: qsTr("Website: %1").arg(helpDialog.help.site || "") + api.tr
            color: "#ddd"
            font.family: globalFonts.sans
            font.pixelSize: vpx(16)
            horizontalAlignment: Text.AlignHCenter
            wrapMode: Text.WrapAnywhere
        }
    }


    // -- Typing a username, password or key ----------------------------------------

    FocusScope {
        id: textDialog

        property var row: null
        anchors.fill: parent
        enabled: focus
        visible: focus
        z: 6

        function openFor(r) {
            row = r;
            textInput.text = String(root.s[r.key] || "");
            textInput.cursorPosition = textInput.text.length;
            textKeyboard.row = 1;
            textKeyboard.col = 0;
            focus = true;
            textKeyboard.focus = true;
        }
        function finish() {
            var r = row;
            list.focus = true;
            if (r)
                root.set(r.key, textInput.text.trim());
        }

        Keys.onPressed: {
            if (api.keys.isCancel(event) && !event.isAutoRepeat) {
                event.accepted = true;
                list.focus = true;
            }
        }

        Rectangle {
            anchors.fill: parent
            color: "#000"
            opacity: 0.5
            MouseArea { anchors.fill: parent }
        }
        Rectangle {
            width: Math.min(parent.width * 0.7, vpx(800))
            height: textColumn.height + vpx(40)
            anchors.horizontalCenter: parent.horizontalCenter
            y: vpx(30)
            color: "#555"
            Column {
                id: textColumn
                anchors.top: parent.top
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.margins: vpx(20)
                spacing: vpx(12)
                Text {
                    width: parent.width
                    text: textDialog.row ? textDialog.row.text : ""
                    color: "#eee"
                    font.family: globalFonts.sans
                    font.pixelSize: vpx(19)
                    horizontalAlignment: Text.AlignHCenter
                }
                Rectangle {
                    width: parent.width
                    height: vpx(52)
                    color: "#333"
                    TextInput {
                        id: textInput
                        anchors.fill: parent
                        anchors.leftMargin: vpx(14)
                        anchors.rightMargin: vpx(14)
                        verticalAlignment: TextInput.AlignVCenter
                        color: "#eee"
                        font.family: globalFonts.sans
                        font.pixelSize: vpx(20)
                        clip: true
                        cursorVisible: textDialog.visible
                        activeFocusOnPress: false  // Pegasus' own keyboard, not Android's
                        echoMode: textDialog.row && textDialog.row.secret ? TextInput.PasswordEchoOnEdit : TextInput.Normal
                    }
                }
            }
        }
        OnScreenKeyboard {
            id: textKeyboard
            anchors.bottom: parent.bottom
            anchors.bottomMargin: vpx(12)
            anchors.horizontalCenter: parent.horizontalCenter
            keyH: vpx(40)
            target: textInput
            onDone: textDialog.finish()
        }
    }
}
