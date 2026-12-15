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
import "gamedireditor"
import "qrc:/qmlutils" as PegasusUtils
import QtQuick 2.6
import QtQuick.Window 2.2
import QtMultimedia 5.9


// Pegasus X: edit the details, art and files of collections and games, saved
// in Pegasus metadata files so every theme shows them. Where an edit goes:
// your own metadata file in place, an ES-DE import (marked, so a rescan keeps
// it), or for a game Pegasus found by itself, a new entry in Pegasus X's own
// file (see EsdeProvider.h, save_game_metadata).
FocusScope {
    id: root

    signal close
    // Pegasus X: a game's "Scraper options...": Settings opens the Scraper on top
    signal openScraper

    anchors.fill: parent
    enabled: focus
    visible: 0 < (x + width) && x < Window.window.width

    property string page: "collections"  // collections, hidden, collection, game
    property string message: ""
    property bool anySaved: false        // the library is read again on the way out

    property string collName: ""
    property var collObj: null
    property var games: []               // [{ title, path, key, source, obj }]
    property var game: null              // the open game, one of `games`
    property var loc: ({})               // where it's saved: { file, isImport, isNew }

    // the open game's or collection's values: as found, saved this time, not saved yet
    property var orig: ({})
    property var saved: ({})
    property var edits: ({})
    readonly property bool dirty: Object.keys(edits).length > 0
    property var savedTitles: ({})       // game path -> title saved this time
    property var pickLists: ({})         // genres, developers, publishers in the library: quick picks
    property var words: null             // every word in the library, most used first (the keyboard's suggestions)
    function wordList() {
        if (words === null)
            words = Internal.settings.libraryWords(api.allGames);
        return words;
    }

    // Pegasus X: what the library looked like when Library opened; leaving with
    // the same (eg. hidden and shown again) reads nothing again
    property string libStart: ""
    function libState() {
        return JSON.stringify({ "h": Internal.settings.hiddenItems(), "k": Internal.settings.androidKinds(),
                                "m": Internal.settings.mergeAndroid, "a": Internal.settings.androidAppSelection() });
    }

    Component.onCompleted: {
        libStart = libState();
        Internal.settings.libraryOpen = true;  // a finished scrape waits for you to leave
        refreshStatus();
        list.currentIndex = 1;  // the first option, below the title
    }

    // -- The status rows: Complete my library, Needs your check --------------------

    property var status: ({})       // Settings.libraryStatus
    property var reviews: []        // Settings.reviewList
    property var run: Internal.settings.scraperState()
    property bool completeRunning: false   // the run going is Complete my library's
    property string lastRun: ""            // "Done: ..." after it
    property var housekeeping: ({})   // Settings.libraryHousekeeping: backups, games whose files are gone
    function refreshStatus() {
        status = Internal.settings.libraryStatus(api.collections);
        reviews = Internal.settings.reviewList();
        // backups and gone games: in the background (it looks for every game's file)
        Internal.settings.requestLibraryHousekeeping();
    }
    Connections {
        target: Internal.settings
        function onLibraryHousekeepingReady(result) { root.keepPosition(function() { root.housekeeping = result; }); }
    }
    function cleanUp() {
        var hk = housekeeping || {};
        if ((hk.goneGames || 0) === 0) {
            message = qsTr("Every game's file is there: nothing to clean up.") + api.tr;
            return;
        }
        var names = (hk.goneTitles || []).slice(0, 6).join(", ") + ((hk.goneGames || 0) > 6 ? ", …" : "");
        chooser.openFor(qsTr("%1 games whose files are gone (%2 pictures of theirs): set their entries and art aside in backup/<system>/cleanup?").arg(hk.goneGames).arg(hk.goneFiles) + api.tr + "\n" + names, [
            { "act": "clean", "text": qsTr("Clean up") + api.tr },
            { "act": "stay", "text": qsTr("Not now") + api.tr },
        ], function(act) {
            if (act !== "clean")
                return;
            var done = Internal.settings.cleanUpGoneGames();
            root.message = done.error ? done.error
                : qsTr("Set aside: %1 games, %2 pictures. The library is read again.").arg(done.games).arg(done.files) + api.tr;
            root.keepPosition(root.refreshStatus);
        });
    }
    function clearBackups() {
        var hk = housekeeping || {};
        if ((hk.backupFiles || 0) === 0) {
            message = qsTr("No backups.") + api.tr;
            return;
        }
        chooser.openFor(qsTr("Remove every backup (%1 files, %2 MB)? Those are the copies made before edits and scrapes, and what Clean up set aside.").arg(hk.backupFiles).arg((hk.backupMB || 0).toFixed(1)) + api.tr, [
            { "act": "clear", "text": qsTr("Remove them") + api.tr },
            { "act": "stay", "text": qsTr("Keep them") + api.tr },
        ], function(act) {
            if (act !== "clear")
                return;
            var n = Internal.settings.clearBackups();
            root.message = qsTr("%1 backup files removed.").arg(n) + api.tr;
            root.keepPosition(root.refreshStatus);
        });
    }
    readonly property string completeSub: {
        if (run && run.running)
            return qsTr("Working: %1 of %2%3").arg(run.done || 0).arg(run.total || 0)
                .arg(run.current ? " · " + run.current : "") + api.tr;
        if (lastRun !== "")
            return lastRun;
        var st = status || {};
        if ((st.any || 0) === 0)
            return qsTr("Every game has a box, a screenshot and a description") + api.tr;
        var parts = [];
        var art = Math.max(st.box || 0, st.shots || 0);
        if (art > 0)
            parts.push(qsTr("%1 games miss a box or screenshot").arg(art) + api.tr);
        if ((st.details || 0) > 0)
            parts.push(qsTr("%1 have no description").arg(st.details) + api.tr);
        return parts.join(" · ");
    }
    readonly property string completeValue: (run && run.running) ? qsTr("Stop") + api.tr
        : ((status.any || 0) > 0 ? qsTr("Find %1 ›").arg(status.any) + api.tr : "")
    Connections {
        target: Internal.settings
        function onScraperProgress(state) { root.run = state; }
        function onScraperFinished(state) {
            root.run = state;
            if (root.completeRunning) {
                root.completeRunning = false;
                root.lastRun = qsTr("Done: %1 filled, %2 to check").arg(state.saved || 0)
                    .arg((state.notFound || 0) + (state.failed || 0)) + api.tr;
            }
            root.keepPosition(function() { root.reviews = Internal.settings.reviewList(); });
        }
    }

    // what Complete my library fills (its pop-up's rows)
    property var completeWhat: ({ "boxes": true, "shots": true, "details": true, "fanart": false, "videos": false })
    function openComplete() {
        if (run && run.running) {
            Internal.settings.stopScraper();
            message = qsTr("Stopping...") + api.tr;
            return;
        }
        refreshStatus();
        completeDialog.focus = true;
    }
    function startComplete() {
        // only the kinds that can be found with the logins there are
        var what = {};
        for (var i = 0; i < completeDialog.kinds.length; i++) {
            var k = completeDialog.kinds[i];
            what[k[0]] = !!completeWhat[k[0]] && k[3] === "";
        }
        var error = Internal.settings.completeLibrary(api.collections, what);
        list.focus = true;
        if (error !== "") {
            message = error;
            return;
        }
        completeRunning = true;
        lastRun = "";
        // (the loaded games take what the scraper saves in place: no read on leaving)
        message = qsTr("Working in the background: you can leave Settings and play.") + api.tr;
    }
    function openReview() {
        reviews = Internal.settings.reviewList();
        page = "review";
        message = "";
        list.currentIndex = 1;
        list.positionViewAtBeginning();
    }
    function reviewAct(entry, mode) {
        if (mode === "never") {
            Internal.settings.setNeverScrape(entry.path, entry.title, true);
            keepPosition(function() { root.reviews = Internal.settings.reviewList(); });
            message = qsTr("\"%1\" won't be scraped again.").arg(entry.title) + api.tr;
            return;
        }
        if (mode === "use" && !(entry.launchbox > 0))
            mode = "choose";
        var error = Internal.settings.reviewScrape(api.collections, entry.path, mode, entry.launchbox || 0);
        if (error !== "") {
            message = error;
            return;
        }
        // (the loaded games take what the scraper saves in place: no read on leaving)
        message = qsTr("Scraping \"%1\"...").arg(entry.title) + api.tr;
    }

    // Pegasus X: Needs your check > Start on a game: search one LaunchboxDB
    // system for it, any of them (its list saved the first time: read from
    // the download, with its progress; B stops it)
    property var lbEntry: null       // the game searched for
    property string lbPlatform: ""   // the system searched
    property var lbPlatforms: []     // every LaunchboxDB system (Settings.launchBoxPlatforms)
    property var lbResults: []       // its closest games (Settings.launchBoxSearchOn)
    property var lbState: ({})       // LaunchboxDB's status while a system's list is saved
    property bool lbSaving: false
    function openSystemSearch(entry) {
        lbEntry = entry;
        lbPlatforms = Internal.settings.launchBoxPlatforms();
        lbSaving = false;
        page = "lbsystems";
        message = lbPlatforms.length === 0 ? qsTr("Download LaunchboxDB first (Scraper > Account settings).") + api.tr : "";
        list.currentIndex = 1;
        list.positionViewAtBeginning();
    }
    function searchSystem(platform) {
        lbPlatform = platform;
        for (var i = 0; i < lbPlatforms.length; i++) {
            if (lbPlatforms[i].name === platform && lbPlatforms[i].saved) {
                showSystemResults();
                return;
            }
        }
        // not saved yet: its list first (not while LaunchboxDB is busy with another)
        if (Internal.settings.launchBoxStatus().working) {
            message = qsTr("LaunchboxDB is busy: try again in a moment.") + api.tr;
            return;
        }
        Internal.settings.launchBoxAddPlatforms([platform]);
        var st = Internal.settings.launchBoxStatus();
        if (!st.working) {
            message = st.error ? st.error : qsTr("LaunchboxDB is busy: try again in a moment.") + api.tr;
            return;
        }
        lbState = st;
        lbSaving = true;
        list.currentIndex = 2;  // Stop
        list.positionViewAtBeginning();
        message = "";
    }
    function selectSystemRow() {
        for (var i = 0; i < list.rows.length; i++) {
            if (list.rows[i].kind === "lbsystem" && list.rows[i].text === lbPlatform) {
                list.currentIndex = i;
                list.positionViewAtIndex(i, ListView.Center);
                return;
            }
        }
        list.currentIndex = 1;
    }
    function stopSystemSave() {
        Internal.settings.launchBoxCancel();
        lbSaving = false;
        selectSystemRow();
        message = qsTr("Stopped: %1 wasn't saved.").arg(lbPlatform) + api.tr;
    }
    function showSystemResults() {
        lbResults = Internal.settings.launchBoxSearchOn(lbPlatform, lbEntry ? lbEntry.title : "");
        page = "lbresults";
        message = "";
        list.currentIndex = 1;
        list.positionViewAtBeginning();
    }
    function pickSystemResult(pick) {
        var entry = lbEntry;
        var error = Internal.settings.reviewScrape(api.collections, entry.path, "use", pick.id, lbPlatform);
        page = "review";
        reviews = Internal.settings.reviewList();
        message = error !== "" ? error : qsTr("Scraping \"%1\" with %2 (%3)...").arg(entry.title).arg(pick.name).arg(pick.info) + api.tr;
        list.currentIndex = 1;
        list.positionViewAtBeginning();
    }
    Connections {
        target: Internal.settings
        function onLaunchBoxProgress(status) {
            if (root.lbSaving)
                root.lbState = status;
        }
        function onLaunchBoxFinished(status) {
            if (!root.lbSaving)
                return;
            root.lbSaving = false;
            root.lbState = status;
            if (status.error) {
                root.selectSystemRow();
                root.message = qsTr("LaunchboxDB: %1").arg(status.error) + api.tr;
                return;
            }
            root.lbPlatforms = Internal.settings.launchBoxPlatforms();
            if (root.page === "lbsystems")
                root.showSystemResults();
        }
    }

    // -- RetroAchievements ----------------------------------------------------------
    property bool raChecking: false
    property var raExtra: null   // the open game's x-ra-* fields after a check here (its file's, not the loaded ones)
    // the versions RA unlocks for, of the open game (asked for with A on "Your version")
    property var raHashes: null  // { id, loading, list: [{ md5, name, labels }], error }
    function loadRaHashes() {
        var id = parseInt(raField("ra-id") || "0", 10);
        if (id <= 0 || (raHashes && raHashes.id === id && raHashes.loading))
            return;
        keepPosition(function() { root.raHashes = { "id": id, "loading": true, "list": [], "error": "" }; });
        Internal.settings.raLoadHashes(game.obj);
    }
    // a game's x-ra-* field as loaded (extra["ra-id"] is a list of one)
    function raField(key) {
        if (!game || !game.obj || !game.obj.extra)
            return "";
        var v = (raExtra && (key in raExtra)) ? raExtra[key] : game.obj.extra[key];
        if (v === undefined || v === null)
            return "";
        if (Array.isArray(v) || (typeof v === "object" && v.length !== undefined))
            return v.length > 0 ? String(v[0]) : "";
        return String(v);
    }
    function raCheckThisGame() {
        if (raChecking || !game || !game.obj)
            return;
        var error = Internal.settings.raCheckGame(game.obj, gameColl());
        if (error !== "") {
            message = error;
            return;
        }
        keepPosition(function() { root.raChecking = true; });
        message = qsTr("Hashing and looking the game up on RetroAchievements...") + api.tr;
    }
    // a loaded game's x-ra-* field (games other than the open one)
    function raOf(obj, key) {
        if (!obj || !obj.extra)
            return "";
        var v = obj.extra[key];
        if (v === undefined || v === null)
            return "";
        if (Array.isArray(v) || (typeof v === "object" && v.length !== undefined))
            return v.length > 0 ? String(v[0]) : "";
        return String(v);
    }
    function raHowText(how) {
        return how === "manual" ? qsTr("picked by hand") + api.tr
             : how === "none-manual" ? qsTr("marked by hand") + api.tr
             : how === "title" ? qsTr("matched by name") + api.tr
             : qsTr("matched by hash") + api.tr;
    }
    // the open collection: matched / not found / not checked
    property bool raCollRunning: false
    function raCollCounts() {
        var c = { "matched": 0, "missing": 0, "unchecked": 0, "total": 0, "wrong": 0 };
        for (var i = 0; i < games.length; i++) {
            if (!games[i].obj || String(games[i].path || "").indexOf("android:") === 0)
                continue;
            var id = raOf(games[i].obj, "ra-id");
            c.total++;
            if (id === "") c.unchecked++;
            else if (parseInt(id, 10) > 0) {
                c.matched++;
                if (raOf(games[i].obj, "ra-version") === "wrong" && parseInt(raOf(games[i].obj, "ra-achievements") || "0", 10) > 0)
                    c.wrong++;
            }
            else c.missing++;
        }
        return c;
    }
    function raMatchThisCollection() {
        if (raCollRunning || raChecking)
            return;
        var error = Internal.settings.raMatchCollection(api.collections, collName);
        if (error !== "") {
            message = error;
            return;
        }
        keepPosition(function() { root.raCollRunning = true; });
        message = qsTr("Matching %1 with RetroAchievements (picks made by hand stay)...").arg(collName) + api.tr;
    }
    function openRaMatches() {
        building = true;
        message = "";
        page = "ramatches";
        building = false;
        list.currentIndex = 1;
        list.positionViewAtBeginning();
    }
    Connections {
        target: Internal.settings
        function onRaHashesReady(id, hashes, error) {
            if (!root.raHashes || root.raHashes.id !== id)
                return;
            root.keepPosition(function() {
                root.raHashes = { "id": id, "loading": false, "list": hashes, "error": error };
            });
        }
        function onRaFinished(result) {
            if (root.raCollRunning) {
                root.keepPosition(function() { root.raCollRunning = false; });
                root.message = result.error && !(result.matched > 0 || result.notFound > 0) ? result.error
                    : qsTr("%1 matched · %2 not found").arg(result.matched || 0).arg((result.notFound || 0) + (result.unsupported || 0)) + api.tr;
                return;
            }
            if (!root.raChecking)
                return;
            root.keepPosition(function() { root.raChecking = false; });
            if (result.error && !(result.matched > 0 || result.notFound > 0)) {
                root.message = result.error;
                return;
            }
            // (the loaded game took its fields in place: no library read on leaving)
            // the page shows the fields just written (the file is read again for this game)
            if (root.page === "game" && root.game && root.game.obj) {
                var fresh = Internal.settings.gameExtraFields(root.gameColl(), root.game.path, "x-ra-");
                var extra = {};
                for (var f in fresh) extra[f.substring(2)] = fresh[f];
                root.keepPosition(function() { root.raExtra = extra; });
                root.message = result.matched > 0 ? qsTr("Found on RetroAchievements.") + api.tr : qsTr("Not on RetroAchievements.") + api.tr;
            }
        }
    }

    // -- Scraping one collection ----------------------------------------------------
    property bool collScraping: false
    readonly property string collScrapeSub: (run && run.running)
        ? qsTr("scraping %1 of %2%3").arg(run.done || 0).arg(run.total || 0).arg(run.current ? " · " + run.current : "") + api.tr
        : qsTr("scraping...") + api.tr
    function scrapeThisCollection() {
        if (run && run.running) {
            chooser.openFor(qsTr("The scraper is working.") + api.tr, [
                { "act": "stop", "text": qsTr("Stop it") + api.tr },
                { "act": "stay", "text": qsTr("Let it finish") + api.tr },
            ], function(act) { if (act === "stop") Internal.settings.stopScraper(); });
            return;
        }
        var missingCount = 0;
        for (var i = 0; i < games.length; i++) {
            if (missingArt(missingMap[games[i].path] || []))
                missingCount++;
        }
        var s = Internal.settings.scraperSettings();
        var names = { "screenscraper": "ScreenScraper", "launchbox": "LaunchboxDB" };
        chooser.openFor(qsTr("Scrape %1 (%2 games) from %3. Runs in the background; games it isn't sure about go to Needs your check.")
                        .arg(collName).arg(games.length).arg(names[s.source] || s.source) + api.tr, [
            { "act": "missing", "text": qsTr("Only the %1 games missing art or details").arg(missingCount) + api.tr },
            { "act": "all", "text": qsTr("Every game: fill what's empty") + api.tr },
            { "act": "replace", "text": qsTr("Every game: replace with what's found") + api.tr },
        ], function(act) {
            if (act === "missing" && missingCount === 0) {
                root.message = qsTr("Nothing is missing here.") + api.tr;
                return;
            }
            var error = Internal.settings.scrapeCollection(api.collections, root.collName, act);
            if (error !== "") {
                root.message = error;
                return;
            }
            // (the loaded games take what the scraper saves in place: no read on leaving)
            root.keepPosition(function() { root.collScraping = true; });
            root.message = qsTr("Scraping %1 in the background: you can leave Settings and play.").arg(root.collName) + api.tr;
        });
    }
    Connections {
        target: Internal.settings
        function onScraperFinished(state) {
            if (!root.collScraping)
                return;
            root.keepPosition(function() { root.collScraping = false; });
            root.message = qsTr("Done: %1 filled, %2 to check in Needs your check.").arg(state.saved || 0)
                .arg((state.notFound || 0) + (state.failed || 0)) + api.tr;
            // the collection's rows show what was saved now
            if (root.page === "collection" && root.collObj) {
                var index = list.currentIndex;
                root.openCollection({ "name": root.collName, "obj": root.collObj, "loaded": true });
                list.currentIndex = Math.min(index, list.count - 1);
            }
        }
    }

    // -- The original details and art (the ROM folder's, before scraping) -----------
    property bool originalBusy: false
    property string originalWant: ""   // "art" or "details"
    function askOriginal(what) {
        if (originalBusy || !game)
            return;
        originalWant = what;
        keepPosition(function() { root.originalBusy = true; });
        Internal.settings.requestOriginalGame(gameColl(), game.path);
    }
    Connections {
        target: Internal.settings
        function onOriginalGameReady(path, result) {
            if (!root.originalBusy || !root.game || root.game.path !== path)
                return;
            root.keepPosition(function() { root.originalBusy = false; });
            if (!result.found) {
                root.message = result.error || qsTr("Nothing found for this game in its ROM folder.") + api.tr;
                return;
            }
            var from = [];
            if (result.ownMetadata) from.push(qsTr("the folder's own metadata file") + api.tr);
            if (result.gamelist) from.push(qsTr("ES-DE's gamelist") + api.tr);
            var fromText = from.length > 0 ? from.join(qsTr(" and ") + api.tr) : qsTr("the folder's media") + api.tr;
            if (root.originalWant === "art")
                root.offerOriginalArt(result, fromText);
            else
                root.offerOriginalDetails(result, fromText);
        }
    }
    // the art kinds the folder has for the game: shown to pick all or one
    function offerOriginalArt(result, fromText) {
        var entries = [];
        var all = {};
        for (var i = 0; i < artKinds.length; i++) {
            var kind = artKinds[i];
            var files = result.assets[kind[3]];
            if (!files || files.length === 0)
                continue;
            // one file of the kind (the boxes: one 2D, one 3D), as readGame does
            var file = "";
            for (var j = 0; j < files.length; j++) {
                if (kind[4] === "3d" && !is3d(files[j])) continue;
                if (kind[4] === "2d" && is3d(files[j])) continue;
                file = files[j];
                break;
            }
            if (file === "")
                continue;
            var key = kind[0] + "#0";
            if (current(key) === file)
                continue;  // already that picture
            all[key] = file;
            entries.push({ "act": key, "text": kind[1], "value": fileName(file) });
        }
        var keys = Object.keys(all);
        if (keys.length === 0) {
            message = qsTr("The ROM folder has no other art for this game (%1).").arg(fromText) + api.tr;
            return;
        }
        entries.unshift({ "act": "*", "text": qsTr("Restore all %1").arg(keys.length) + api.tr });
        chooser.openFor(qsTr("The original art from %1. Restoring points the game at those pictures again (the scraped ones stay in downloaded_media). Save afterwards.").arg(fromText) + api.tr,
                        entries, function(act) {
            var next = Object.assign({}, root.edits);
            var picked = act === "*" ? keys : [act];
            for (var k = 0; k < picked.length; k++)
                next[picked[k]] = all[picked[k]];
            root.keepPosition(function() { root.edits = next; });
            root.message = qsTr("%1 pictures restored: Save changes to keep them.").arg(picked.length) + api.tr;
        });
    }
    // the details the folder has: every field with a value, shown to take all or one
    function offerOriginalDetails(result, fromText) {
        var entries = [];
        var all = {};
        for (var i = 0; i < gameFields.length; i++) {
            var f = gameFields[i];
            if (f.key === "launch")
                continue;
            var value = result.details[f.key];
            if (value === undefined || value === null)
                continue;
            if (Array.isArray(value)) value = value.slice();
            else value = String(value);
            if ((Array.isArray(value) && value.length === 0) || value === "")
                continue;
            if (same(value, current(f.key)))
                continue;
            all[f.key] = value;
            entries.push({ "act": f.key, "text": f.label, "value": shown(f, value) });
        }
        var keys = Object.keys(all);
        if (keys.length === 0) {
            message = qsTr("%1 has nothing different for this game.").arg(fromText) + api.tr;
            return;
        }
        entries.unshift({ "act": "*", "text": qsTr("Import all %1").arg(keys.length) + api.tr });
        chooser.openFor(qsTr("The details from %1. Importing replaces what the field has now. Save afterwards.").arg(fromText) + api.tr,
                        entries, function(act) {
            var next = Object.assign({}, root.edits);
            var picked = act === "*" ? keys : [act];
            for (var k = 0; k < picked.length; k++)
                next[picked[k]] = all[picked[k]];
            root.keepPosition(function() { root.edits = next; });
            root.message = qsTr("%1 fields imported: Save changes to keep them.").arg(picked.length) + api.tr;
        });
    }

    // -- Library: hidden games and collections, Android sections -------------------

    property var hidden: Internal.settings.hiddenItems()   // { collections, games }
    property var kinds: Internal.settings.androidKinds()   // game key -> moved section
    property bool mergeAndroid: Internal.settings.mergeAndroid
    property bool libChanged: false      // hidden / moved / merged: read again on the way out
    // Android apps to import (AndroidAppPicker): on Android (and the test
    // environment's apps)
    readonly property bool appPickerAvailable: Qt.platform.os === "android" || Internal.settings.androidAppChoices().length > 0
    function appImportValue() {
        var n = Internal.settings.androidAppSelection().length;
        if (n === 0)
            return (Internal.settings.androidAppSelectionKnown() ? qsTr("none") : qsTr("every app")) + api.tr;
        return (n === 1 ? qsTr("1 app") : qsTr("%1 apps").arg(n)) + api.tr;
    }

    function isCollectionHidden(name) {
        return hidden.collections.indexOf(name) >= 0;
    }
    function hiddenGamesOf(name) {
        var out = [];
        for (var i = 0; i < hidden.games.length; i++) {
            if (hidden.games[i].collections.indexOf(name) >= 0)
                out.push(hidden.games[i]);
        }
        return out;
    }
    function isGameHidden(key) {
        for (var i = 0; i < hidden.games.length; i++) {
            if (hidden.games[i].path === key)
                return true;
        }
        return false;
    }
    function setCollectionHidden(name, hide) {
        keepPosition(function() {
            Internal.settings.setCollectionHidden(name, hide);
            hidden = Internal.settings.hiddenItems();
        });
        libChanged = true;
        message = hide ? qsTr("\"%1\" is hidden from every theme once you leave Library.").arg(name) + api.tr
                       : qsTr("\"%1\" comes back once you leave Library.").arg(name) + api.tr;
    }
    function setGameHidden(key, title, hide) {
        keepPosition(function() {
            Internal.settings.setGameHidden(key, title, [collName], hide);
            hidden = Internal.settings.hiddenItems();
        });
        libChanged = true;
        message = hide ? qsTr("\"%1\" is hidden from every theme once you leave Library.").arg(title) + api.tr
                       : qsTr("\"%1\" comes back once you leave Library.").arg(title) + api.tr;
    }
    // -- Launch commands: a list to pick from, a custom one at the bottom ---------

    property var choices: []          // the open collection's emulators
    property string choicesFor: ""
    // Android entries: the app a game opens, by name
    property var launchInfo: ({})     // the open game's { command, package }
    property var apps: []             // installed apps, read once
    function loadApps() {
        if (apps.length === 0)
            apps = Internal.settings.androidApps();
    }
    function packageOf(command) {
        var m = /-n\s+([\w.]+)\//.exec(String(command || ""));
        return m ? m[1] : "";
    }
    function appLabel(pkg) {
        if (!pkg)
            return game ? String(current("title") || game.title) : "";
        loadApps();
        for (var i = 0; i < apps.length; i++) {
            if (apps[i]["package"] === pkg)
                return apps[i].label;
        }
        return pkg;
    }
    function androidLaunchPicker(field) {
        loadApps();
        var currentCmd = String(current("launch") || "");
        var mark = function(text, on) { return on ? text + "   ✓" : text; };
        var entries = [];
        var own = game && game["package"] ? game["package"] : "";
        entries.push({ "act": "global", "text": mark((own ? qsTr("Default: %1").arg(appLabel(own))
                                                          : qsTr("Default: %1").arg(appLabel(launchInfo["package"]))) + api.tr,
                                                     currentCmd === "") });
        var list_apps = apps.slice().sort(function(a, b) { return root.byName(a.label, b.label); });
        for (var i = 0; i < list_apps.length; i++) {
            var app = list_apps[i];
            var cmd = Internal.settings.androidAppCommand(app.component);
            entries.push({ "act": "cmd", "command": cmd,
                           "text": mark(app.label + "   (" + app["package"] + ")", currentCmd !== "" && packageOf(currentCmd) === app["package"]) });
        }
        entries.push({ "act": "custom", "text": qsTr("Custom command...") + api.tr });
        chooser.openFor(field.label, entries, function(act, entry) {
            if (act === "global")
                root.setEdit("launch", "");
            else if (act === "cmd")
                root.setEdit("launch", entry.command);
            else if (act === "custom")
                fieldDialog.openFor(field);
        });
    }
    function launchPicker(field) {
        if (page === "game" && isAndroidCollection(collObj)) {
            androidLaunchPicker(field);
            return;
        }
        if (choicesFor !== collName) {
            choices = Internal.settings.emulatorChoices(collName, collDetails.shortname || "", collDetails.romRoot || "");
            choicesFor = collName;
        }
        var currentCmd = String(current("launch") || "");
        var entries = [];
        var mark = function(text, on) { return on ? text + "   ✓" : text; };
        if (page === "game") {
            entries.push({ "act": "global", "text": mark(qsTr("Default: %1").arg(collectionLaunchLabel) + api.tr, currentCmd === "") });
        }
        else if (collDetails.defaultLabel) {
            entries.push({ "act": "global", "text": mark(qsTr("Default: %1 (until you pick one)").arg(collDetails.defaultLabel) + api.tr, currentCmd === "") });
        }
        // the command your metadata had before Pegasus X changed it
        var original = Internal.settings.originalLaunch(collName, page === "game" ? (game.path || game.key) : "");
        if (original.known && original.command !== "")
            entries.push({ "act": "cmd", "command": original.command,
                           "text": mark(qsTr("Your metadata's command") + api.tr,
                                        currentCmd !== "" && sameCommand(original.command, currentCmd)) });
        var anyInstalled = false;
        for (var i = 0; i < choices.length; i++) {
            var c = choices[i];
            if (!c.installed)
                continue;
            anyInstalled = true;
            entries.push({ "act": "cmd", "command": c.command,
                           "text": mark(c.label + (c.custom ? qsTr(" · yours") + api.tr
                                                  : c.recommended ? qsTr(" · recommended") + api.tr : ""),
                                        currentCmd !== "" && sameCommand(c.command, currentCmd)) });
        }
        // a system the list doesn't know: the apps in Android's Emulators section
        if (!anyInstalled) {
            var emus = libraryEmulators();
            for (var e = 0; e < emus.length; e++)
                entries.push({ "act": "cmd", "command": emus[e].command,
                               "text": mark(emus[e].label + qsTr(" · Android emulator") + api.tr,
                                            currentCmd !== "" && sameCommand(emus[e].command, currentCmd)) });
        }
        for (var m = 0; m < choices.length; m++) {
            if (!choices[m].installed)
                entries.push({ "act": "cmd", "command": choices[m].command,
                               "text": mark(choices[m].label + qsTr(" · not installed") + api.tr,
                                            currentCmd !== "" && sameCommand(choices[m].command, currentCmd)) });
        }
        entries.push({ "act": "custom", "text": qsTr("Custom command... (and save it to this list)") + api.tr });
        var yours = choices.filter(function(x) { return x.custom; });
        if (yours.length > 0)
            entries.push({ "act": "forget", "text": qsTr("Remove one of yours from the list...") + api.tr });
        chooser.openFor(field.label, entries, function(act, entry) {
            if (act === "global")
                root.setEdit("launch", "");
            else if (act === "cmd")
                root.setEdit("launch", (root.page === "game" && entry.command === root.collectionLaunch) ? "" : entry.command);
            else if (act === "custom")
                fieldDialog.openFor(field);
            else if (act === "forget")
                root.forgetEmulator(yours);
        });
    }
    // the apps in Android's Emulators section (Settings > Library), opened with the game file
    function libraryEmulators() {
        loadApps();
        var out = [];
        var seen = {};
        var names = ["Android", "Android Games"];
        for (var n = 0; n < names.length; n++) {
            var list_in = Internal.settings.collectionGames(api.collections, names[n]);
            for (var i = 0; i < list_in.length; i++) {
                var e = list_in[i];
                if (kindOf(e) !== "Emulator" || !e["package"] || seen[e["package"]])
                    continue;
                seen[e["package"]] = true;
                for (var a = 0; a < apps.length; a++) {
                    if (apps[a]["package"] === e["package"]) {
                        out.push({ "label": e.title, "command": "am start --user 0 -n " + apps[a].component
                                   + " -a android.intent.action.VIEW -d {file.documenturi}" });
                        break;
                    }
                }
            }
        }
        return out;
    }
    // your own emulators: a name and a command, listed for the collection's
    // system (every collection of it), saved in Pegasus X's config
    function saveEmulator(label, command) {
        var error = Internal.settings.saveCustomEmulator(collName, collDetails.shortname || "", label, command, false);
        if (error !== "") {
            message = error;
            return;
        }
        choicesFor = "";  // read again
        setEdit("launch", (page === "game" && command === collectionLaunch) ? "" : command);
        message = qsTr("\"%1\" is in the emulator list of this system now.").arg(label) + api.tr;
    }
    function forgetEmulator(yours) {
        var entries = yours.map(function(x) { return { "act": "forget", "label": x.label, "text": x.label }; });
        chooser.openFor(qsTr("Remove which one?") + api.tr, entries, function(act, entry) {
            Internal.settings.saveCustomEmulator(root.collName, root.collDetails.shortname || "", entry.label, "", true);
            root.choicesFor = "";
            root.message = qsTr("\"%1\" is off the list.").arg(entry.label) + api.tr;
        });
    }
    // -- Scraping one game --------------------------------------------------------
    property bool scrapingGame: false
    // set while a page is filled in: the list's rows are made once at the end,
    // not again for every property set on the way (that's what made opening a
    // collection pause)
    property bool building: false
    function scrapeThisGame() {
        if (scrapingGame)
            return;
        var s = Internal.settings.scraperSettings();
        // the sources on offer: ScreenScraper and LaunchBox
        var sources = ["screenscraper", "launchbox"];
        if (sources.indexOf(s.source) < 0) {
            Internal.settings.setScraperSetting("source", "launchbox");
            s.source = "launchbox";
        }
        var names = { "screenscraper": "ScreenScraper", "launchbox": "LaunchboxDB" };
        var sourceName = names[s.source] || s.source;
        var lbReady = !!Internal.settings.launchBoxStatus().present;
        var sourceNote = s.source === "launchbox" && !lbReady ? qsTr(" (not downloaded yet: Scraper > Account settings)") + api.tr
                       : s.source === "screenscraper" && !Internal.settings.scraperHasScreenScraper() ? qsTr(" (not in this build yet: LaunchBox fills in)") + api.tr : "";
        chooser.openFor(qsTr("Scrape \"%1\" from %2").arg(current("title")).arg(sourceName + sourceNote) + api.tr, [
            { "act": "fill", "text": qsTr("Fill what's empty") + api.tr },
            { "act": "replace", "text": qsTr("Replace with what's found") + api.tr },
            { "act": "source", "text": qsTr("Scrape from: %1 ›").arg(sourceName) + api.tr },
            { "act": "options", "text": qsTr("Scraper options... (content, pictures, accounts)") + api.tr },
        ], function(act) {
            if (act === "source") {
                // a list of the sources to pick from; back to this pop-up after
                var entries = [];
                for (var i = 0; i < sources.length; i++) {
                    var src = sources[i];
                    var note = src === "launchbox" && !lbReady ? qsTr(" (not downloaded yet)") + api.tr
                             : src === "screenscraper" && !Internal.settings.scraperHasScreenScraper() ? qsTr(" (not in this build yet)") + api.tr : "";
                    entries.push({ "act": src, "text": (src === s.source ? "●  " : "○  ") + (names[src] || src) + note });
                }
                Qt.callLater(function() {
                    chooser.openFor(qsTr("Scrape from") + api.tr, entries, function(picked) {
                        if (picked)
                            Internal.settings.setScraperSetting("source", picked);
                        Qt.callLater(root.scrapeThisGame);
                    }, function() { Qt.callLater(root.scrapeThisGame); });
                });
                return;
            }
            if (act === "options") {
                // Pegasus X: Settings > Gaming > Scraper, on top of this game
                root.openScraper();
                return;
            }
            var error = Internal.settings.scrapeGame(root.game.obj, root.gameColl(), act === "replace");
            if (error !== "") {
                root.message = error;
                return;
            }
            root.keepPosition(function() { root.scrapingGame = true; });
            root.message = qsTr("Scraping \"%1\"...").arg(root.current("title")) + api.tr;
        });
    }
    Connections {
        target: Internal.settings
        function onScraperFinished(state) {
            // (the loaded games take what the scraper saves in place: no read on leaving)
            // only a scrape started from this game's page (Scrape this game)
            if (!root.scrapingGame)
                return;
            root.keepPosition(function() { root.scrapingGame = false; });
            if (state.saved > 0) {
                // the game was updated in place: its page shows what was saved now
                if (root.page === "game" && root.game && root.game.obj) {
                    // the game's removed-art list was updated with it
                    if (root.hiddenArtSaved[root.game.path] !== undefined) {
                        var hm = Object.assign({}, root.hiddenArtSaved);
                        delete hm[root.game.path];
                        root.hiddenArtSaved = hm;
                    }
                    var index = list.currentIndex;
                    root.openGame(root.game);
                    list.currentIndex = Math.min(index, list.count - 1);
                    list.positionViewAtIndex(list.currentIndex, ListView.Center);
                    root.missingMap[root.game.path] = root.missingOf(root.game.obj);
                    root.missingMapChanged();
                }
                root.message = qsTr("Scraped: %1").arg(state.result) + api.tr;
            }
            else {
                root.message = qsTr("Nothing saved: %1").arg(state.stopReason || state.result) + api.tr;
            }
        }
    }

    // starts a game with a command, to see that it works
    function testWith(command, entry) {
        if (!entry || command === "") {
            message = qsTr("Pick an emulator first.") + api.tr;
            return;
        }
        var error = Internal.settings.testEmulatorCommand(command, entry.path);
        message = error === "" ? qsTr("Started \"%1\".").arg(entry.title) + api.tr : error;
    }
    function sameCommand(a, b) {
        return String(a).replace(/\s+/g, " ").trim() === String(b).replace(/\s+/g, " ").trim();
    }

    // -- Pegasus X's data folder: picked art is copied there --------------------

    property string dataDir: Internal.settings.dataDir

    // ES-DE's list of Android emulators for each system (A updates it)
    property string emuListInfo: Internal.settings.emulatorListInfo()
    property bool emuListUpdating: false
    function updateEmulatorList() {
        if (emuListUpdating)
            return;
        emuListUpdating = true;
        keepPosition(function() { emuListInfo = qsTr("Downloading the latest from ES-DE...") + api.tr; });
        Internal.settings.updateEmulatorList();
    }
    Timer {
        running: true
        interval: 800
        onTriggered: {
            var age = Internal.settings.emulatorListAgeDays();
            if (age < 0 || age >= 7)
                root.updateEmulatorList();
        }
    }
    Connections {
        target: Internal.settings
        function onEmulatorListUpdated(ok, text) {
            root.emuListUpdating = false;
            root.keepPosition(function() { root.emuListInfo = text; });
            root.choicesFor = "";  // read again with the new list
        }
    }
    // Pegasus X: the community launch rules (GlazedBelmont's
    // es-de-android-custom-systems) in ES-DE/custom_systems: only when A is
    // pressed, never by itself; the Emulator list above is left alone
    property var customRules: Internal.settings.customRulesInfo()
    property bool customRulesUpdating: false
    function updateCustomRules() {
        if (customRulesUpdating)
            return;
        customRulesUpdating = true;
        keepPosition(function() {
            customRules = { "text": qsTr("checking GitHub...") + api.tr, "sub": customRules.sub, "warn": false };
        });
        Internal.settings.updateCustomRules();
    }
    Connections {
        target: Internal.settings
        function onCustomRulesUpdated(ok, text, detail) {
            root.customRulesUpdating = false;
            root.keepPosition(function() { root.customRules = { "text": text, "sub": detail, "warn": !ok }; });
            if (ok)
                root.choicesFor = "";  // read again with the new rules
        }
    }
    // the folder each kind of art goes in (ES-DE's names)
    readonly property var artDataFolders: ({
        "art:video": "videos", "art:screenshot": "screenshots", "art:titlescreen": "titlescreens",
        "art:fanart": "fanart", "art:box3d": "3dboxes", "art:box2d": "covers", "art:boxback": "backcovers",
        "art:physical": "physicalmedia", "art:miximage": "miximages", "art:logo": "marquees",
        "art:manual": "manuals", "cart:background": "system", "cart:logo": "system",
        "art:spine": "spines", "art:banner": "banners",
    })
    function storeArt(key, path) {
        if (dataDir === "")
            return path;
        var second = key.indexOf(p2) === 0;
        var plain = artBase(second ? key.substring(p2.length) : key);
        // named after the game's file, as the scraper names its files (an
        // Android app has no file: its title)
        var gameFile = (page === "game" && game && game.path && game.path.indexOf("android:") !== 0)
            ? String(game.path).split("/").pop().replace(/\.[^.]+$/, "") : "";
        var name = plain === "cart:background" ? "background"
                 : plain === "cart:logo" ? "logo"
                 : (gameFile || String(current("title") || (game ? game.title : "art")));
        var collShort = second ? (coll2Obj ? coll2Obj.shortName : "") : (collObj ? collObj.shortName : "");
        return Internal.settings.importArt(path, second ? coll2Name : gameColl(), artDataFolders[plain] || "art", name, collShort);
    }
    function pickDataFolder() {
        filePicker.pickFolders = true;
        filePicker.fileExtensions = [];
        filePicker.openAt(dataDir);
        filePicker.focus = true;
    }

    function isAndroidCollection(c) {
        if (!c)
            return false;
        var n = String(c.name).toLowerCase();
        var sn = String(c.shortName || "").toLowerCase();
        return n === "android" || n === "android games" || sn === "android" || sn === "androidgames";
    }
    function kindOf(g) {
        return kinds[g.key] || g.kind || "Game";
    }
    // what to do with an Android entry
    function androidActions(g) {
        var hiddenNow = isGameHidden(g.key);
        var k = kindOf(g);
        var entries = [ { "act": "edit", "text": qsTr("Edit details and art...") + api.tr },
                        { "act": hiddenNow ? "show" : "hide", "text": hiddenNow ? qsTr("Show it again") + api.tr : qsTr("Hide") + api.tr } ];
        if (k !== "Game") entries.push({ "act": "Game", "text": qsTr("Move to Games") + api.tr });
        if (k !== "Application") entries.push({ "act": "Application", "text": qsTr("Move to Apps") + api.tr });
        if (k !== "Emulator") entries.push({ "act": "Emulator", "text": qsTr("Move to Emulators") + api.tr });
        if (kinds[g.key]) entries.push({ "act": "auto", "text": qsTr("Back to automatic") + api.tr });
        chooser.openFor(g.title, entries, function(act) {
            if (act === "edit")
                root.openGame(g);
            else if (act === "hide" || act === "show")
                root.setGameHidden(g.key, g.title, act === "hide");
            else {
                var live = false;
                root.keepPosition(function() {
                    Internal.settings.setAndroidKind(g.key, act === "auto" ? "" : act);
                    root.kinds = Internal.settings.androidKinds();
                    // into its section now, themes and Emulators included
                    live = act !== "auto" && Internal.settings.applyAndroidKind(api.collections, g.obj, act);
                });
                if (live) {
                    if (root.coll2Name !== "")
                        g.coll = act === "Game" ? root.coll2Name : root.collName;
                    root.message = qsTr("\"%1\" moved.").arg(g.title) + api.tr;
                }
                else {
                    root.libChanged = true;
                    root.message = qsTr("\"%1\" moves once you leave Library.").arg(g.title) + api.tr;
                }
            }
        });
    }

    // -- What can be edited ------------------------------------------------------

    readonly property var gameFields: [
        { "key": "title", "label": qsTr("Title") + api.tr, "type": "text" },
        { "key": "developer", "label": qsTr("Developer") + api.tr, "type": "list", "picks": true },
        { "key": "publisher", "label": qsTr("Publisher") + api.tr, "type": "list", "picks": true },
        { "key": "genre", "label": qsTr("Genres") + api.tr, "type": "list", "picks": true },
        { "key": "description", "label": qsTr("Description") + api.tr, "type": "multi" },
        { "key": "launch", "label": qsTr("Emulator") + api.tr, "type": "command" },
        { "key": "release", "label": qsTr("Release date") + api.tr, "type": "date" },
        { "key": "players", "label": qsTr("Players") + api.tr, "type": "number" },
        { "key": "rating", "label": qsTr("Rating") + api.tr, "type": "rating" },
    ]
    readonly property var collectionFields: [
        { "key": "name", "label": qsTr("Name") + api.tr, "type": "text" },
        { "key": "shortname", "label": qsTr("Short name") + api.tr, "type": "text" },
        { "key": "launch", "label": qsTr("Emulator") + api.tr, "type": "command" },
    ]
    property var collDetails: ({})   // the open collection's own lines (launch, extensions, default)
    // Android with Merge off: Android Games is edited on the same page, its
    // keys start with p2 ("g:name", "g:cart:logo")
    readonly property string p2: "g:"
    property string coll2Name: ""
    property var coll2Obj: null
    property var coll2Details: ({})
    readonly property var coll2Fields: [
        { "key": "g:name", "label": qsTr("Name") + api.tr, "type": "text" },
        { "key": "g:shortname", "label": qsTr("Short name") + api.tr, "type": "text" },
    ]
    // -- Missing art: games without a box, logo, screenshot or video --------------
    property bool missingOnly: false
    property var missingMap: ({})    // game path -> ["box", "logo", ...]
    // what a game misses: "box" and "screenshot" count as missing art (as
    // Settings > Library counts it), "video" apart; "logo" is only listed
    function missingOf(obj) {
        var a = obj ? obj.assets : null;
        if (!a)
            return [];
        var out = [];
        var real = function(list) {
            for (var i = 0; i < list.length; i++)
                if (String(list[i]).indexOf("image://") !== 0) return true;
            return false;
        };
        if (!real(a.boxFrontList)) out.push("box");
        if (a.logoList.length === 0) out.push("logo");
        if (a.screenshotList.length === 0) out.push("screenshot");
        if (a.videoList.length === 0) out.push("video");
        return out;
    }
    function missingArt(list) { return list.indexOf("box") >= 0 || list.indexOf("screenshot") >= 0; }
    function missingVideo(list) { return list.indexOf("video") >= 0; }
    function missingText(list) {
        var names = { "box": qsTr("box") + api.tr, "logo": qsTr("logo") + api.tr, "screenshot": qsTr("screenshot") + api.tr, "video": qsTr("video") + api.tr };
        return list.map(function(k) { return names[k] || k; }).join(" · ");
    }
    // the open game, with what you picked (before the library is read again)
    function missingNow() {
        var out = [];
        if (!hasArt("art:box2d") && !hasArt("art:box3d")) out.push("box");
        if (!hasArt("art:logo")) out.push("logo");
        if (!hasArt("art:screenshot")) out.push("screenshot");
        if (!hasArt("art:video")) out.push("video");
        return out;
    }

    // the collection a game is saved in (on the Android page, Android or Android Games)
    function gameColl() {
        return (page === "game" && game && game.coll) ? game.coll : collName;
    }
    function isAndroidGamesCollection(c) {
        if (!c)
            return false;
        return String(c.name).toLowerCase() === "android games" || String(c.shortName || "").toLowerCase() === "androidgames";
    }
    function findCollection(test) {
        for (var i = 0; i < api.collections.count; i++) {
            var c = api.collections.get(i);
            if (test(c))
                return c;
        }
        return null;
    }
    property var gameCommands: ({})  // game path -> its own launch command
    // the command a game uses when it has none of its own
    readonly property string collectionLaunch: {
        var own = (page === "collection" && ("launch" in edits)) ? edits["launch"]
                : ("launch" in savedColl) ? savedColl["launch"] : (collDetails.launch || "");
        return own !== "" ? own : (collDetails.defaultCommand || "");
    }
    property var savedColl: ({})     // the collection's values saved this time
    // what the collection launches with, by name: "GameNative"
    readonly property string collectionLaunchLabel: {
        var own = (page === "collection" && ("launch" in edits)) ? edits["launch"]
                : ("launch" in savedColl) ? savedColl["launch"] : (collDetails.launch || "");
        if (own === "")
            return collDetails.defaultLabel ? collDetails.defaultLabel : qsTr("none set") + api.tr;
        for (var i = 0; i < choices.length; i++) {
            if (sameCommand(choices[i].command, own))
                return choices[i].label;
        }
        return qsTr("the collection's custom command") + api.tr;
    }
    // The names XboxOSv2's media carousel uses: editor key, label, the
    // Assets list it's read from, the metadata key it's written to, and for
    // the two boxes sharing one Pegasus slot, which of them ("3d" / "2d").
    // The files can sit in any folder Pegasus X knows (ES-DE, Skraper, ...).
    readonly property var artKinds: [
        ["art:video", qsTr("Videos") + api.tr, "videoList", "assets.video", ""],
        ["art:screenshot", qsTr("Screenshot") + api.tr, "screenshotList", "assets.screenshot", ""],
        ["art:titlescreen", qsTr("Title Screen") + api.tr, "titlescreenList", "assets.titlescreen", ""],
        ["art:fanart", qsTr("Fanart") + api.tr, "backgroundList", "assets.background", ""],
        ["art:box3d", qsTr("3D Box") + api.tr, "boxFrontList", "assets.box_front", "3d"],
        ["art:box2d", qsTr("2D Box") + api.tr, "boxFrontList", "assets.box_front", "2d"],
        ["art:boxback", qsTr("Back Box") + api.tr, "boxBackList", "assets.box_back", ""],
        ["art:physical", qsTr("Physical Media") + api.tr, "cartridgeList", "assets.cartridge", ""],
        ["art:miximage", qsTr("Miximage") + api.tr, "steamList", "assets.steam", ""],
        ["art:logo", qsTr("Logo") + api.tr, "logoList", "assets.logo", ""],
        // two more kinds some Pegasus themes use
        ["art:spine", qsTr("Box Spine") + api.tr, "boxSpineList", "assets.box_spine", ""],
        ["art:banner", qsTr("Banner") + api.tr, "bannerList", "assets.banner", ""],
        ["art:manual", qsTr("Manual") + api.tr, "", "x-manual", ""],
    ]
    // as Pegasus X tells them apart: "3dboxes", "3D Boxes", "box-3d"...
    function is3d(path) {
        var plain = String(path).toLowerCase().replace(/[^a-z0-9]/g, "");
        return /3dbox|box3d|3dcover|cover3d/.test(plain);
    }
    property var origSlots: ({})  // metadata key -> every file the game has there now
    // every file of a kind has its own key: "art:screenshot#0", "art:screenshot#1"
    function artBase(key) {
        var s = String(key);
        var at = s.indexOf("#");
        return at < 0 ? s : s.substring(0, at);
    }
    function artKind(key) {
        var base = artBase(key);
        for (var i = 0; i < artKinds.length; i++) {
            if (artKinds[i][0] === base)
                return artKinds[i];
        }
        return null;
    }
    // an imported Android app (first file android:<package>): its logo slot
    // is its "Icon", and shows the app's launcher icon (the same image as
    // assets.tile) until you pick a logo. Only shown: the icon is never
    // put in edits, so it's never written to metadata or assets.logo
    function androidIconOf(key) {
        if (page !== "game" || artBase(key) !== "art:logo" || !game
                || String(game.path || "").indexOf("android:") !== 0)
            return "";
        return "image://androidicons/" + String(game.path).substring(8);
    }
    function artLabel(kind) {
        return (kind[0] === "art:logo" && androidIconOf(kind[0]) !== "") ? qsTr("Icon") + api.tr : kind[1];
    }
    // the keys of one kind, in order (files the game has, and ones you added)
    function artKeysOf(base) {
        var found = {};
        var maps = [orig, saved, edits];
        for (var m = 0; m < maps.length; m++) {
            for (var k in maps[m]) {
                if (k.indexOf(base + "#") === 0)
                    found[k] = true;
            }
        }
        return Object.keys(found).sort(function(a, b) {
            return parseInt(a.substring(base.length + 1), 10) - parseInt(b.substring(base.length + 1), 10);
        });
    }
    function hasArt(base) {
        var keys = artKeysOf(base);
        for (var i = 0; i < keys.length; i++) {
            if (current(keys[i]) !== "")
                return true;
        }
        return false;
    }
    function artFilter(key) {
        key = artBase(key);
        if (key === "art:video")
            return [".mp4", ".webm", ".mkv", ".avi", ".mov"];
        if (key === "art:manual")
            return [".pdf", ".cbz", ".cbr", ".jpg", ".png"];
        return [".png", ".jpg", ".jpeg", ".webp", ".gif", ".bmp", ".svg"];
    }

    // -- Values --------------------------------------------------------------------

    function current(key) {
        if (key in edits) return edits[key];
        if (key in saved) return saved[key];
        return orig[key] !== undefined ? orig[key] : "";
    }
    function same(a, b) {
        return JSON.stringify(a) === JSON.stringify(b);
    }
    function setEdit(key, value) {
        var next = Object.assign({}, edits);
        var base = (key in saved) ? saved[key] : (orig[key] !== undefined ? orig[key] : "");
        if (same(value, base))
            delete next[key];
        else
            next[key] = value;
        keepPosition(function() { edits = next; });
    }
    function undoEdit(key) {
        if (!(key in edits))
            return false;
        var next = Object.assign({}, edits);
        delete next[key];
        keepPosition(function() { edits = next; });
        return true;
    }
    function shown(field, value) {
        if (Array.isArray(value))
            return value.join(", ");
        var text = String(value || "");
        if (field && field.type === "multi")
            text = text.split("\n")[0];
        return text;
    }
    function localPath(url) {
        var s = String(url || "");
        // "?v=<time>": added to a file written over, so themes read it again
        s = s.replace(new RegExp("[?]v=[0-9]+$"), "");
        if (s.indexOf("file://") === 0)
            s = decodeURIComponent(s.substring(7));
        return s;
    }
    function fileName(path) {
        var s = String(path || "");
        return s.substring(s.lastIndexOf("/") + 1);
    }
    function sourceLabel(source) {
        if (source === "user") return qsTr("Game directory") + api.tr;
        if (source === "esde") return qsTr("ES-DE") + api.tr;
        return qsTr("Pegasus") + api.tr;
    }
    function byName(a, b) {
        var x = String(a).toLowerCase(), y = String(b).toLowerCase();
        return x < y ? -1 : (x > y ? 1 : 0);
    }

    function readGame(g) {
        var o = {};
        o["title"] = g.title;
        o["developer"] = (g.developerList || []).slice();
        o["publisher"] = (g.publisherList || []).slice();
        o["genre"] = (g.genreList || []).filter(function(x) {
            var l = String(x).toLowerCase();
            return l !== "application" && l !== "emulator";
        });
        o["release"] = (g.release && !isNaN(g.release.getTime())) ? Qt.formatDate(g.release, "yyyy-MM-dd") : "";
        // (a players line of 1 is a value too: playersSet; no line reads as 1, shown empty)
        o["players"] = (g.playersSet || g.players > 1) ? String(g.players) : "";
        o["rating"] = g.rating > 0 ? Math.round(g.rating * 100) + "%" : "";
        // one text: the description, else the summary
        o["description"] = g.description || g.summary || "";
        o["launch"] = gameCommands[game.path] || "";
        var slots = {};
        for (var i = 0; i < artKinds.length; i++) {
            var kind = artKinds[i];
            var files = [];
            if (kind[2] !== "")
                files = (g.assets && g.assets[kind[2]]) ? Array.prototype.slice.call(g.assets[kind[2]]) : [];
            else if (g.extra && g.extra.manual)
                files = Array.isArray(g.extra.manual) ? g.extra.manual.slice() : [g.extra.manual];
            files = files.map(function(f) { return root.localPath(f); });
            slots[kind[3]] = files;
            // one file of each kind (the boxes: one 2D, one 3D)
            for (var j = 0; j < files.length; j++) {
                if (kind[4] === "3d" && !is3d(files[j])) continue;
                if (kind[4] === "2d" && is3d(files[j])) continue;
                o[kind[0] + "#0"] = files[j];
                break;
            }
        }
        origSlots = slots;
        return o;
    }
    function readCollection(c) {
        var o = {
            "name": c.name,
            "shortname": collDetails.shortname || c.shortName || "",
            "extensions": collDetails.extensions || "",
            "launch": collDetails.launch || "",
            // the system tile's art, read by themes (XboxOSv2's tiles use it)
            "cart:background": localPath(c.assets ? c.assets.background : ""),
            "cart:logo": localPath(c.assets ? c.assets.logo : ""),
        };
        if (coll2Obj) {
            o[p2 + "name"] = coll2Obj.name;
            o[p2 + "shortname"] = coll2Details.shortname || coll2Obj.shortName || "";
            o[p2 + "cart:background"] = localPath(coll2Obj.assets ? coll2Obj.assets.background : "");
            o[p2 + "cart:logo"] = localPath(coll2Obj.assets ? coll2Obj.assets.logo : "");
        }
        return o;
    }

    // -- Pages -----------------------------------------------------------------------

    readonly property var collections: {
        var out = [];
        var seen = {};
        // Android Games is on Android's page whenever both are in the library
        // (the Merge switch changes that once you leave Library)
        var android = findCollection(function(x) { return isAndroidCollection(x) && !isAndroidGamesCollection(x); });
        var androidGames = android ? findCollection(isAndroidGamesCollection) : null;
        for (var i = 0; i < api.collections.count; i++) {
            var c = api.collections.get(i);
            seen[c.name] = true;
            if (androidGames && c === androidGames)
                continue;  // on Android's page
            var n = c.games.count + ((androidGames && c === android) ? androidGames.games.count : 0);
            out.push({ "name": c.name, "count": n, "obj": c, "loaded": true });
        }
        // hidden ones aren't in the library any more
        for (var h = 0; h < hidden.collections.length; h++) {
            if (!seen[hidden.collections[h]])
                out.push({ "name": hidden.collections[h], "count": 0, "obj": null, "loaded": false });
        }
        out.sort(function(a, b) { return root.byName(a.name, b.name); });
        return out;
    }

    function openCollection(entry) {
        if (!entry.loaded) {
            chooser.openFor(qsTr("\"%1\" is hidden.").arg(entry.name) + api.tr,
                [ { "act": "show", "text": qsTr("Show it again") + api.tr },
                  { "act": "stay", "text": qsTr("Keep it hidden") + api.tr } ],
                function(act) { if (act === "show") root.setCollectionHidden(entry.name, false); });
            return;
        }
        var t0 = Date.now();
        building = true;
        collName = entry.name;
        collObj = entry.obj;
        // Android, Merge off: Android Games too, on this page
        var second = (isAndroidCollection(entry.obj) && !isAndroidGamesCollection(entry.obj))
            ? findCollection(isAndroidGamesCollection) : null;
        coll2Obj = second;
        coll2Name = second ? second.name : "";
        coll2Details = second ? Internal.settings.collectionDetails(second.name) : ({});
        var tag = function(list_in, name) {
            for (var t = 0; t < list_in.length; t++)
                list_in[t].coll = name;
            return list_in;
        };
        var list_games = tag(Internal.settings.collectionGames(api.collections, entry.name), entry.name);
        if (second)
            list_games = list_games.concat(tag(Internal.settings.collectionGames(api.collections, second.name), second.name));
        list_games.sort(function(a, b) { return root.byName(a.title, b.title); });
        var miss = {};
        for (var mi = 0; mi < list_games.length; mi++)
            miss[list_games[mi].path] = missingOf(list_games[mi].obj);
        missingMap = miss;
        missingOnly = false;
        games = list_games;
        savedTitles = {};
        savedColl = {};
        collDetails = Internal.settings.collectionDetails(entry.name);
        themeArt = Internal.settings.themeSystemArt(entry.name, collDetails.shortname || entry.obj.shortName || "");
        coll2ThemeArt = second ? Internal.settings.themeSystemArt(second.name, coll2Details.shortname || second.shortName || "") : ({});
        choices = Internal.settings.emulatorChoices(entry.name, collDetails.shortname || "", collDetails.romRoot || "");
        choicesFor = entry.name;
        var cmds = Internal.settings.gameEmulators(entry.name);
        if (second) {
            var cmds2 = Internal.settings.gameEmulators(second.name);
            for (var ck in cmds2)
                cmds[ck] = cmds2[ck];
        }
        gameCommands = cmds;
        orig = readCollection(entry.obj);
        saved = {};
        edits = {};
        loc = Internal.settings.metadataLocation(entry.name, "");
        message = "";
        page = "collection";
        building = false;
        list.currentIndex = 1;
        list.positionViewAtBeginning();
        console.log("[timing] Library: collection \"" + entry.name + "\" (" + list_games.length + " games) opened in " + (Date.now() - t0) + " ms");
    }
    // Pegasus X: straight to one game (Library > Genres): its collection is
    // opened under it, and Back from the game returns to Genres
    property bool directGame: false
    function openGameDirect(obj) {
        if (!obj)
            return;
        var colls = obj.collections;
        // Android Games is on Android's page (as in the collection list)
        var android = findCollection(function(x) { return isAndroidCollection(x) && !isAndroidGamesCollection(x); });
        for (var c = 0; colls && c < colls.count; c++) {
            var cobj = colls.get(c);
            var name = (android && isAndroidGamesCollection(cobj)) ? android.name : cobj.name;
            for (var e = 0; e < collections.length; e++) {
                if (collections[e].loaded && collections[e].name === name) {
                    openCollection(collections[e]);
                    for (var g = 0; g < games.length; g++) {
                        if (games[g].obj === obj) {
                            directGame = true;
                            openGame(games[g]);
                            return;
                        }
                    }
                }
            }
        }
    }
    function openGame(entry) {
        building = true;
        raExtra = null;
        raHashes = null;
        game = entry;
        launchInfo = isAndroidCollection(collObj) ? Internal.settings.gameLaunchInfo(entry.obj) : ({});
        orig = readGame(entry.obj);
        saved = {};
        edits = {};
        loc = Internal.settings.metadataLocation(entry.coll || collName, entry.path || entry.key);
        message = "";
        page = "game";
        building = false;
        list.currentIndex = 1;
        list.positionViewAtBeginning();
    }
    // back one page; with unsaved changes, asks first
    function back(force) {
        // Needs your check's system search: a list being saved stops; the
        // results go back to the systems, the systems to Needs your check
        if (page === "lbsystems" && lbSaving) {
            stopSystemSave();
            return;
        }
        if (page === "lbresults") {
            page = "lbsystems";
            message = "";
            selectSystemRow();
            return;
        }
        if (page === "lbsystems") {
            var entryPath = lbEntry ? lbEntry.path : "";
            page = "review";
            message = "";
            reviews = Internal.settings.reviewList();
            for (var rv = 0; rv < list.rows.length; rv++) {
                if (list.rows[rv].kind === "reviewgame" && list.rows[rv].entry.path === entryPath) {
                    list.currentIndex = rv;
                    list.positionViewAtIndex(rv, ListView.Center);
                }
            }
            return;
        }
        if (dirty && !force) {
            chooser.openFor(qsTr("Save your changes to \"%1\"?").arg(page === "game" ? current("title") : collName) + api.tr, [
                { "act": "save", "text": qsTr("Save") + api.tr },
                { "act": "discard", "text": qsTr("Don't save") + api.tr },
                { "act": "stay", "text": qsTr("Keep editing") + api.tr },
            ], function(act) {
                if (act === "save") {
                    if (root.save())
                        root.back(true);
                }
                else if (act === "discard") {
                    root.back(true);
                }
            });
            return;
        }
        if (page === "ramatches") {
            building = true;
            message = "";
            page = "collection";
            building = false;
            for (var r = 0; r < list.rows.length; r++) {
                if (list.rows[r].kind === "ramatchlist") {
                    list.currentIndex = r;
                    list.positionViewAtIndex(r, ListView.Center);
                    break;
                }
            }
            return;
        }
        building = true;
        edits = {};
        message = "";
        if (page === "game" && directGame) {
            // back to Genres (the genre's games), over Library's first page
            directGame = false;
            building = false;
            page = "collection";
            back();
            for (var gr = 0; gr < list.rows.length; gr++) {
                if (list.rows[gr].kind === "genres") {
                    list.currentIndex = gr;
                    list.positionViewAtIndex(gr, ListView.Center);
                }
            }
            genres.focus = true;
            genres.refresh();
            return;
        }
        if (page === "game") {
            var path = game ? game.path : "";
            page = "collection";
            orig = readCollection(collObj);
            saved = savedColl;
            loc = Internal.settings.metadataLocation(collName, "");
            building = false;
            for (var i = 0; i < list.rows.length; i++) {
                if (list.rows[i].kind === "game" && list.rows[i].game.path === path) {
                    list.currentIndex = i;
                    list.positionViewAtIndex(i, ListView.Center);
                    return;
                }
            }
            return;
        }
        building = false;
        if (page === "hidden" || page === "review") {
            var wanted = page === "hidden" ? "hiddenlist" : "review";
            page = "collections";
            refreshStatus();
            for (var k = 0; k < list.rows.length; k++) {
                if (list.rows[k].kind === wanted) {
                    list.currentIndex = k;
                    list.positionViewAtIndex(k, ListView.Center);
                    break;
                }
            }
            return;
        }
        if (page === "collection") {
            var name = collName;
            page = "collections";
            collName = "";
            coll2Name = "";
            coll2Obj = null;
            for (var j = 0; j < list.rows.length; j++) {
                if (list.rows[j].text === name) {
                    list.currentIndex = j;
                    list.positionViewAtIndex(j, ListView.Center);
                    return;
                }
            }
            list.currentIndex = 0;
            return;
        }
        Internal.settings.libraryOpen = false;
        if (anySaved || (libChanged && libState() !== libStart))
            Internal.settings.reloadLibrary();
        root.close();
    }

    // edits -> what's written: art goes back into its slot's whole list,
    // replacing only the file that was shown (the others, eg. more
    // screenshots, stay)
    // art you removed: "<kind>|<file>", kept in the game's entry so the file
    // stays out even when another metadata file (eg. an ES-DE import, or a
    // media folder) lists it too
    function hiddenArtNow() {
        var list = [];
        if (game && game.obj && game.obj.extra && game.obj.extra["pegasusx-hidden-art"]) {
            var had = game.obj.extra["pegasusx-hidden-art"];
            list = Array.isArray(had) ? had.slice() : [String(had)];
        }
        if (game && hiddenArtSaved[game.path])
            list = hiddenArtSaved[game.path].slice();
        return list;
    }
    property var hiddenArtSaved: ({})   // game path -> its list, saved this time
    function toChanges() {
        var out = {};
        var slots = {};
        var hiddenArt = hiddenArtNow();
        var hiddenBefore = JSON.stringify(hiddenArt);
        for (var key in edits) {
            if (key.indexOf("art:") !== 0) {
                out[key] = edits[key];
                continue;
            }
            var kind = artKind(key);
            if (!kind)
                continue;
            var slot = kind[3];
            slots[slot] = true;
            var before = (key in saved) ? saved[key] : orig[key];
            var value = edits[key];
            if (kind[3].indexOf("assets.") === 0) {
                var kindName = kind[3].substring(7);
                // a file you pick again comes back
                if (value !== "")
                    hiddenArt = hiddenArt.filter(function(h) { return h !== kindName + "|" + value; });
                // the one it replaces, or that you removed, stays out
                if (before && value !== before && String(before).indexOf("image://") !== 0
                        && hiddenArt.indexOf(kindName + "|" + before) < 0)
                    hiddenArt.push(kindName + "|" + before);
            }
        }
        // one file of each kind: the slot is what its kinds have now (the
        // front box: the 2D one, then the 3D one); the file it replaces goes
        for (var s in slots) {
            var files = [];
            for (var ki = 0; ki < artKinds.length; ki++) {
                if (artKinds[ki][3] !== s)
                    continue;
                var now = current(artKinds[ki][0] + "#0");
                if (now !== "" && String(now).indexOf("image://") !== 0)
                    files.push(now);
            }
            if (s === "assets.box_front")
                files.sort(function(a, b) { return (root.is3d(a) ? 1 : 0) - (root.is3d(b) ? 1 : 0); });
            out[s] = files;
        }
        if (JSON.stringify(hiddenArt) !== hiddenBefore)
            out["x-pegasusx-hidden-art"] = hiddenArt;
        // one text: a new description replaces the summary too
        if ("description" in out)
            out["summary"] = "";
        return out;
    }

    // the collection's art keys as written in its metadata
    readonly property var collectionArt: [
        ["cart:background", qsTr("Tile background") + api.tr, "assets.background"],
        ["cart:logo", qsTr("Logo") + api.tr, "assets.logo"],
    ]
    // prefix "": the open collection's changes; p2: Android Games'
    function collectionChanges(prefix) {
        var out = {};
        for (var key in edits) {
            var mine = prefix !== "" ? key.indexOf(prefix) === 0 : key.indexOf(p2) !== 0;
            if (!mine)
                continue;
            var plain = key.substring(prefix.length);
            var mapped = plain;
            for (var i = 0; i < collectionArt.length; i++) {
                if (collectionArt[i][0] === plain)
                    mapped = collectionArt[i][2];
            }
            out[mapped] = edits[key];
        }
        return out;
    }

    function save() {
        if (!dirty)
            return true;
        var error = "";
        if (page === "game") {
            // the loaded game is changed in place too: themes show it at once, no read needed
            error = Internal.settings.saveGameMetadata(gameColl(), game.path || game.key, current("title"), toChanges(), game.obj);
        }
        else {
            var mainChanges = collectionChanges("");
            if (Object.keys(mainChanges).length > 0)
                error = Internal.settings.saveCollectionMetadata(collName, mainChanges);
            var secondChanges = coll2Name !== "" ? collectionChanges(p2) : {};
            if (error === "" && Object.keys(secondChanges).length > 0)
                error = Internal.settings.saveCollectionMetadata(coll2Name, secondChanges);
        }
        if (error !== "") {
            message = error;
            return false;
        }
        var written = toChanges();
        var slotsNow = Object.assign({}, origSlots);
        for (var w in written) {
            if (w.indexOf("assets.") === 0 || w === "x-manual")
                slotsNow[w] = written[w];
        }
        origSlots = slotsNow;
        var merged = Object.assign({}, saved);
        for (var key in edits)
            merged[key] = edits[key];
        if (page === "game" && ("x-pegasusx-hidden-art" in written)) {
            var hiddenMap = Object.assign({}, hiddenArtSaved);
            hiddenMap[game.path] = written["x-pegasusx-hidden-art"];
            hiddenArtSaved = hiddenMap;
        }
        var where = loc.file || "";
        keepPosition(function() {
            saved = merged;
            edits = {};
            if (page === "game") {
                var missNow = Object.assign({}, missingMap);
                missNow[game.path] = root.missingNow();
                missingMap = missNow;
                var titles = Object.assign({}, savedTitles);
                titles[game.path] = root.current("title");
                savedTitles = titles;
                if ("launch" in merged) {
                    var cmds = Object.assign({}, gameCommands);
                    cmds[game.path] = merged["launch"];
                    gameCommands = cmds;
                    // the game uses it right away
                    Internal.settings.setLiveLaunchCommand(game.obj, merged["launch"] !== "" ? merged["launch"] : root.collectionLaunch);
                }
            }
            else {
                savedColl = merged;
                if ("name" in merged)
                    collName = merged["name"];
                if ((p2 + "name") in merged)
                    coll2Name = merged[p2 + "name"];
                if ("launch" in merged) {
                    // the collection's games without their own use it right away
                    for (var gi = 0; gi < games.length; gi++) {
                        if (!gameCommands[games[gi].path])
                            Internal.settings.setLiveLaunchCommand(games[gi].obj, root.collectionLaunch);
                    }
                }
            }
        });
        // a collection's name, short name or extensions: only a read gives
        // themes the renamed collection (its emulator was applied above)
        var renamed = page !== "game" && (("name" in merged) || ("shortname" in merged) || ("extensions" in merged)
                                          || ((p2 + "name") in merged));
        if (renamed)
            anySaved = true;
        message = (renamed ? qsTr("Saved in %1. Every theme shows it once you leave Library.") : qsTr("Saved in %1. Themes show it right away."))
            .arg(where.split("/").slice(-2).join("/")) + api.tr;
        loc = Internal.settings.metadataLocation(gameColl(), page === "game" ? (game.path || game.key) : "");
        return true;
    }

    // keeps the selected row when the rows are rebuilt
    function keepPosition(change) {
        var index = list.currentIndex;
        var y = list.contentY;
        change();
        list.currentIndex = index;
        list.contentY = y;
    }

    Keys.onPressed: {
        if (event.isAutoRepeat)
            return;
        if (api.keys.isCancel(event)) {
            event.accepted = true;
            root.back(false);
        }
    }

    PegasusUtils.HorizontalSwipeArea {
        anchors.fill: parent
        onSwipeRight: root.back(false)
    }
    MouseArea {
        anchors.fill: parent
        acceptedButtons: Qt.RightButton
        onClicked: root.back(false)
    }

    ScreenHeader {
        id: header
        text: (page === "collections" ? qsTr("Settings > Library")
             : page === "hidden" ? qsTr("Library > Hidden")
             : page === "review" ? qsTr("Library > Needs your check")
             : page === "lbsystems" ? qsTr("Needs your check > Search a system")
             : page === "lbresults" ? qsTr("Needs your check > %1").arg(root.lbPlatform)
             : page === "ramatches" ? qsTr("%1 > RetroAchievements").arg(root.collName)
             : page === "collection" ? qsTr("Library > %1").arg(root.collName)
             : qsTr("%1 > %2").arg(root.collName).arg(root.current("title"))) + api.tr
        z: 2
    }


    ListView {
        id: list

        anchors.top: header.bottom
        anchors.bottom: messageBar.top
        // a game's or a collection's page: the list on the left, its art beside it
        x: artPreview.split ? parent.width * 0.05 : (parent.width - width) / 2
        width: artPreview.split ? parent.width * 0.5 : parent.width * 0.7
        clip: true
        focus: true

        highlightRangeMode: ListView.ApplyRange
        preferredHighlightBegin: height * 0.3
        preferredHighlightEnd: height * 0.7
        // Pegasus X: focus moves at once (no slide to catch up with a held D-pad)
        highlightMoveDuration: 0

        readonly property var rows: {
            if (root.building)
                return [];
            var out = [];
            var i;
            if (root.page === "collections") {
                // how the library is doing first, then the collections, then the options
                var st = root.status || {};
                var nReview = root.reviews.length;
                out.push({ "kind": "section", "text": qsTr("Your library · %1 games").arg(st.games || 0) + api.tr });

                out.push({ "kind": "complete", "text": qsTr("Complete my library") + api.tr, "sub": " " });
                out.push({ "kind": "review", "text": qsTr("Needs your check") + api.tr,
                           "value": nReview === 1 ? qsTr("1 game") + api.tr : qsTr("%1 games").arg(nReview) + api.tr,
                           "warn": nReview > 0, "muted": nReview === 0 });
                out.push({ "kind": "genres", "text": qsTr("Metadata") + api.tr,
                           "value": qsTr("genres, publishers, developers") + api.tr });
                out.push({ "kind": "section", "text": qsTr("Collections") + api.tr });
                var perColl = st.collections || {};
                for (i = 0; i < root.collections.length; i++) {
                    var c = root.collections[i];
                    var hiddenHere = root.hiddenGamesOf(c.name).length;
                    var collHidden = root.isCollectionHidden(c.name);
                    var missingArt = perColl[c.name] || 0;
                    var count = (c.count === 1 ? qsTr("1 game") : qsTr("%1 games").arg(c.count)) + api.tr
                        + (hiddenHere > 0 ? qsTr(" · %1 hidden").arg(hiddenHere) + api.tr : "");
                    out.push({ "kind": "coll", "text": c.name, "coll": c, "hidden": collHidden,
                               "value": collHidden ? qsTr("Hidden") + api.tr
                                      : !c.loaded ? count
                                      : count + " · " + (missingArt > 0 ? qsTr("%1 missing art").arg(missingArt) : qsTr("all art")) + api.tr,
                               "warn": !collHidden && c.loaded && missingArt > 0,
                               "done": !collHidden && c.loaded && missingArt === 0 && c.count > 0 });
                }
                out.push({ "kind": "section", "text": qsTr("Options") + api.tr });
                var hiddenCount = root.hidden.collections.length + root.hidden.games.length;
                out.push({ "kind": "hiddenlist", "text": qsTr("Hidden games and collections") + api.tr,
                           "value": hiddenCount > 0 ? qsTr("%1 hidden").arg(hiddenCount) + api.tr : qsTr("none") + api.tr,
                           "muted": hiddenCount === 0 });
                if (root.appPickerAvailable)
                    out.push({ "kind": "appimport", "text": qsTr("App Importer...") + api.tr, "value": root.appImportValue() });
                out.push({ "kind": "emulist", "text": qsTr("Emulator list") + api.tr, "value": root.emuListInfo });
                out.push({ "kind": "customrules", "text": qsTr("Update custom emulator rules") + api.tr,
                           "value": root.customRules.text || "", "sub": root.customRules.sub || "",
                           "warn": !!root.customRules.warn });
                out.push({ "kind": "datadir", "text": qsTr("Scraped Art Folder") + api.tr,
                           "value": root.dataDir, "muted": false });
                var hk = root.housekeeping || {};
                var hkWait = hk.goneGames === undefined;  // still being checked in the background
                out.push({ "kind": "cleanup", "text": qsTr("Clean up deleted games") + api.tr,
                           "value": hkWait ? qsTr("checking...") + api.tr
                                  : (hk.goneGames || 0) > 0 ? qsTr("%1 games, %2 pictures").arg(hk.goneGames).arg(hk.goneFiles) + api.tr : qsTr("nothing to clean") + api.tr,
                           "warn": (hk.goneGames || 0) > 0, "muted": (hk.goneGames || 0) === 0 });
                out.push({ "kind": "backups", "text": qsTr("Clear backups") + api.tr,
                           "value": hkWait ? qsTr("checking...") + api.tr
                                  : (hk.backupFiles || 0) > 0 ? qsTr("%1 files, %2 MB").arg(hk.backupFiles).arg((hk.backupMB || 0).toFixed(1)) + api.tr : qsTr("none") + api.tr,
                           "muted": (hk.backupFiles || 0) === 0 });
                return out;
            }
            if (root.page === "review") {
                out.push({ "kind": "section", "text": root.reviews.length > 0
                    ? (root.reviews.length === 1 ? qsTr("1 game: the closest match wasn't sure enough to use by itself")
                       : qsTr("%1 games: the closest match wasn't sure enough to use by itself").arg(root.reviews.length)) + api.tr
                    : qsTr("Nothing to check") + api.tr });
                for (i = 0; i < root.reviews.length; i++) {
                    var e = root.reviews[i];
                    out.push({ "kind": "reviewgame", "text": e.title, "entry": e,
                               "sub": e.closest ? qsTr("Closest: %1").arg(e.closest) + api.tr + (e.info ? " · " + e.info : "")
                                                : qsTr("No match found") + api.tr,
                               "value": e.closest ? (e.score || 0) + "%" : "—",
                               "warn": !!e.closest, "muted": !e.closest });
                }
                return out;
            }
            if (root.page === "lbsystems") {
                out.push({ "kind": "section", "text": qsTr("Search a LaunchboxDB system for \"%1\"").arg(root.lbEntry ? root.lbEntry.title : "") + api.tr });
                if (root.lbSaving) {
                    var ls = root.lbState || {};
                    out.push({ "kind": "info", "text": qsTr("Saving %1's list").arg(root.lbPlatform) + api.tr,
                               "value": (ls.stage === "downloading" ? qsTr("downloading... %1%") : qsTr("reading... %1%")).arg(ls.progress || 0) + api.tr });
                    out.push({ "kind": "lbstop", "text": qsTr("Stop") + api.tr, "value": "" });
                    return out;
                }
                for (i = 0; i < root.lbPlatforms.length; i++) {
                    var lp = root.lbPlatforms[i];
                    out.push({ "kind": "lbsystem", "text": lp.name,
                               "value": lp.saved ? qsTr("%1 games").arg(lp.games) + api.tr
                                                 : qsTr("%1 games · about %2 MB to save").arg(lp.games).arg(Math.max(1, Math.round(lp.games * 1.7 / 1024))) + api.tr,
                               "muted": !lp.saved });
                }
                return out;
            }
            if (root.page === "lbresults") {
                out.push({ "kind": "section", "text": qsTr("\"%1\" on %2").arg(root.lbEntry ? root.lbEntry.title : "").arg(root.lbPlatform) + api.tr });
                if (root.lbResults.length === 0)
                    out.push({ "kind": "info", "text": qsTr("No match on this system.") + api.tr, "value": "" });
                for (i = 0; i < root.lbResults.length; i++) {
                    var lr = root.lbResults[i];
                    out.push({ "kind": "lbpick", "text": lr.name, "pick": lr, "value": lr.info + " · " + lr.score + "%" });
                }
                return out;
            }
            if (root.page === "ramatches") {
                var gone = [], found = [], wrongs = [];
                for (i = 0; i < root.games.length; i++) {
                    var rg = root.games[i];
                    if (!rg.obj || String(rg.path || "").indexOf("android:") === 0)
                        continue;
                    var rid = root.raOf(rg.obj, "ra-id");
                    var rhow = root.raOf(rg.obj, "ra-match");
                    var rrow = { "kind": "ramatchgame", "text": rg.title, "entry": rg };
                    if (rid !== "" && parseInt(rid, 10) > 0) {
                        rrow.sub = root.raOf(rg.obj, "ra-title") + " · " + root.raHowText(rhow);
                        rrow.value = qsTr("%1 achievements").arg(root.raOf(rg.obj, "ra-achievements") || "0") + api.tr;
                        rrow.done = rhow === "manual";
                        if (root.raOf(rg.obj, "ra-version") === "wrong" && parseInt(root.raOf(rg.obj, "ra-achievements") || "0", 10) > 0) {
                            rrow.kind = "rawronggame";
                            rrow.value = qsTr("another version needed") + api.tr;
                            rrow.warn = true;
                            rrow.done = false;
                            wrongs.push(rrow);
                        }
                        else
                            found.push(rrow);
                    }
                    else {
                        rrow.value = rid === "" ? qsTr("not checked") + api.tr
                                   : rhow === "none-manual" ? qsTr("not on RA (marked)") + api.tr : qsTr("not found") + api.tr;
                        rrow.warn = rid !== "" && rhow !== "none-manual";
                        rrow.muted = rid === "" || rhow === "none-manual";
                        gone.push(rrow);
                    }
                }
                out.push({ "kind": "section", "text": qsTr("Not found · A picks it from RA's list") + api.tr });
                if (gone.length === 0)
                    out.push({ "kind": "info", "text": qsTr("None") + api.tr, "value": "" });
                out = out.concat(gone);
                if (wrongs.length > 0) {
                    out.push({ "kind": "section", "text": qsTr("On RA, but not this version · A opens the game to see the ones RA supports") + api.tr });
                    out = out.concat(wrongs);
                }
                out.push({ "kind": "section", "text": qsTr("Matched · A changes it") + api.tr });
                return out.concat(found);
            }
            if (root.page === "hidden") {
                out.push({ "kind": "section", "text": qsTr("Collections") + api.tr });
                for (i = 0; i < root.hidden.collections.length; i++)
                    out.push({ "kind": "unhidecoll", "text": root.hidden.collections[i], "value": qsTr("Hidden") + api.tr, "hidden": true });
                if (root.hidden.collections.length === 0)
                    out.push({ "kind": "info", "text": qsTr("None") + api.tr, "value": "" });
                out.push({ "kind": "section", "text": qsTr("Games") + api.tr });
                var hg = root.hidden.games.slice().sort(function(a, b) { return root.byName(a.title, b.title); });
                for (i = 0; i < hg.length; i++)
                    out.push({ "kind": "unhidegame", "text": hg[i].title, "entry": hg[i], "hidden": true,
                               "value": (hg[i].collections.length > 0 ? hg[i].collections[0] + " · " : "") + qsTr("Hidden") + api.tr });
                if (hg.length === 0)
                    out.push({ "kind": "info", "text": qsTr("None") + api.tr, "value": "" });
                return out;
            }

            var fields = root.page === "game" ? root.gameFields : root.collectionFields;
            if (root.page === "game") {
                var gHidden = root.isGameHidden(root.game.key);
                out.push({ "kind": "section", "text": qsTr("In your library") + api.tr });
                out.push({ "kind": "hidegame", "text": qsTr("Show in themes") + api.tr, "hidden": gHidden,
                           "value": gHidden ? qsTr("Hidden") + api.tr : qsTr("Shown") + api.tr });
                if (root.isAndroidCollection(root.collObj)) {
                    var gk = root.kindOf(root.game);
                    out.push({ "kind": "section_android", "text": qsTr("Android section") + api.tr,
                               "value": (gk === "Application" ? qsTr("Apps") : gk === "Emulator" ? qsTr("Emulators") : qsTr("Games")) + api.tr });
                }
            }
            out.push({ "kind": "section", "text": (root.page === "game" ? qsTr("Details") : qsTr("Collection")) + api.tr });
            if (root.page === "collection") {
                var cHidden = root.isCollectionHidden(root.collName);
                out.push({ "kind": "hidecoll", "text": qsTr("Show in themes") + api.tr, "hidden": cHidden,
                           "value": cHidden ? qsTr("Hidden") + api.tr : qsTr("Shown") + api.tr });
                if (root.isAndroidCollection(root.collObj)) {
                    out.push({ "kind": "mergeandroid", "text": qsTr("Android games") + api.tr,
                               "value": root.mergeAndroid ? qsTr("Inside Android (Games section)") + api.tr
                                                          : qsTr("Their own collection: Android Games") + api.tr });
                    if (root.appPickerAvailable)
                        out.push({ "kind": "appimport", "text": qsTr("App Importer...") + api.tr, "value": root.appImportValue() });
                }
            }
            for (i = 0; i < fields.length; i++) {
                var f = fields[i];
                if (root.page === "collection" && root.isAndroidCollection(root.collObj)
                        && (f.key === "launch" || f.key === "extensions"))
                    continue;
                var value = root.current(f.key);
                var text = root.shown(f, value);
                var empty = f.empty || "—";
                if (f.key === "launch" && root.page === "game" && root.isAndroidCollection(root.collObj)) {
                    var shownCmd = text !== "" ? text : (root.launchInfo.command || "");
                    if (shownCmd !== "") {
                        text = root.appLabel(root.packageOf(shownCmd) || root.launchInfo["package"]) + "  ·  " + shownCmd;
                        empty = text;
                    }
                    else {
                        empty = qsTr("No app") + api.tr;
                    }
                }
                else if (f.key === "launch") {
                    empty = root.page === "game"
                        ? qsTr("Default: %1").arg(root.collectionLaunchLabel) + api.tr
                        : (root.collDetails.defaultLabel
                            ? qsTr("Default: %1").arg(root.collDetails.defaultLabel) + api.tr
                            : qsTr("none, pick one in Emulators") + api.tr);
                }
                out.push({ "kind": "field", "field": f,
                           "text": (f.key === "launch" && root.page === "game" && root.isAndroidCollection(root.collObj))
                                   ? qsTr("App") + api.tr : f.label,
                           "value": text !== "" ? text : empty,
                           "muted": text === "", "edited": f.key in root.edits, "done": f.key in root.saved });
                // try it right away
                if (f.key === "launch" && !root.isAndroidCollection(root.collObj)
                        && (root.page === "game" || root.games.length > 0))
                    out.push({ "kind": "test", "text": root.page === "game" ? qsTr("Test this game") + api.tr
                                                                            : qsTr("Test with a game") + api.tr,
                               "value": root.page === "game" ? "" : root.games[0].title });
                // the game's file, below its title (A: its full path)
                if (root.page === "game" && f.key === "title")
                    out.push({ "kind": "filepath", "text": qsTr("File") + api.tr, "value": root.fileShown() });
                // what the ROM folder's gamelist and metadata say, below the rating
                if (root.page === "game" && f.key === "rating" && !root.isAndroidCollection(root.collObj))
                    out.push({ "kind": "origdetails", "text": qsTr("Import the details again...") + api.tr,
                               "value": root.originalBusy ? qsTr("reading...") + api.tr : qsTr("from ES-DE's gamelist or the folder's own metadata") + api.tr,
                               "muted": true });
            }

            if (root.page === "collection") {
                out.push({ "kind": "section", "text": qsTr("System tile") + api.tr });
                for (i = 0; i < root.collectionArt.length; i++) {
                    var ca = root.collectionArt[i];
                    var caValue = root.current(ca[0]);
                    out.push({ "kind": "art", "text": ca[1], "key": ca[0], "icon": false,
                               "value": caValue === "" ? root.themeArtText(ca[0]) : root.fileName(caValue),
                               "muted": caValue === "", "edited": ca[0] in root.edits, "done": ca[0] in root.saved });
                }
                if (root.coll2Name !== "") {
                    out.push({ "kind": "section", "text": qsTr("Android Games collection") + api.tr });
                    var c2Hidden = root.isCollectionHidden(root.coll2Name);
                    out.push({ "kind": "hidecoll2", "text": qsTr("Show in themes") + api.tr, "hidden": c2Hidden,
                               "value": c2Hidden ? qsTr("Hidden") + api.tr : qsTr("Shown") + api.tr });
                    for (i = 0; i < root.coll2Fields.length; i++) {
                        var f2 = root.coll2Fields[i];
                        var v2 = root.shown(f2, root.current(f2.key));
                        out.push({ "kind": "field", "text": f2.label, "field": f2, "value": v2 !== "" ? v2 : "—",
                                   "muted": v2 === "", "edited": f2.key in root.edits, "done": f2.key in root.saved });
                    }
                    for (i = 0; i < root.collectionArt.length; i++) {
                        var key2 = root.p2 + root.collectionArt[i][0];
                        var a2 = root.current(key2);
                        out.push({ "kind": "art", "text": qsTr("Tile %1").arg(root.collectionArt[i][1].toLowerCase()) + api.tr,
                                   "key": key2, "icon": false,
                                   "value": a2 === "" ? root.themeArtText(key2) : root.fileName(a2),
                                   "muted": a2 === "", "edited": key2 in root.edits, "done": key2 in root.saved });
                    }
                }
            }
            if (root.page === "game" && !root.isAndroidCollection(root.collObj)) {
                out.push({ "kind": "section", "text": "RetroAchievements" });
                var raId = root.raField("ra-id");
                var raN = parseInt(root.raField("ra-achievements") || "0", 10);
                var raEarned = root.raField("ra-earned");
                if (raId === "")
                    out.push({ "kind": "racheck", "text": qsTr("Check this game...") + api.tr,
                               "value": root.raChecking ? qsTr("checking...") + api.tr : qsTr("not checked yet: hash it and look it up") + api.tr, "muted": true });
                else if (raId === "0")
                    out.push({ "kind": "racheck", "text": qsTr("Not on RetroAchievements") + api.tr,
                               "value": root.raChecking ? qsTr("checking...") + api.tr
                                      : root.raField("ra-match") === "none-manual" ? qsTr("marked by hand · A checks again") + api.tr
                                      : (root.raField("ra-hash") !== "" ? qsTr("hash %1 · A checks again").arg(root.raField("ra-hash").substring(0, 8)) : qsTr("couldn't be hashed · A checks again")) + api.tr,
                               "muted": true });
                else
                    out.push({ "kind": "racheck", "text": root.raField("ra-title") || qsTr("Matched") + api.tr,
                               "sub": qsTr("RA id %1 · %2 · A checks again").arg(raId).arg(root.raHowText(root.raField("ra-match"))) + api.tr,
                               "value": root.raChecking ? qsTr("checking...") + api.tr
                                      : raN === 0 ? qsTr("no achievements yet") + api.tr
                                      : (raEarned !== "" ? qsTr("%1 of %2 earned").arg(raEarned).arg(raN) : qsTr("%1 achievements").arg(raN)) + api.tr
                                        + " · " + qsTr("%1 points").arg(root.raField("ra-points") || "0") + api.tr,
                               "done": raN > 0 && raEarned !== "" && parseInt(raEarned, 10) >= raN,
                               "warn": false });
                if (parseInt(raId || "0", 10) > 0) {
                    var ver = root.raField("ra-version");
                    var yourHash = root.raField("ra-hash");
                    out.push({ "kind": "raversion", "text": qsTr("Your version") + api.tr,
                               "sub": yourHash !== "" ? qsTr("your file's hash %1").arg(yourHash) + api.tr : "",
                               "value": ver === "supported" ? qsTr("one RA supports: achievements unlock") + api.tr
                                      : ver === "wrong" ? qsTr("not one RA supports: achievements won't unlock · A shows the ones it does") + api.tr
                                      : ver === "unknown" ? qsTr("couldn't be checked: this file type can't be hashed (eg. .chd)") + api.tr
                                      : qsTr("not known yet: A on the game above checks it again") + api.tr,
                               "done": ver === "supported", "warn": ver === "wrong",
                               "muted": ver !== "supported" && ver !== "wrong" });
                    var rh = root.raHashes;
                    if (rh && rh.id === parseInt(raId, 10)) {
                        if (rh.loading)
                            out.push({ "kind": "info", "text": qsTr("Versions RA supports") + api.tr, "value": qsTr("asking RetroAchievements...") + api.tr });
                        else if (rh.error !== "")
                            out.push({ "kind": "info", "text": qsTr("Versions RA supports") + api.tr, "value": rh.error, "warn": true });
                        else if (rh.list.length === 0)
                            out.push({ "kind": "info", "text": qsTr("Versions RA supports") + api.tr, "value": qsTr("none listed") + api.tr });
                        else {
                            for (var hv = 0; hv < rh.list.length && hv < 12; hv++) {
                                var hh = rh.list[hv];
                                var yours = yourHash !== "" && hh.md5 === yourHash.toLowerCase();
                                out.push({ "kind": "info", "text": hv === 0 ? qsTr("Versions RA supports") + api.tr : "",
                                           "sub": hh.name !== "" ? hh.name : hh.md5,
                                           "value": (yours ? qsTr("yours · ") + api.tr : "") + (hh.labels !== "" ? hh.labels : hh.md5.substring(0, 8)),
                                           "done": yours });
                            }
                            if (rh.list.length > 12)
                                out.push({ "kind": "info", "text": "", "value": qsTr("and %1 more").arg(rh.list.length - 12) + api.tr });
                        }
                    }
                }
                out.push({ "kind": "rapick", "text": qsTr("Pick the game on RetroAchievements...") + api.tr,
                           "value": root.raField("ra-match") === "manual" ? qsTr("picked by hand: kept by every match") + api.tr
                                  : qsTr("wrong or missing? choose it from RA's list") + api.tr,
                           "muted": root.raField("ra-match") !== "manual" });
            }
            if (root.page === "game") {
                out.push({ "kind": "section", "text": qsTr("Art and manual") + api.tr });
                for (i = 0; i < root.artKinds.length; i++) {
                    var kind = root.artKinds[i];
                    var kindKeys = root.artKeysOf(kind[0]);
                    // an Android app's Icon: shown with no logo of yours too
                    var appIcon = root.androidIconOf(kind[0]);
                    if (appIcon !== "" && kindKeys.length === 0)
                        kindKeys = [kind[0] + "#0"];
                    var kindText = root.artLabel(kind);
                    for (var kk = 0; kk < kindKeys.length; kk++) {
                        var akey = kindKeys[kk];
                        var art = root.current(akey);
                        var iconShown = appIcon !== "" && art === "" && akey === kind[0] + "#0";
                        if (art === "" && !(akey in root.edits) && !iconShown)
                            continue;
                        var isIcon = iconShown || String(art).indexOf("image://") === 0;
                        out.push({ "kind": "art", "text": kindKeys.length > 1 ? kindText + " " + (kk + 1) : kindText,
                                   "key": akey, "icon": isIcon, "appIcon": iconShown ? appIcon : "",
                                   "value": iconShown ? ((akey in root.edits) ? qsTr("the app's icon (your logo removed)") + api.tr : qsTr("the app's icon") + api.tr)
                                          : art === "" ? qsTr("removed") + api.tr : isIcon ? qsTr("the app's icon") + api.tr : root.fileName(art),
                                   "muted": art === "" || isIcon, "edited": akey in root.edits, "done": akey in root.saved });
                    }
                }
                out.push({ "kind": "addart", "text": qsTr("Add or replace art...") + api.tr, "value": "" });
                if (!root.isAndroidCollection(root.collObj))
                    out.push({ "kind": "origart", "text": qsTr("Restore the original art...") + api.tr,
                               "value": root.originalBusy ? qsTr("reading...") + api.tr : qsTr("the ROM folder's own pictures, before scraping") + api.tr,
                               "muted": true });
                out.push({ "kind": "scrapegame", "text": qsTr("Scrape this game...") + api.tr,
                           "value": root.scrapingGame ? qsTr("scraping...") + api.tr : qsTr("with the Scraper's settings") + api.tr,
                           "muted": true });
            }

            var savedIn = root.loc.file ? root.loc.file.split("/").slice(-2).join("/") : "";
            if (root.loc.isNew)
                savedIn = qsTr("a new entry of yours (%1)").arg(savedIn) + api.tr;
            else if (root.loc.isImport)
                savedIn = savedIn + qsTr(" · kept when you rescan") + api.tr;
            out.push({ "kind": "info", "text": qsTr("Saved in") + api.tr, "value": savedIn });
            out.push({ "kind": "save", "text": root.dirty ? qsTr("Save changes") + api.tr : qsTr("No changes to save") + api.tr, "value": "" });

            if (root.page === "collection") {
                var android = root.isAndroidCollection(root.collObj);
                var groups = android
                    ? [ { "kind": "Game", "text": qsTr("Games") + api.tr, "rows": [] },
                        { "kind": "Application", "text": qsTr("Apps") + api.tr, "rows": [] },
                        { "kind": "Emulator", "text": qsTr("Emulators") + api.tr, "rows": [] } ]
                    : [ { "kind": "", "text": qsTr("Games") + api.tr, "rows": [] } ];
                var missingCount = 0, missingVideos = 0;
                for (i = 0; i < root.games.length; i++) {
                    var mm = root.missingMap[root.games[i].path] || [];
                    if (root.missingArt(mm)) missingCount++;
                    if (root.missingVideo(mm)) missingVideos++;
                }
                var missingLine = (missingCount > 0 ? qsTr("%1 missing art").arg(missingCount) + api.tr : qsTr("all art there") + api.tr)
                                + " · " + (missingVideos > 0 ? qsTr("%1 missing video").arg(missingVideos) + api.tr : qsTr("all videos there") + api.tr);
                out.push({ "kind": "section", "text": qsTr("Scraper") + api.tr });
                out.push({ "kind": "scrapecoll", "text": qsTr("Scrape this collection...") + api.tr,
                           "value": root.collScraping ? root.collScrapeSub : missingLine,
                           "warn": !root.collScraping && missingCount > 0 });
                if (!root.isAndroidCollection(root.collObj) && root.games.length > 0
                        && Internal.settings.raConsoleOf(root.games[0].obj, root.collName) > 0) {
                    var rc = root.raCollCounts();
                    out.push({ "kind": "section", "text": "RetroAchievements" });
                    out.push({ "kind": "racoll", "text": qsTr("Match this collection") + api.tr,
                               "value": root.raCollRunning ? qsTr("matching...") + api.tr
                                      : qsTr("%1 of %2 matched").arg(rc.matched).arg(rc.total) + api.tr });
                    out.push({ "kind": "ramatchlist", "text": qsTr("Matches...") + api.tr,
                               "value": (rc.wrong > 0 ? qsTr("%1 wrong version · ").arg(rc.wrong) + api.tr : "")
                                      + (rc.missing + rc.unchecked > 0
                                         ? qsTr("%1 not found · %2 not checked").arg(rc.missing).arg(rc.unchecked) + api.tr
                                         : qsTr("all matched") + api.tr),
                               "warn": rc.missing > 0 || rc.wrong > 0 });
                }
                out.push({ "kind": "section", "text": qsTr("Show") + api.tr });
                out.push({ "kind": "missingfilter", "text": qsTr("Games to list") + api.tr,
                           "value": root.missingOnly ? qsTr("Missing art or video only · %1").arg(missingCount + missingVideos) + api.tr
                                                     : qsTr("All · %1").arg(missingLine) + api.tr });
                var known = {};
                for (i = 0; i < root.games.length; i++) {
                    var g = root.games[i];
                    known[g.key] = true;
                    var gMissing = root.missingMap[g.path] || [];
                    if (root.missingOnly && !root.missingArt(gMissing) && !root.missingVideo(gMissing))
                        continue;
                    var title = root.savedTitles[g.path] || g.title;
                    var gameHidden = root.isGameHidden(g.key);
                    var row = { "kind": "game", "text": android ? title + "  (" + root.sourceLabel(g.source) + ")" : title,
                                "game": g, "hidden": gameHidden,
                                "value": gameHidden ? qsTr("Hidden") + api.tr
                                       : root.missingOnly ? qsTr("no %1").arg(root.missingText(gMissing)) + api.tr
                                       : (root.savedTitles[g.path] !== undefined ? qsTr("edited · ") + api.tr : "")
                                         + (android ? qsTr("Shown") + api.tr : root.sourceLabel(g.source)),
                                "done": root.savedTitles[g.path] !== undefined };
                    var gi = 0;
                    if (android) {
                        var k = root.kindOf(g);
                        gi = k === "Application" ? 1 : k === "Emulator" ? 2 : 0;
                    }
                    groups[gi].rows.push(row);
                }
                // hidden before this time: not in the library any more
                var gone = root.hiddenGamesOf(root.collName);
                if (root.coll2Name !== "")
                    gone = gone.concat(root.hiddenGamesOf(root.coll2Name));
                for (i = 0; i < gone.length; i++) {
                    if (root.missingOnly || known[gone[i].path])
                        continue;
                    // its own section: your move, else the one it had when the
                    // library was read (it isn't in the library itself any more)
                    var hgi = 0;
                    if (android) {
                        var hidKind = root.kinds[gone[i].path] || gone[i].kind || "Game";
                        hgi = hidKind === "Application" ? 1 : hidKind === "Emulator" ? 2 : 0;
                    }
                    groups[hgi].rows.push({ "kind": "unhidegame", "text": gone[i].title, "entry": gone[i], "hidden": true,
                                            "value": qsTr("Hidden") + api.tr });
                }
                for (var gs = 0; gs < groups.length; gs++) {
                    if (android && groups[gs].rows.length === 0)
                        continue;
                    groups[gs].rows.sort(function(a, b) { return root.byName(a.text, b.text); });
                    var hiddenN = groups[gs].rows.filter(function(r) { return r.hidden; }).length;
                    out.push({ "kind": "section", "text": groups[gs].text + " · " + groups[gs].rows.length
                               + (hiddenN > 0 ? qsTr(" · %1 hidden").arg(hiddenN) + api.tr : "") });
                    out = out.concat(groups[gs].rows);
                }
            }
            return out;
        }
        model: rows

        function selectable(i) {
            return i >= 0 && i < rows.length && rows[i].kind !== "section" && rows[i].kind !== "info";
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
        onModelChanged: {
            if (!selectable(currentIndex)) {
                var i = currentIndex + 1;
                while (i < count && !selectable(i))
                    i++;
                if (i < count)
                    currentIndex = i;
            }
        }

        function activate(index) {
            if (!selectable(index))
                return;
            var row = rows[index];
            if (row.kind === "complete")
                root.openComplete();
            else if (row.kind === "review")
                root.openReview();
            else if (row.kind === "genres") {
                genres.open();
                genres.focus = true;
            }
            else if (row.kind === "reviewgame")
                root.reviewAct(row.entry, "use");
            else if (row.kind === "lbsystem")
                root.searchSystem(row.text);
            else if (row.kind === "lbstop")
                root.stopSystemSave();
            else if (row.kind === "lbpick")
                root.pickSystemResult(row.pick);
            else if (row.kind === "coll")
                root.openCollection(row.coll);
            else if (row.kind === "game") {
                if (root.isAndroidCollection(root.collObj))
                    root.androidActions(row.game);
                else
                    root.openGame(row.game);
            }
            else if (row.kind === "appimport") {
                appPicker.start();
                appPicker.focus = true;
            }
            else if (row.kind === "mergeandroid") {
                root.keepPosition(function() {
                    Internal.settings.mergeAndroid = !root.mergeAndroid;
                });
                root.libChanged = true;
                root.message = root.mergeAndroid
                    ? qsTr("Android games move into Android once you leave Library.") + api.tr
                    : qsTr("Android games get their own collection once you leave Library.") + api.tr;
            }
            else if (row.kind === "hiddenlist") {
                root.page = "hidden";
                root.message = "";
                list.currentIndex = 1;
                list.positionViewAtBeginning();
            }
            else if (row.kind === "unhidecoll")
                root.setCollectionHidden(row.text, false);
            else if (row.kind === "unhidegame") {
                Internal.settings.setGameHidden(row.entry.path, row.entry.title, row.entry.collections, false);
                root.keepPosition(function() { root.hidden = Internal.settings.hiddenItems(); });
                root.libChanged = true;
                root.message = qsTr("\"%1\" comes back once you leave Library.").arg(row.entry.title) + api.tr;
            }
            else if (row.kind === "hidecoll")
                root.setCollectionHidden(root.collName, !row.hidden);
            else if (row.kind === "missingfilter")
                root.keepPosition(function() { root.missingOnly = !root.missingOnly; });
            else if (row.kind === "hidecoll2")
                root.setCollectionHidden(root.coll2Name, !row.hidden);
            else if (row.kind === "hidegame")
                root.setGameHidden(root.game.key, root.current("title"), !row.hidden);
            else if (row.kind === "section_android")
                root.androidActions(root.game);
            else if (row.kind === "field") {
                if (row.field.type === "command")
                    root.launchPicker(row.field);
                else
                    fieldDialog.openFor(row.field);
            }
            else if (row.kind === "test") {
                if (root.page === "game")
                    root.testWith(String(root.current("launch") || "") || root.collectionLaunch, root.game);
                else
                    root.testWith(root.collectionLaunch, root.games[0]);
            }
            else if (row.kind === "racheck")
                root.raCheckThisGame();
            else if (row.kind === "raversion")
                root.loadRaHashes();
            else if (row.kind === "rapick")
                raPicker.openFor(root.game.obj, root.current("title") || root.game.title);
            else if (row.kind === "racoll")
                root.raMatchThisCollection();
            else if (row.kind === "ramatchlist")
                root.openRaMatches();
            else if (row.kind === "ramatchgame")
                raPicker.openFor(row.entry.obj, row.entry.title);
            else if (row.kind === "rawronggame") {
                root.openGame(row.entry);
                root.loadRaHashes();
            }
            else if (row.kind === "scrapegame")
                root.scrapeThisGame();
            else if (row.kind === "scrapecoll")
                root.scrapeThisCollection();
            else if (row.kind === "origart")
                root.askOriginal("art");
            else if (row.kind === "origdetails")
                root.askOriginal("details");
            else if (row.kind === "filepath")
                root.showFilePath();
            else if (row.kind === "emulist")
                root.updateEmulatorList();
            else if (row.kind === "customrules")
                root.updateCustomRules();
            else if (row.kind === "cleanup")
                root.cleanUp();
            else if (row.kind === "backups")
                root.clearBackups();
            else if (row.kind === "datadir")
                root.pickDataFolder();
            else if (row.kind === "art")
                root.pickArt(row.key);
            else if (row.kind === "addart")
                root.addArt();
            else if (row.kind === "save") {
                if (root.dirty)
                    root.save();
            }
        }
        // X: undo a field's change, or remove a picture
        function secondary(index) {
            if (!selectable(index))
                return;
            var row = rows[index];
            if (row.kind === "reviewgame") {
                root.reviewAct(row.entry, "never");
                return;
            }
            if (row.kind === "field") {
                if (row.field.key && root.undoEdit(row.field.key))
                    root.message = qsTr("Undone.") + api.tr;
            }
            else if (row.kind === "art" && (!row.icon || (row.appIcon && (row.key in root.edits)))) {
                if (!root.undoEdit(row.key))
                    root.setEdit(row.key, "");
            }
        }

        Keys.onPressed: {
            if (pageKeys(event))
                return;
            if (event.isAutoRepeat)
                return;
            if (api.keys.isAccept(event)) {
                event.accepted = true;
                activate(currentIndex);
            }
            else if (api.keys.isDetails(event)) {
                event.accepted = true;
                secondary(currentIndex);
            }
            else if ((event.key === 1048587 || event.key === Qt.Key_F5) && currentIndex >= 0 && currentIndex < rows.length
                     && rows[currentIndex].kind === "reviewgame") {
                // Start: search a LaunchboxDB system for it
                event.accepted = true;
                root.openSystemSearch(rows[currentIndex].entry);
            }
            else if (api.keys.isFilters(event)) {
                // Y: hide or show a game
                event.accepted = true;
                var row = currentIndex >= 0 && currentIndex < rows.length ? rows[currentIndex] : null;
                if (row && row.kind === "game")
                    root.setGameHidden(row.game.key, row.game.title, !row.hidden);
                else if (row && row.kind === "reviewgame")
                    root.reviewAct(row.entry, "choose");
            }
        }

        delegate: Item {
            readonly property bool isSection: modelData.kind === "section"
            readonly property bool isInfo: modelData.kind === "info"
            readonly property bool isSave: modelData.kind === "save"
            readonly property bool highlighted: !isSection && !isInfo
                && ((ListView.isCurrentItem && ListView.view.activeFocus) || rowMouse.containsMouse)
            // a second, smaller line (Complete my library: live while it works)
            readonly property string subText: modelData.kind === "complete" ? root.completeSub : (modelData.sub || "")
            readonly property bool hasSub: subText !== ""
            // (Update custom emulator rules: its status, an error too, wraps to
            // a second line instead of being cut; the row grows for it)
            readonly property bool subWraps: modelData.kind === "customrules"
            readonly property real subExtra: subWraps && hasSub ? Math.max(0, subLine.height - vpx(20)) : 0

            width: ListView.view.width
            height: isSection ? sectionText.height : (isInfo ? vpx(44) : isSave ? vpx(64) : hasSub ? vpx(22) * 3.4 + subExtra : vpx(22) * 2.4)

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
                text: modelData.text
                color: "#bbb"
                font.family: globalFonts.sans
                font.pixelSize: vpx(22)
                topPadding: font.pixelSize * (index === 0 ? 0.75 : 1.5)
                bottomPadding: font.pixelSize * 0.25
            }

            // the Save button
            Rectangle {
                visible: parent.isSave
                anchors.centerIn: parent
                width: Math.min(parent.width * 0.5, vpx(360))
                height: vpx(48)
                color: parent.highlighted ? "#3aa" : (root.dirty ? "#555" : "#333")
                Text {
                    anchors.centerIn: parent
                    text: modelData.text
                    color: parent.parent.highlighted ? "#111" : (root.dirty ? "#eee" : "#888")
                    font.family: globalFonts.sans
                    font.pixelSize: vpx(20)
                    font.bold: root.dirty
                }
            }

            Rectangle {
                width: parent.width
                height: vpx(3)
                anchors.bottom: parent.bottom
                color: "#3aa"
                visible: parent.highlighted && !parent.isSave
            }
            Text {
                id: rowLabel
                visible: !parent.isSection && !parent.isSave
                text: modelData.text
                color: parent.isInfo ? "#999" : modelData.hidden ? "#999" : "#eee"
                font.family: globalFonts.sans
                font.pixelSize: parent.isInfo ? vpx(17) : vpx(21)
                anchors.left: parent.left
                anchors.leftMargin: vpx(30)
                anchors.verticalCenter: parent.verticalCenter
                anchors.verticalCenterOffset: parent.hasSub ? -vpx(12) - parent.subExtra / 2 : 0
                width: parent.hasSub ? parent.width * 0.7 : parent.width * 0.4
                elide: Text.ElideRight
            }
            Text {
                id: subLine
                visible: parent.hasSub && !parent.isSection
                wrapMode: parent.subWraps ? Text.WordWrap : Text.NoWrap
                maximumLineCount: parent.subWraps ? 2 : 1
                text: parent.subText
                color: "#999"
                font.family: globalFonts.sans
                font.pixelSize: vpx(16)
                anchors.left: rowLabel.left
                anchors.top: rowLabel.bottom
                anchors.topMargin: vpx(2)
                width: parent.width * 0.75
                elide: Text.ElideRight
            }
            Text {
                visible: !parent.isSection && !parent.isSave
                text: modelData.kind === "complete" ? root.completeValue : (modelData.value || "")
                color: parent.isInfo ? "#999"
                     : modelData.warn ? "#e9a23b"
                     : modelData.hidden ? "#e8b06a"
                     : modelData.edited ? "#5cc"
                     : modelData.done ? "#9d9"
                     : modelData.muted ? "#888" : "#c0c0c0"
                font.family: globalFonts.sans
                font.pixelSize: parent.isInfo ? vpx(17) : vpx(21)
                anchors.left: rowLabel.right
                anchors.leftMargin: vpx(16)
                anchors.right: parent.right
                anchors.rightMargin: vpx(30)
                anchors.verticalCenter: parent.verticalCenter
                horizontalAlignment: Text.AlignRight
                elide: Text.ElideRight
            }
            MouseArea {
                id: rowMouse
                anchors.fill: parent
                enabled: !parent.isSection && !parent.isInfo
                hoverEnabled: true
                onClicked: {
                    list.currentIndex = index;
                    list.focus = true;
                    list.activate(index);
                }
            }
        }
    }

    RoundPromptBar {
        id: messageBar
        // (not under the file picker: it has its own)
        visible: !filePicker.visible
        text: root.message !== "" ? root.message
            : root.page === "collections" ? qsTr("A open · B back · Edits are saved in Pegasus metadata files, so every theme shows them") + api.tr
            : root.page === "hidden" ? qsTr("A show it again · B back") + api.tr
            : root.page === "review" ? qsTr("A use this match · Y see other matches · X never scrape this game · Start search a system · B back") + api.tr
            : root.page === "lbsystems" ? (root.lbSaving ? qsTr("B stop") + api.tr : qsTr("A search this system · B back") + api.tr)
            : root.page === "lbresults" ? qsTr("A use this match · B back") + api.tr
            : root.page === "ramatches" ? qsTr("A pick the game on RetroAchievements · B back") + api.tr
            : root.page === "collection" ? qsTr("A edit · Y hide / show a game · X undo a change · B back") + api.tr
            : qsTr("A edit · X undo a change or remove a picture · B back") + api.tr
        anchors.bottom: parent.bottom
        anchors.left: parent.left
        anchors.right: parent.right
    }


    // -- The art panel: beside the list on a game's and a collection's page -------

    function toUrl(file) {
        var f = String(file || "");
        if (f === "")
            return "";
        if (/^(image|file|https?|qrc):/.test(f))
            return f;
        return f.indexOf("/") === 0 ? "file://" + f : "";
    }
    function firstOf(list) {
        return (list && list.length > 0) ? String(list[0]) : "";
    }
    // what the panel shows for a row: { file, title, edited }
    // the theme's own system art (Settings.themeSystemArt): Android Games'
    // when the key starts with p2
    property var themeArt: ({})
    property var coll2ThemeArt: ({})
    function themeArtFor(key) {
        var k = String(key);
        var art = k.indexOf(p2) === 0 ? coll2ThemeArt : themeArt;
        return (k.indexOf("background") >= 0 ? art.background : art.logo) || "";
    }
    function themeArtText(key) {
        var f = themeArtFor(key);
        return f !== "" ? qsTr("the theme's own · %1").arg(fileName(f)) + api.tr : qsTr("the theme's own (none found)") + api.tr;
    }
    function previewFor(row) {
        if (!row)
            return {};
        if (row.kind === "art") {
            var own = String(current(row.key) || "");
            // a system tile without art of its own: the theme's own
            if (own === "" && String(row.key).indexOf("cart:") >= 0) {
                var themeFile = themeArtFor(row.key);
                if (themeFile !== "")
                    return { "file": themeFile, "title": row.text + qsTr(" · the theme's own") + api.tr };
            }
            // an Android app's Icon with no logo of yours: the launcher icon
            if (own === "" && row.appIcon)
                return { "file": row.appIcon, "title": row.text, "edited": !!row.edited };
            return { "file": own, "title": row.text, "edited": !!row.edited, "own": true };
        }
        if (page === "game") {
            var bases = ["art:box2d", "art:box3d", "art:screenshot", "art:titlescreen", "art:fanart", "art:miximage", "art:logo"];
            for (var b = 0; b < bases.length; b++) {
                var keys = artKeysOf(bases[b]);
                for (var k = 0; k < keys.length; k++) {
                    var f = String(current(keys[k]) || "");
                    if (f !== "")
                        return { "file": f, "title": artLabel(artKind(keys[k])), "edited": keys[k] in edits };
                }
            }
            return { "file": "", "title": "" };
        }
        if (page === "collection") {
            if ((row.kind === "game") && row.game && row.game.obj && row.game.obj.assets) {
                var a = row.game.obj.assets;
                return { "file": firstOf(a.boxFrontList) || firstOf(a.screenshotList) || firstOf(a.logoList) || firstOf(a.backgroundList),
                         "title": row.game.title };
            }
            var tile = String(current("cart:background") || current("cart:logo") || "");
            if (tile === "")
                tile = themeArt.background || themeArt.logo || "";
            return { "file": tile, "title": qsTr("System tile") + api.tr };
        }
        return {};
    }

    Item {
        id: artPreview

        readonly property bool split: root.page === "game" || root.page === "collection"
        // Pegasus X: a scrape running (any route, any source): its progress
        // here instead of the picture, until it's over
        readonly property bool scraping: !!(root.run && root.run.running)
        readonly property var row: (list.currentIndex >= 0 && list.currentIndex < list.rows.length) ? list.rows[list.currentIndex] : null
        readonly property var shown: root.previewFor(row)
        readonly property string file: shown.file || ""
        readonly property bool isVideo: /\.(mp4|webm|mkv|avi|mov)$/i.test(file)
        readonly property bool isDoc: /\.(pdf|cbz|cbr)$/i.test(file)
        // a PDF's first page (Android renders it: image://pdf/<page>/<path>)
        readonly property bool isPdf: /\.pdf$/i.test(file) && Qt.platform.os === "android"
        readonly property string pdfCover: isPdf ? "image://pdf/0/" + encodeURIComponent(file) : ""
        // every picture of the open game, as rows of the list
        readonly property var thumbs: {
            var out = [];
            if (root.page !== "game")
                return out;
            for (var i = 0; i < list.rows.length; i++) {
                var r = list.rows[i];
                if (r.kind === "art" && String(root.current(r.key) || "") !== "")
                    out.push({ "index": i, "key": r.key, "label": r.text, "file": String(root.current(r.key)) });
            }
            return out;
        }

        visible: split
        anchors.left: list.right
        anchors.leftMargin: vpx(28)
        anchors.right: parent.right
        anchors.rightMargin: parent.width * 0.04
        anchors.top: list.top
        anchors.topMargin: vpx(20)
        anchors.bottom: messageBar.top
        anchors.bottomMargin: vpx(10)

        Rectangle {
            id: frame
            visible: !artPreview.scraping
            anchors.top: parent.top
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.bottom: caption.top
            anchors.bottomMargin: vpx(8)
            color: "#333"
            border.color: artPreview.shown.edited ? "#e8b06a" : "#444"
            border.width: vpx(2)

            Image {
                id: bigImage
                anchors.fill: parent
                anchors.margins: vpx(14)
                source: artPreview.isPdf ? artPreview.pdfCover : (artPreview.isVideo || artPreview.isDoc) ? "" : root.toUrl(artPreview.file)
                cache: false  // a re-scraped file keeps its name: show the new one
                sourceSize.width: vpx(700)
                fillMode: Image.PreserveAspectFit
                asynchronous: true
                smooth: true
                opacity: status === Image.Ready ? 1 : 0
                Behavior on opacity { NumberAnimation { duration: 180 } }
            }
            // a video: the clip itself, quietly, over and over
            Video {
                id: previewVideo
                anchors.fill: parent
                anchors.margins: vpx(14)
                visible: artPreview.isVideo && artPreview.split
                source: visible ? root.toUrl(artPreview.file) : ""
                autoPlay: true
                loops: MediaPlayer.Infinite
                muted: true
                fillMode: VideoOutput.PreserveAspectFit
                onVisibleChanged: if (!visible) stop()
            }
            // a manual that can't be shown, or nothing: a tile with what it is
            Column {
                anchors.centerIn: parent
                spacing: vpx(10)
                visible: (artPreview.isDoc && !(artPreview.isPdf && bigImage.status === Image.Ready))
                         || artPreview.file === "" || (!artPreview.isVideo && !artPreview.isPdf && bigImage.status === Image.Error)
                         || (artPreview.isPdf && bigImage.status === Image.Error)
                Rectangle {
                    anchors.horizontalCenter: parent.horizontalCenter
                    width: vpx(84)
                    height: width
                    color: "transparent"
                    border.color: artPreview.file === "" ? "#444" : "#3aa"
                    border.width: vpx(3)
                    Text {
                        anchors.centerIn: parent
                        text: artPreview.isDoc ? (/\.pdf$/i.test(artPreview.file) ? "PDF" : "CBZ") : artPreview.file === "" ? "—" : "?"
                        color: artPreview.file === "" ? "#555" : "#5cc"
                        font.family: globalFonts.sans
                        font.pixelSize: artPreview.isDoc ? vpx(22) : vpx(34)
                        font.bold: true
                    }
                }
                Text {
                    anchors.horizontalCenter: parent.horizontalCenter
                    text: artPreview.isDoc ? qsTr("Manual") + api.tr
                        : artPreview.file === "" ? qsTr("No picture") + api.tr
                        : qsTr("Can't show this file") + api.tr
                    color: "#888"
                    font.family: globalFonts.sans
                    font.pixelSize: vpx(17)
                }
            }
            // which picture this is
            Rectangle {
                visible: !!artPreview.shown.title
                anchors.top: parent.top
                anchors.left: parent.left
                anchors.margins: vpx(10)
                width: kindText.implicitWidth + vpx(20)
                height: vpx(30)
                color: "#cc1d2a30"
                Text {
                    id: kindText
                    anchors.centerIn: parent
                    text: artPreview.shown.title || ""
                    color: "#9dd"
                    font.family: globalFonts.sans
                    font.pixelSize: vpx(15)
                }
            }
            Rectangle {
                visible: !!artPreview.shown.edited
                anchors.top: parent.top
                anchors.right: parent.right
                anchors.margins: vpx(10)
                width: newText.implicitWidth + vpx(20)
                height: vpx(30)
                color: "#e8b06a"
                Text {
                    id: newText
                    anchors.centerIn: parent
                    text: qsTr("New · not saved") + api.tr
                    color: "#1a1a1a"
                    font.family: globalFonts.sans
                    font.pixelSize: vpx(15)
                }
            }
        }

        Text {
            id: caption
            visible: !artPreview.scraping
            anchors.bottom: strip.visible ? strip.top : parent.bottom
            anchors.bottomMargin: strip.visible ? vpx(10) : 0
            width: parent.width
            text: artPreview.file === "" || artPreview.file.indexOf("image://") === 0 ? ""
                : root.fileName(root.localPath(artPreview.file))
            color: "#bbb"
            elide: Text.ElideMiddle
            horizontalAlignment: Text.AlignHCenter
            font.family: globalFonts.sans
            font.pixelSize: vpx(15)
        }

        // every picture of the game: the one you're on is outlined, A on a
        // row edits it, touch one to go to its row
        ListView {
            id: strip
            visible: artPreview.thumbs.length > 1 && !artPreview.scraping
            anchors.bottom: parent.bottom
            anchors.horizontalCenter: parent.horizontalCenter
            width: Math.min(parent.width, contentWidth)
            height: vpx(64)
            orientation: ListView.Horizontal
            spacing: vpx(8)
            interactive: contentWidth > parent.width
            clip: true
            model: artPreview.thumbs
            currentIndex: {
                for (var i = 0; i < artPreview.thumbs.length; i++) {
                    if (artPreview.thumbs[i].index === list.currentIndex)
                        return i;
                }
                return -1;
            }
            highlightRangeMode: ListView.ApplyRange
            preferredHighlightBegin: width * 0.3
            preferredHighlightEnd: width * 0.7
            // Pegasus X: focus moves at once (no slide to catch up with a held D-pad)
            highlightMoveDuration: 0
            delegate: Rectangle {
                readonly property bool isOn: index === strip.currentIndex
                readonly property bool vid: /\.(mp4|webm|mkv|avi|mov|pdf|cbz|cbr)$/i.test(modelData.file)
                width: vpx(88)
                height: strip.height
                color: "#1e2224"
                border.color: isOn ? "#3aa" : "#444"
                border.width: isOn ? vpx(3) : vpx(1)
                opacity: isOn ? 1 : 0.75
                Image {
                    anchors.fill: parent
                    anchors.margins: vpx(4)
                    visible: !parent.vid
                    source: parent.vid ? "" : root.toUrl(modelData.file)
                    cache: false  // a re-scraped file keeps its name: show the new one
                    sourceSize.width: vpx(160)
                    fillMode: Image.PreserveAspectCrop
                    asynchronous: true
                    clip: true
                }
                Text {
                    anchors.centerIn: parent
                    visible: parent.vid
                    text: /\.(pdf|cbz|cbr)$/i.test(modelData.file) ? "PDF" : "▶"
                    color: "#5cc"
                    font.family: globalFonts.sans
                    font.pixelSize: vpx(20)
                    font.bold: true
                }
                MouseArea {
                    anchors.fill: parent
                    onClicked: {
                        list.currentIndex = modelData.index;
                        list.focus = true;
                    }
                }
            }
        }

        // Pegasus X: the scrape going on: the game, its collection and system,
        // the source, how far it is, and what it saved so far
        Rectangle {
            id: scrapeView
            readonly property var r: root.run || ({})
            readonly property int total: r.total || 0
            readonly property int done: r.done || 0
            visible: artPreview.scraping
            anchors.fill: parent
            color: "#333"
            border.color: "#444"
            border.width: vpx(1)
            Column {
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.verticalCenter: parent.verticalCenter
                anchors.margins: vpx(24)
                spacing: vpx(14)
                Text {
                    width: parent.width
                    text: qsTr("Scraping") + api.tr
                    color: "#999"
                    font.family: globalFonts.sans
                    font.pixelSize: vpx(16)
                }
                Text {
                    width: parent.width
                    text: scrapeView.r.current || ""
                    color: "#eee"
                    font.family: globalFonts.sans
                    font.pixelSize: vpx(24)
                    wrapMode: Text.Wrap
                    maximumLineCount: 2
                    elide: Text.ElideRight
                }
                Text {
                    width: parent.width
                    visible: text !== ""
                    text: (scrapeView.r.collection || "") + (scrapeView.r.system ? " · " + scrapeView.r.system : "")
                    color: "#bbb"
                    font.family: globalFonts.sans
                    font.pixelSize: vpx(17)
                    elide: Text.ElideRight
                }
                Text {
                    width: parent.width
                    visible: !!scrapeView.r.source
                    text: qsTr("Source: %1").arg(scrapeView.r.source === "screenscraper" ? "ScreenScraper"
                                                 : scrapeView.r.source === "launchbox" ? "LaunchboxDB"
                                                 : qsTr("libretro thumbnails")) + api.tr
                    color: "#bbb"
                    font.family: globalFonts.sans
                    font.pixelSize: vpx(17)
                }
                // how far: games done of the total (a moving bar when it isn't known)
                Rectangle {
                    width: parent.width
                    height: vpx(10)
                    radius: height / 2
                    color: "#222"
                    clip: true
                    Rectangle {
                        visible: scrapeView.total > 0
                        width: scrapeView.total > 0 ? parent.width * Math.min(1, scrapeView.done / scrapeView.total) : 0
                        height: parent.height
                        radius: parent.radius
                        color: "#3aa"
                    }
                    Rectangle {
                        id: busyBar
                        visible: scrapeView.total <= 0
                        width: parent.width * 0.3
                        height: parent.height
                        radius: parent.radius
                        color: "#3aa"
                        NumberAnimation on x {
                            // (on the scrape's state only: the bar's own visibility made a binding loop)
                            running: artPreview.scraping && scrapeView.total <= 0
                            from: -busyBar.width
                            to: busyBar.parent.width
                            duration: 1400
                            loops: Animation.Infinite
                        }
                    }
                }
                Text {
                    width: parent.width
                    text: (scrapeView.total > 0
                           ? qsTr("%1 of %2").arg(Math.min(scrapeView.done + 1, scrapeView.total)).arg(scrapeView.total)
                           : qsTr("%1 done").arg(scrapeView.done)) + api.tr
                    color: "#eee"
                    font.family: globalFonts.sans
                    font.pixelSize: vpx(18)
                }
                Text {
                    width: parent.width
                    text: qsTr("Saved %1 · Not found %2 · Failed %3").arg(scrapeView.r.saved || 0)
                          .arg(scrapeView.r.notFound || 0).arg(scrapeView.r.failed || 0) + api.tr
                    color: "#bbb"
                    font.family: globalFonts.sans
                    font.pixelSize: vpx(16)
                    wrapMode: Text.Wrap
                }
            }
        }
    }

    // -- Art -------------------------------------------------------------------------

    property string artKey: ""
    // the folder names each kind of art can have (ES-DE, Skraper, Pegasus...)
    readonly property var artFolders: ({
        "art:video": ["videos", "video"],
        "art:screenshot": ["screenshots", "screenshot", "snap", "snaps"],
        "art:titlescreen": ["titlescreens", "screenshottitle", "titlescreen"],
        "art:fanart": ["fanart", "fanarts", "background", "backgrounds"],
        "art:box3d": ["3dboxes", "box3d", "3dbox", "box3d-front"],
        "art:box2d": ["covers", "box2dfront", "box2d", "boxfront"],
        "art:boxback": ["backcovers", "box2dback", "boxback"],
        "art:physical": ["physicalmedia", "support", "cartridge", "cartridges", "disc"],
        "art:miximage": ["miximages", "miximage"],
        "art:logo": ["wheel", "marquees", "marquee", "logos", "logo"],
        "art:manual": ["manuals", "manual"],
        "art:spine": ["spines", "box2dside", "spine", "boxspine", "sides"],
        "art:banner": ["banners", "banner"],
    })
    // "./game.steam": the game's file, from the folder of its metadata file
    function fileShown() {
        var path = game ? String(game.path || game.key || "") : "";
        if (path.indexOf("/") !== 0)
            return path;
        var base = loc.file ? dirOf(loc.file) : "";
        if (base !== "" && path.indexOf(base + "/") === 0)
            return "./" + path.substring(base.length + 1);
        return path;
    }
    // the game's file, its full path, in a dialog (the row only has room for part of it)
    function showFilePath() {
        var path = game ? String(game.path || game.key || "") : "";
        chooser.openFor(qsTr("File") + api.tr + "\n" + (path !== "" ? path : "—"), [
            { "act": "ok", "text": qsTr("OK") + api.tr },
        ], function(act) {});
    }
    function dirOf(path) {
        var s = String(path || "");
        return s.substring(0, s.lastIndexOf("/"));
    }
    function pickArt(key) {
        artKey = key;
        var currentFile = current(key);
        var startDir = "";
        if (currentFile && String(currentFile).indexOf("/") === 0) {
            startDir = dirOf(currentFile);
        }
        else if (page === "collection") {
            startDir = loc.file ? dirOf(loc.file) : "";
        }
        else {
            // that kind's folder, by any of its names, next to the game's other
            // art (eg. ES-DE's downloaded_media/<system>/) or in its ROM folder
            var roots = [];
            for (var slot in origSlots) {
                var files = origSlots[slot] || [];
                for (var i = 0; i < files.length; i++) {
                    if (String(files[i]).indexOf("/") === 0) {
                        var r = dirOf(dirOf(files[i]));
                        if (roots.indexOf(r) < 0)
                            roots.push(r);
                    }
                }
            }
            var gameDir = (game && game.path && String(game.path).indexOf("/") === 0) ? dirOf(game.path) : "";
            if (gameDir !== "") {
                roots.push(gameDir + "/media");
                roots.push(gameDir);
            }
            var candidates = [];
            var names = artFolders[artBase(key)] || [];
            for (var ri = 0; ri < roots.length; ri++) {
                for (var ni = 0; ni < names.length; ni++)
                    candidates.push(roots[ri] + "/" + names[ni]);
            }
            startDir = Internal.settings.firstExistingDir(candidates) || gameDir;
        }
        filePicker.pickFolders = false;
        filePicker.fileExtensions = artFilter(key);
        filePicker.openAt(startDir);
        filePicker.focus = true;
    }
    // one of each kind: picking a kind the game has replaces that one
    function addArt() {
        var entries = [];
        for (var i = 0; i < artKinds.length; i++) {
            var base = artKinds[i][0];
            entries.push({ "act": base + "#0",
                           "text": hasArt(base) ? qsTr("%1 (replaces the one there)").arg(artLabel(artKinds[i])) + api.tr : artLabel(artKinds[i]) });
        }
        chooser.openFor(qsTr("What kind?") + api.tr, entries, function(act) { root.pickArt(act); });
    }

    FilePicker {
        id: filePicker
        z: 3  // over the page's header

        fileNames: []
        fileExtensions: [".png", ".jpg"]
        infoText: qsTr("Pick the file. It's written relative to the metadata file when it's in the same folder.") + api.tr

        enabled: focus
        visible: opacity > 0.01
        opacity: focus ? 1.0 : 0.0
        Behavior on opacity { PropertyAnimation { duration: 300 } }

        onCancel: list.focus = true
        dataFolder: root.dataDir
        onPickFile: {
            if (pickFolders)
                return;
            // into the data folder, if there is one
            root.setEdit(root.artKey, root.storeArt(root.artKey, file_path));
            list.focus = true;
        }
        onPickFolder: {
            Internal.settings.dataDir = dir_path;
            // the art goes in its downloaded_media/<system>/<kind>
            root.dataDir = Internal.settings.dataDir;
            root.message = qsTr("Scraped art and art you pick go to %1/<system>/<kind> from now on.").arg(root.dataDir) + api.tr;
            pickFolders = false;
            list.focus = true;
        }
    }


    // -- Complete my library: what to fill ------------------------------------------

    PegasusOptionsDialog {
        id: completeDialog
        z: 8
        title: qsTr("Complete my library") + api.tr
        text: qsTr("Looks up only what's missing: your own edits and art are never replaced. It keeps going in the background, so you can play while it works.") + api.tr
        closeLabel: qsTr("Cancel") + api.tr
        readonly property var st: root.status || {}
        // the kinds: [key, label, missing count, the login it needs or ""]
        readonly property var kinds: [
            [ "boxes", qsTr("Boxes") + api.tr, st.box || 0, "" ],
            [ "shots", qsTr("Screenshots and title screens") + api.tr, st.shots || 0, "" ],
            [ "details", qsTr("Descriptions, genre, year") + api.tr, st.details || 0,
              (st.ss || st.launchbox) ? "" : qsTr("needs LaunchboxDB (Scraper > Account settings)") + api.tr ],
            [ "fanart", qsTr("Fan art and logos") + api.tr, st.fanart || 0,
              (st.ss || st.launchbox) ? "" : qsTr("needs LaunchboxDB (Scraper > Account settings)") + api.tr ],
            [ "videos", qsTr("Videos and manuals") + api.tr, st.videos || 0,
              st.ss ? "" : qsTr("needs ScreenScraper") + api.tr ],
        ]
        rows: {
            var out = [];
            for (var i = 0; i < kinds.length; i++) {
                var k = kinds[i];
                var on = !!root.completeWhat[k[0]] && k[3] === "";
                out.push({ "text": (on ? "☑  " : "☐  ") + k[1],
                           "value": k[3] !== "" ? k[3] : qsTr("%1 missing").arg(k[2]) + api.tr });
            }
            var using = [];
            if (st.ss) using.push("ScreenScraper");
            if (st.launchbox) using.push("LaunchboxDB");
            using.push(qsTr("checksums (Hasheous)") + api.tr);
            using.push(qsTr("libretro pictures") + api.tr);
            out.push({ "text": qsTr("Start") + api.tr, "value": qsTr("Using: %1").arg(using.join(" · ")) + api.tr });
            return out;
        }
        onActivated: {
            if (index >= kinds.length) {
                root.startComplete();
                return;
            }
            var k = kinds[index];
            if (k[3] !== "")
                return;  // needs a login first
            var w = Object.assign({}, root.completeWhat);
            w[k[0]] = !w[k[0]];
            root.completeWhat = w;
        }
        onClosed: list.focus = true
    }

    // -- One choice from a short list: unsaved changes, kind of art -----------------

    FocusScope {
        id: chooser

        property string title: ""
        property var entries: []
        property var callback: null
        property var cancelCallback: null   // what B does, when given

        anchors.fill: parent
        enabled: focus
        visible: focus
        z: 5

        function openFor(text, list_entries, cb, on_cancel) {
            title = text;
            entries = list_entries;
            callback = cb;
            cancelCallback = on_cancel || null;
            chooserList.currentIndex = 0;
            focus = true;
        }
        function cancel() {
            var cb = cancelCallback;
            cancelCallback = null;
            list.focus = true;
            if (cb)
                cb();
        }
        function done(index) {
            var cb = callback;
            var e = entries[index];
            list.focus = true;
            if (cb && e)
                cb(e.act, e);
        }

        Keys.onPressed: {
            if (event.isAutoRepeat)
                return;
            if (api.keys.isCancel(event)) {
                event.accepted = true;
                cancel();
            }
            else if (api.keys.isAccept(event)) {
                event.accepted = true;
                done(chooserList.currentIndex);
            }
        }

        Rectangle {
            anchors.fill: parent
            color: "#000"
            opacity: 0.5
            MouseArea {
                anchors.fill: parent
                acceptedButtons: Qt.LeftButton | Qt.RightButton
                onClicked: chooser.cancel()
            }
        }
        Column {
            anchors.centerIn: parent
            width: Math.min(parent.width * 0.5, vpx(560))

            Rectangle {
                width: parent.width
                height: chooserTitle.height
                color: "#444"
                Text {
                    id: chooserTitle
                    width: parent.width
                    text: chooser.title
                    color: "#eee"
                    font.family: globalFonts.sans
                    font.pixelSize: vpx(18)
                    horizontalAlignment: Text.AlignHCenter
                    // (a long path has no spaces to break at: it breaks anywhere then)
                    wrapMode: Text.Wrap
                    padding: font.pixelSize
                }
            }
            Rectangle {
                width: parent.width
                height: Math.min(chooserList.count * vpx(48), root.height * 0.5)
                color: "#333"
                ListView {
                    id: chooserList
                    anchors.fill: parent
                    clip: true
                    focus: true
                    keyNavigationWraps: true
                    // Pegasus X: focus moves at once (no slide to catch up with a held D-pad)
                    highlightMoveDuration: 0
                    model: chooser.entries
                    delegate: Rectangle {
                        width: ListView.view.width
                        height: vpx(48)
                        color: ListView.isCurrentItem ? "#585858" : "transparent"
                        readonly property bool hasValue: !!modelData.value
                        Text {
                            anchors.horizontalCenter: parent.horizontalCenter
                            anchors.verticalCenter: parent.verticalCenter
                            anchors.verticalCenterOffset: parent.hasValue ? -vpx(9) : 0
                            text: modelData.text
                            color: "#eee"
                            font.family: globalFonts.sans
                            font.pixelSize: vpx(18)
                            width: parent.width - vpx(40)
                            horizontalAlignment: Text.AlignHCenter
                            elide: Text.ElideRight
                        }
                        Text {
                            visible: parent.hasValue
                            anchors.horizontalCenter: parent.horizontalCenter
                            anchors.verticalCenter: parent.verticalCenter
                            anchors.verticalCenterOffset: vpx(11)
                            text: modelData.value || ""
                            color: "#aaa"
                            font.family: globalFonts.sans
                            font.pixelSize: vpx(14)
                            width: parent.width - vpx(40)
                            horizontalAlignment: Text.AlignHCenter
                            elide: Text.ElideMiddle
                        }
                        MouseArea {
                            anchors.fill: parent
                            onClicked: chooser.done(index)
                        }
                    }
                }
            }
        }
    }


    // -- Picking a game on RetroAchievements by hand ---------------------------------
    // the console's list (kept a week, fetched when missing), closest to the
    // game's name first; Y searches, A saves it (kept by every later match),
    // X marks the game as not on RetroAchievements

    FocusScope {
        id: raPicker

        property var gameObj: null
        property string gameTitle: ""
        property bool loading: false
        property string error: ""
        property var results: []
        property bool pending: false

        anchors.fill: parent
        enabled: focus
        visible: focus
        z: 5

        function openFor(obj, title) {
            if (!obj)
                return;
            gameObj = obj;
            gameTitle = title;
            error = "";
            results = [];
            searchInput.text = String(title || "").replace(new RegExp("\\s*[\\(\\[][^\\)\\]]*[\\)\\]]", "g"), "").trim();  // no (USA), [!]
            loading = true;
            raResults.currentIndex = 0;
            focus = true;
            raResults.focus = true;
            Internal.settings.raLoadList(obj, root.collName);
        }
        function refresh() {
            pending = false;
            if (!visible || loading || !gameObj)
                return;
            results = Internal.settings.raCandidates(gameObj, root.collName, searchInput.text);
            raResults.currentIndex = 0;
        }
        function update() {
            if (pending)
                return;
            pending = true;
            Qt.callLater(refresh);
        }
        function close() {
            list.focus = true;
        }
        function save(pick) {
            var error = Internal.settings.raSetMatch(gameObj, root.collName, pick);
            close();
            root.keepPosition(function() { root.raExtra = null; });
            root.message = error !== "" ? error
                : pick.id > 0 ? qsTr("Saved: %1 is \"%2\" on RetroAchievements.").arg(gameTitle).arg(pick.title) + api.tr
                : qsTr("Saved: %1 isn't on RetroAchievements.").arg(gameTitle) + api.tr;
        }

        Connections {
            target: Internal.settings
            function onRaListReady(error) {
                if (!raPicker.visible)
                    return;
                raPicker.loading = false;
                raPicker.error = error;
                raPicker.refresh();
            }
        }

        Keys.onPressed: {
            if (event.isAutoRepeat)
                return;
            if (api.keys.isCancel(event)) {
                event.accepted = true;
                if (raKeyboard.activeFocus)
                    raResults.focus = true;
                else
                    close();
            }
            else if (api.keys.isFilters(event) && !raKeyboard.activeFocus) {
                event.accepted = true;
                raKeyboard.focus = true;
            }
            else if (api.keys.isDetails(event) && !raKeyboard.activeFocus) {
                event.accepted = true;
                save({ "id": 0 });
            }
            else if (api.keys.isAccept(event) && raResults.activeFocus) {
                event.accepted = true;
                if (raPicker.results.length > 0)
                    save(raPicker.results[raResults.currentIndex]);
            }
        }

        Rectangle {
            anchors.fill: parent
            color: "#000"
            opacity: 0.6
            MouseArea {
                anchors.fill: parent
                acceptedButtons: Qt.LeftButton | Qt.RightButton
                onClicked: raPicker.close()
            }
        }

        Rectangle {
            id: raPanel
            anchors.horizontalCenter: parent.horizontalCenter
            y: vpx(14)
            width: Math.min(parent.width * 0.8, vpx(900))
            height: (raKeyboard.activeFocus ? raKeyboard.y - vpx(10) : raPrompts.y - vpx(10)) - y
            color: "#333"
            MouseArea { anchors.fill: parent }

            Text {
                id: raHeading
                anchors.top: parent.top
                anchors.topMargin: vpx(14)
                anchors.horizontalCenter: parent.horizontalCenter
                width: parent.width - vpx(40)
                text: qsTr("Which game is \"%1\" on RetroAchievements?").arg(raPicker.gameTitle) + api.tr
                color: "#eee"
                font.family: globalFonts.sans
                font.pixelSize: vpx(19)
                horizontalAlignment: Text.AlignHCenter
                elide: Text.ElideRight
            }
            Rectangle {
                id: raSearchBox
                anchors.top: raHeading.bottom
                anchors.topMargin: vpx(12)
                anchors.horizontalCenter: parent.horizontalCenter
                width: parent.width - vpx(40)
                height: vpx(46)
                color: "#262626"
                border.color: raKeyboard.activeFocus ? "#3aa" : "#555"
                border.width: vpx(1)
                TextInput {
                    id: searchInput
                    anchors.fill: parent
                    anchors.leftMargin: vpx(14)
                    anchors.rightMargin: vpx(14)
                    verticalAlignment: TextInput.AlignVCenter
                    color: "#eee"
                    font.family: globalFonts.sans
                    font.pixelSize: vpx(19)
                    clip: true
                    cursorVisible: raKeyboard.activeFocus
                    activeFocusOnPress: false
                    onTextChanged: raPicker.update()
                }
                Text {
                    anchors.right: parent.right
                    anchors.rightMargin: vpx(14)
                    anchors.verticalCenter: parent.verticalCenter
                    visible: !raKeyboard.activeFocus
                    text: qsTr("Y search") + api.tr
                    color: "#888"
                    font.family: globalFonts.sans
                    font.pixelSize: vpx(15)
                }
                MouseArea {
                    anchors.fill: parent
                    onClicked: raKeyboard.focus = true
                }
            }
            ListView {
                id: raResults
                anchors.top: raSearchBox.bottom
                anchors.topMargin: vpx(10)
                anchors.bottom: parent.bottom
                anchors.bottomMargin: vpx(10)
                anchors.horizontalCenter: parent.horizontalCenter
                width: parent.width - vpx(40)
                clip: true
                focus: true
                highlightMoveDuration: 0
                model: raPicker.results
                delegate: Rectangle {
                    readonly property bool on: ListView.isCurrentItem && raResults.activeFocus
                    width: ListView.view.width
                    height: vpx(52)
                    color: on ? "#3aa" : (index % 2 ? "#2e2e2e" : "transparent")
                    Text {
                        anchors.left: parent.left
                        anchors.leftMargin: vpx(14)
                        anchors.right: raCount.left
                        anchors.rightMargin: vpx(12)
                        anchors.verticalCenter: parent.verticalCenter
                        text: modelData.title
                        color: parent.on ? "#111" : "#eee"
                        font.family: globalFonts.sans
                        font.pixelSize: vpx(18)
                        elide: Text.ElideRight
                    }
                    Text {
                        id: raCount
                        anchors.right: parent.right
                        anchors.rightMargin: vpx(14)
                        anchors.verticalCenter: parent.verticalCenter
                        text: (modelData.achievements > 0
                               ? qsTr("%1 achievements · %2 points").arg(modelData.achievements).arg(modelData.points)
                               : qsTr("no achievements yet")) + api.tr
                        color: parent.on ? "#111" : "#aaa"
                        font.family: globalFonts.sans
                        font.pixelSize: vpx(15)
                    }
                    MouseArea {
                        anchors.fill: parent
                        onClicked: raPicker.save(modelData)
                    }
                }
            }
            Text {
                anchors.centerIn: raResults
                visible: raPicker.loading || raPicker.error !== "" || raPicker.results.length === 0
                width: raResults.width
                horizontalAlignment: Text.AlignHCenter
                wrapMode: Text.WordWrap
                text: raPicker.loading ? qsTr("Getting the console's list from RetroAchievements...") + api.tr
                    : raPicker.error !== "" ? raPicker.error
                    : qsTr("Nothing on RetroAchievements looks like that. Y searches another name.") + api.tr
                color: "#aaa"
                font.family: globalFonts.sans
                font.pixelSize: vpx(17)
            }
        }

        OnScreenKeyboard {
            id: raKeyboard
            visible: activeFocus
            anchors.bottom: parent.bottom
            anchors.bottomMargin: vpx(12)
            anchors.horizontalCenter: parent.horizontalCenter
            keyH: vpx(40)
            target: searchInput
            suggestionSep: "word"
            suggestions: root.wordList()
            onDone: raResults.focus = true
            onLeaveUp: raResults.focus = true
        }

        RoundPromptBar {
            id: raPrompts
            visible: !raKeyboard.activeFocus
            anchors.bottom: parent.bottom
            anchors.left: parent.left
            anchors.right: parent.right
            text: qsTr("A this is the game · Y search · X not on RetroAchievements · B cancel") + api.tr
        }
    }


    // -- Editing one field ----------------------------------------------------------

    FocusScope {
        id: fieldDialog

        property var field: null
        // a launch command wraps over several lines too (it's one line when saved);
        // lists (developer, publisher, genres) are one line, comma separated
        readonly property bool multiLine: !!field && (field.type === "multi" || field.type === "command")
        readonly property bool isCommand: !!field && field.type === "command"

        anchors.fill: parent
        enabled: focus
        visible: focus
        z: 4

        function openFor(f) {
            field = f;
            var value = root.current(f.key);
            var text = Array.isArray(value) ? value.join(f.type === "list" ? ", " : "\n") : String(value || "");
            if (f.type === "rating")
                text = text.replace("%", "");
            // a launch command starts from the one in use, to change from there
            if (f.type === "command" && text === "")
                text = root.page !== "game" ? (root.collDetails.defaultCommand || "")
                     : root.isAndroidCollection(root.collObj) ? (root.launchInfo.command || "")
                     : root.collectionLaunch;
            hint.text = "";
            if (multiLine) {
                multiInput.text = text;
                multiInput.cursorPosition = text.length;
            }
            else {
                lineInput.text = text;
                lineInput.cursorPosition = text.length;
            }
            if (f.picks && !root.pickLists[f.key]) {
                var lists = root.pickLists;
                lists[f.key] = Internal.settings.libraryValues(api.allGames, f.key);
                root.pickLists = lists;
            }
            // a list of names: the ones you have; any other text: words, as you type them
            var wordy = !f.picks && (f.type === "text" || f.type === "multi" || f.type === "list")
                        && f.key !== "shortname" && f.key !== "extensions";
            kb.suggestions = f.picks ? root.pickLists[f.key] : wordy ? root.wordList() : [];
            kb.suggestionSep = f.picks ? (multiLine ? "\n" : ",") : wordy ? "word" : "";
            kb.target = multiLine ? multiInput : lineInput;
            kb.multiLine = multiLine && !isCommand;
            kb.row = 1;
            kb.col = 0;
            focus = true;
            kb.focus = true;
        }
        // the command, under a name, into the system's emulator list
        function saveToList() {
            var command = multiInput.text.replace(/\s*\n\s*/g, " ").trim();
            if (command === "") {
                hint.text = qsTr("Type the command first.") + api.tr;
                return;
            }
            closeDialog();
            nameDialog.openForEmulator(command);
        }
        function closeDialog() {
            Qt.inputMethod.hide();
            lineInput.focus = false;
            multiInput.focus = false;
            kb.focus = false;
            list.focus = true;
        }
        function finish() {
            var f = field;
            var raw = multiLine ? multiInput.text : lineInput.text;
            var value;
            if (f.type === "list") {
                value = raw.split(/[,\n]/).map(function(x) { return x.trim(); }).filter(function(x) { return x !== ""; });
            }
            else if (f.type === "multi") {
                value = raw.replace(/\s+$/, "");
            }
            else {
                value = (f.type === "command" ? raw.replace(/\s*\n\s*/g, " ") : raw).trim();
                if (f.type === "number" && value !== "" && !/^[1-9]\d*$/.test(value)) {
                    hint.text = qsTr("Type a number from 1, eg. 2.") + api.tr;
                    return;
                }
                if (f.type === "rating" && value !== "") {
                    var n = parseInt(value, 10);
                    if (isNaN(n) || n < 0 || n > 100) {
                        hint.text = qsTr("Type a rating from 0 to 100.") + api.tr;
                        return;
                    }
                    value = n + "%";
                }
                if (f.type === "date" && value !== "" && !/^\d{4}(-\d{2}(-\d{2})?)?$/.test(value)) {
                    hint.text = qsTr("Type the date as YYYY-MM-DD (or just the year).") + api.tr;
                    return;
                }
                if ((f.key === "title" || f.key === "name" || f.key === "g:name") && value === "") {
                    hint.text = qsTr("The name can't be empty.") + api.tr;
                    return;
                }
                // the same as what it uses anyway: nothing of its own
                if (f.type === "command") {
                    if (root.page === "game" && !root.isAndroidCollection(root.collObj) && value === root.collectionLaunch)
                        value = "";
                    if (root.page === "game" && root.isAndroidCollection(root.collObj) && value === (root.launchInfo.command || ""))
                        value = "";
                    if (root.page === "collection" && (root.collDetails.launch || "") === "" && value === (root.collDetails.defaultCommand || ""))
                        value = "";
                }
            }
            closeDialog();
            root.setEdit(f.key, value);
        }
        Keys.onPressed: {
            if (api.keys.isCancel(event) && !event.isAutoRepeat) {
                event.accepted = true;
                closeDialog();
            }
        }

        Rectangle {
            anchors.fill: parent
            color: "#000"
            opacity: 0.45
            MouseArea {
                anchors.fill: parent
                acceptedButtons: Qt.LeftButton | Qt.RightButton
                onClicked: fieldDialog.closeDialog()
            }
        }

        // Pegasus' own keyboard, along the bottom: d-pad and A, or touch
        OnScreenKeyboard {
            id: kb
            anchors.bottom: parent.bottom
            anchors.bottomMargin: vpx(12)
            anchors.horizontalCenter: parent.horizontalCenter
            z: 1
            keyH: vpx(40)
            onDone: fieldDialog.finish()
            onLeaveUp: actionRow.focus = true
        }

        Rectangle {
            width: Math.min(parent.width * 0.8, vpx(900))
            height: dialogColumn.height + vpx(40)
            anchors.horizontalCenter: parent.horizontalCenter
            y: vpx(14)
            color: "#444"

            MouseArea { anchors.fill: parent }

            Column {
                id: dialogColumn
                anchors.top: parent.top
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.margins: vpx(20)
                spacing: vpx(12)

                Text {
                    width: parent.width
                    text: fieldDialog.field
                        ? (fieldDialog.field.type === "list"
                            ? qsTr("%1, separated by commas").arg(fieldDialog.field.label)
                            : fieldDialog.field.type === "date" ? qsTr("%1 (YYYY-MM-DD)").arg(fieldDialog.field.label)
                            : fieldDialog.field.type === "rating" ? qsTr("%1, from 0 to 100").arg(fieldDialog.field.label)
                            : fieldDialog.field.label) + api.tr
                        : ""
                    color: "#eee"
                    font.family: globalFonts.sans
                    font.pixelSize: vpx(19)
                    horizontalAlignment: Text.AlignHCenter
                    wrapMode: Text.WordWrap
                }

                // one line
                FocusScope {
                    id: lineBox
                    visible: !fieldDialog.multiLine
                    width: parent.width
                    height: vpx(52)
                    KeyNavigation.down: kb

                    Rectangle {
                        anchors.fill: parent
                        color: "#333"
                        border.color: lineBox.activeFocus ? "#3aa" : "#333"
                        border.width: vpx(2)
                    }
                    TextInput {
                        id: lineInput
                        focus: true
                        color: "#eee"
                        font.family: globalFonts.sans
                        font.pixelSize: vpx(20)
                        clip: true
                        verticalAlignment: TextInput.AlignVCenter
                        cursorVisible: fieldDialog.visible
                        anchors.fill: parent
                        anchors.leftMargin: vpx(14)
                        anchors.rightMargin: vpx(14)
                        inputMethodHints: fieldDialog.field && (fieldDialog.field.type === "number" || fieldDialog.field.type === "rating")
                            ? Qt.ImhDigitsOnly : Qt.ImhNone
                        activeFocusOnPress: false  // no Android keyboard: Pegasus' own is below
                        Keys.onReturnPressed: fieldDialog.finish()
                        Keys.onEnterPressed: fieldDialog.finish()
                        KeyNavigation.down: kb
                    }
                }

                // several lines (lists: one item each)
                FocusScope {
                    id: multiBox
                    visible: fieldDialog.multiLine
                    width: parent.width
                    height: fieldDialog.isCommand
                        ? Math.min(Math.max(vpx(170), multiInput.contentHeight + vpx(24)), root.height * 0.32)
                        : Math.min(Math.max(vpx(110), multiInput.contentHeight + vpx(24)), root.height * 0.2)

                    Rectangle {
                        anchors.fill: parent
                        color: "#333"
                        border.color: multiBox.activeFocus ? "#3aa" : "#333"
                        border.width: vpx(2)
                    }
                    Flickable {
                        id: multiFlick
                        anchors.fill: parent
                        anchors.margins: vpx(12)
                        clip: true
                        contentHeight: multiInput.contentHeight
                        contentWidth: width
                        function ensureVisible(r) {
                            if (contentY >= r.y)
                                contentY = r.y;
                            else if (contentY + height <= r.y + r.height)
                                contentY = r.y + r.height - height;
                        }
                        TextEdit {
                            id: multiInput
                            focus: true
                            width: multiFlick.width
                            color: "#eee"
                            font.family: globalFonts.sans
                            font.pixelSize: vpx(18)
                            wrapMode: TextEdit.Wrap
                            cursorVisible: fieldDialog.visible
                            onCursorRectangleChanged: multiFlick.ensureVisible(cursorRectangle)
                            activeFocusOnPress: false
                            // the d-pad leaves the box from its last line
                            Keys.onDownPressed: {
                                if (cursorRectangle.y + cursorRectangle.height >= contentHeight - 2) {
                                    kb.focus = true;
                                    event.accepted = true;
                                }
                                else {
                                    event.accepted = false;
                                }
                            }
                        }
                    }
                }

                Text {
                    id: hint
                    width: parent.width
                    visible: text !== ""
                    color: "#e8b06a"
                    font.family: globalFonts.sans
                    font.pixelSize: vpx(16)
                    wrapMode: Text.WordWrap
                }

                ListView {
                    id: actionRow
                    width: parent.width
                    height: vpx(46)
                    // Pegasus X: focus moves at once (no slide to catch up with a held D-pad)
                    highlightMoveDuration: 0
                    orientation: ListView.Horizontal
                    layoutDirection: Qt.RightToLeft
                    spacing: vpx(12)
                    model: (fieldDialog.isCommand && !(root.page === "game" && root.isAndroidCollection(root.collObj)))
                        ? [ { "name": "cancel", "text": qsTr("Cancel") + api.tr },
                            { "name": "clear", "text": qsTr("Clear") + api.tr },
                            { "name": "savelist", "text": qsTr("Save to the list...") + api.tr } ]
                        : [ { "name": "cancel", "text": qsTr("Cancel") + api.tr },
                            { "name": "clear", "text": qsTr("Clear") + api.tr } ]
                    KeyNavigation.down: kb

                    Keys.onPressed: {
                        if (api.keys.isAccept(event) && !event.isAutoRepeat) {
                            event.accepted = true;
                            var name = model[currentIndex].name;
                            if (name === "done")
                                fieldDialog.finish();
                            else if (name === "savelist")
                                fieldDialog.saveToList();
                            else if (name === "cancel")
                                fieldDialog.closeDialog();
                            else {
                                lineInput.text = "";
                                multiInput.text = "";
                            }
                        }
                    }

                    delegate: Rectangle {
                        readonly property bool highlighted: ListView.view.activeFocus && ListView.isCurrentItem
                        width: actionText.implicitWidth + vpx(40)
                        height: ListView.view.height
                        color: highlighted ? "#3aa" : (modelData.name === "done" ? "#555" : "#333")
                        Text {
                            id: actionText
                            text: modelData.text
                            color: parent.highlighted ? "#111" : "#eee"
                            font.family: globalFonts.sans
                            font.pixelSize: vpx(18)
                            anchors.centerIn: parent
                        }
                        MouseArea {
                            anchors.fill: parent
                            onClicked: {
                                if (modelData.name === "savelist")
                                    fieldDialog.saveToList();
                                else if (modelData.name === "done")
                                    fieldDialog.finish();
                                else if (modelData.name === "cancel")
                                    fieldDialog.closeDialog();
                                else {
                                    lineInput.text = "";
                                    multiInput.text = "";
                                }
                            }
                        }
                    }
                }
            }
        }
    }

    // -- Metadata: genres, publishers, developers and their games (a game opens on its page here) --

    AndroidAppPicker {
        id: appPicker
        startOnLoad: false
        title: qsTr("Library > App Importer") + api.tr
        reloadOnClose: false  // Library reads it in when you leave Library
        visible: focus
        z: 6
        onClose: {
            list.focus = true;
            if (appPicker.changed) {
                root.libChanged = true;
                root.message = qsTr("Your picked apps are read in once you leave Library.") + api.tr;
            }
        }
    }

    MetadataScreen {
        id: genres
        visible: focus
        z: 6
        onClose: list.focus = true
        onOpenGame: function(game) {
            list.focus = true;
            root.openGameDirect(game);
        }
    }

    // -- The scraper's matches to pick from (interactive mode, one game) -----------

    ScraperChoice {
        id: scraperChoice
        z: 9
        onFinished: list.focus = true
    }
    Connections {
        target: Internal.settings
        // Pegasus X: one pick window at a time: not while the Scraper is on top
        // (checked here: Connections.enabled needs QtQuick 2.7, this file is 2.6)
        function onScraperNeedsChoice(choice) {
            if (root.activeFocus)
                scraperChoice.openFor(choice);
        }
    }
    // waiting since before Library opened (scraping went on after you left)
    Timer {
        running: true
        interval: 300
        onTriggered: {
            var pending = Internal.settings.scraperPendingChoice();
            if (pending.candidates !== undefined)
                scraperChoice.openFor(pending);
        }
    }

    // -- A name for a new folder ---------------------------------------------------

    FocusScope {
        id: nameDialog

        property string parentPath: ""
        property string command: ""   // naming an emulator of yours, not a folder
        anchors.fill: parent
        enabled: focus
        visible: focus
        z: 6

        function back() {
            (command !== "" ? list : filePicker).focus = true;
        }
        function openForEmulator(cmd) {
            command = cmd;
            nameInput.text = "";
            nameKeyboard.row = 1;
            nameKeyboard.col = 0;
            focus = true;
            nameKeyboard.focus = true;
        }
        function openFor(path) {
            command = "";
            parentPath = path;
            nameInput.text = "";
            nameKeyboard.row = 1;
            nameKeyboard.col = 0;
            focus = true;
            nameKeyboard.focus = true;
        }
        function finish() {
            if (command !== "") {
                var label = nameInput.text.trim();
                if (label === "")
                    return;
                var cmd = command;
                list.focus = true;
                root.saveEmulator(label, cmd);
                return;
            }
            var name = nameInput.text.trim().replace(/[\\/:*?<>|\u0022]/g, "_");
            if (name === "")
                return;
            var path = parentPath + "/" + name;
            if (Internal.settings.makeDir(path))
                filePicker.openAt(path);
            filePicker.focus = true;
        }

        Keys.onPressed: {
            if (api.keys.isCancel(event) && !event.isAutoRepeat) {
                event.accepted = true;
                nameDialog.back();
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
            height: nameColumn.height + vpx(40)
            anchors.horizontalCenter: parent.horizontalCenter
            y: vpx(30)
            color: "#444"
            Column {
                id: nameColumn
                anchors.top: parent.top
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.margins: vpx(20)
                spacing: vpx(12)
                Text {
                    width: parent.width
                    text: (nameDialog.command !== ""
                           ? qsTr("A name for it in the list, eg. Xendroid Fork")
                           : qsTr("New folder in %1").arg(nameDialog.parentPath)) + api.tr
                    color: "#eee"
                    font.family: globalFonts.sans
                    font.pixelSize: vpx(18)
                    horizontalAlignment: Text.AlignHCenter
                    elide: Text.ElideMiddle
                }
                Rectangle {
                    width: parent.width
                    height: vpx(52)
                    color: "#333"
                    border.color: "#3aa"
                    border.width: vpx(2)
                    TextInput {
                        id: nameInput
                        anchors.fill: parent
                        anchors.leftMargin: vpx(14)
                        anchors.rightMargin: vpx(14)
                        verticalAlignment: TextInput.AlignVCenter
                        color: "#eee"
                        font.family: globalFonts.sans
                        font.pixelSize: vpx(20)
                        cursorVisible: nameDialog.visible
                        activeFocusOnPress: false
                        clip: true
                    }
                }
            }
        }
        OnScreenKeyboard {
            id: nameKeyboard
            anchors.bottom: parent.bottom
            anchors.bottomMargin: vpx(12)
            anchors.horizontalCenter: parent.horizontalCenter
            keyH: vpx(40)
            target: nameInput
            onDone: nameDialog.finish()
        }
    }
}
