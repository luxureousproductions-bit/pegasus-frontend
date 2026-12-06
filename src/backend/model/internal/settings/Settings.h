// Pegasus Frontend
// Copyright (C) 2017  Mátyás Mustoha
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


#pragma once

#include "AppSettings.h"
#include "KeyEditor.h"
#include "Locales.h"
#include "Themes.h"
#include "Providers.h"
#include "utils/QmlHelpers.h"

#include <QHash>
#include <QObject>
#include <QPointer>
#include <atomic>
#include <vector>


class QNetworkAccessManager;

namespace model { class Game; }
class ThemeStore;
class Updater;
namespace scraper { class Scraper; struct Job; class LaunchBoxDb; class RetroAchievements; }

namespace model {

/// Provides a settings interface for the frontend layer
class Settings : public QObject {
    Q_OBJECT

    Q_PROPERTY(bool fullscreen
               READ fullscreen WRITE setFullscreen
               NOTIFY fullscreenChanged)
    Q_PROPERTY(bool mouseSupport
               READ mouseSupport WRITE setMouseSupport
               NOTIFY mouseSupportChanged)
    Q_PROPERTY(bool verifyFiles
               READ verifyFiles WRITE setVerifyFiles
               NOTIFY verifyFilesChanged)
    Q_PROPERTY(bool scanOnLaunch
               READ scanOnLaunch WRITE setScanOnLaunch
               NOTIFY scanOnLaunchChanged)
    Q_PROPERTY(bool showMissingGames
               READ showMissingGames WRITE setShowMissingGames
               NOTIFY showMissingGamesChanged)
    Q_PROPERTY(QStringList gameDirs READ gameDirs NOTIFY gameDirsChanged)
    Q_PROPERTY(bool esdeImportSupported READ esdeImportSupported CONSTANT)
    Q_PROPERTY(QString esdeImportDir READ esdeImportDir WRITE setEsdeImportDir NOTIFY esdeImportDirChanged)
    Q_PROPERTY(bool esdeAppsAsAndroid READ esdeAppsAsAndroid WRITE setEsdeAppsAsAndroid NOTIFY esdeImportDirChanged)
    Q_PROPERTY(bool esdeGamesAsAndroid READ esdeGamesAsAndroid WRITE setEsdeGamesAsAndroid NOTIFY esdeImportDirChanged)
    /// Pegasus X: for games your own metadata defines, how much of ES-DE's data is used:
    /// "media", "fill" (details you don't have), "replace"
    Q_PROPERTY(QString esdeImportUse READ esdeImportUse WRITE setEsdeImportUse NOTIFY esdeImportDirChanged)
    Q_PROPERTY(bool esdeImportRunning READ esdeImportRunning NOTIFY esdeImportRunningChanged)
    Q_PROPERTY(bool mergeAndroid READ mergeAndroid WRITE setMergeAndroid NOTIFY libraryRulesChanged)
    /// Pegasus X: a newer build looked for when Pegasus X starts (off unless turned on)
    Q_PROPERTY(bool checkUpdatesOnStart READ checkUpdatesOnStart WRITE setCheckUpdatesOnStart NOTIFY pegasusxSettingsChanged)
    /// Pegasus X: the Pegasus X folder (settings, themes, metadata, logs, art)
    Q_PROPERTY(QString rootDir READ rootDir NOTIFY pegasusxSettingsChanged)
    Q_PROPERTY(QString defaultRootDir READ defaultRootDir CONSTANT)
    Q_PROPERTY(bool rootChosen READ rootChosen NOTIFY pegasusxSettingsChanged)
    /// no folder chosen and never asked: the setup shows at the first start
    Q_PROPERTY(bool rootSetupNeeded READ rootSetupNeeded NOTIFY pegasusxSettingsChanged)
    /// Pegasus X: first-start setup is open (SetupState.h): no theme, update
    /// checks, toasts or background ROM folder refresh until it's finished or
    /// skipped (never with --pegasusx-open or a test scrape)
    Q_PROPERTY(bool setupActive READ setupActive NOTIFY setupActiveChanged)
    /// the Pegasus X folder that couldn't be used at this start (SD card
    /// missing?), the app's own folder being used instead; else empty
    Q_PROPERTY(QString rootMissing READ rootMissing CONSTANT)
    Q_PROPERTY(QStringList androidGrantedDirs READ androidGrantedDirs NOTIFY androidDirsChanged)

    QML_CONST_PROPERTY(model::KeyEditor, keyEditor)
    QML_CONST_PROPERTY(model::Locales, locales)
    QML_CONST_PROPERTY(model::Themes, themes)
    QML_CONST_PROPERTY(model::Providers, providers)
    Q_PROPERTY(QObject* themeStore READ themeStore CONSTANT)
    Q_PROPERTY(QObject* updater READ updater CONSTANT)

public:
    explicit Settings(QObject* parent = nullptr);
    void postInit();
    /// Pegasus X: games added to the watched ROM folders while Pegasus X was
    /// away, looked for in the background once the library is up (started
    /// once; romFoldersRefreshed with how many lists were made again)
    void startRomFolderRefresh();
    /// older builds' <Pegasus X folder>/media -> downloaded_media
    void move_media_folder();

    QObject* themeStore();
    QObject* updater();
    bool checkUpdatesOnStart() const;
    void setCheckUpdatesOnStart(bool);
    QString rootDir() const;
    QString defaultRootDir() const;
    bool rootChosen() const;
    bool rootSetupNeeded() const;
    QString rootMissing() const;
    Q_INVOKABLE void setRootSetupAsked();
    /// The first-start setup's step (1-5), or 0 when it's done (kept in the
    /// app's own storage, so picking a folder in step 1 doesn't lose it)
    Q_INVOKABLE int wizardStep() const;
    Q_INVOKABLE void setWizardStep(int step);
    bool setupActive() const;
    /// setup finished or skipped: the done marker; the theme loads
    Q_INVOKABLE void finishSetup(bool skipped);
    /// the Pegasus X folder, when setup found Pegasus data in it this start
    /// (step 1 asks: use it, or start fresh); else empty
    Q_INVOKABLE QString setupFoundData() const;
    /// start fresh: what Start over deletes, deleted, then Pegasus X starts again
    Q_INVOKABLE void setupStartFresh() { startOver(); }
    /// Pegasus X closes and starts again (a new Pegasus X folder, Start over)
    Q_INVOKABLE void restartApp();
    /// Makes `dir` the Pegasus X folder (from the next start); with `move_data`,
    /// what's in the folder used now is copied there first. Returns what's
    /// wrong right away, or "" when the work started: rootDirChanged tells how
    /// it went (the copy runs in the background).
    Q_INVOKABLE QString setRootDir(const QString& dir, bool move_data);
    /// how much is in the folder used now (files, MB), for the setup
    Q_INVOKABLE QVariantMap rootDirContents() const;
    Q_INVOKABLE void quitApp();

    // Pegasus X: Settings > Backup & reset (BackupReset.h)
    /// { folder: where a backup goes by default (Download), data: the Pegasus X folder,
    ///   file: a new backup's name, busy }
    Q_INVOKABLE QVariantMap backupStatus() const;
    /// the scraped art's size: backupArtSize
    Q_INVOKABLE void requestBackupArtSize();
    /// a backup into `folder`: backupProgress, backupFinished
    Q_INVOKABLE void startBackup(const QString& folder, bool art);
    Q_INVOKABLE void cancelBackup();
    /// a backup file's { error, date, build, art, files, mb }
    Q_INVOKABLE QVariantMap backupFileInfo(const QString& path) const;
    /// restore from `path`: backupProgress, restoreFinished
    Q_INVOKABLE void startRestore(const QString& path);
    /// Start over: { remove: [{ path, what, mb }], keep: [texts], mb }
    Q_INVOKABLE QVariantMap startOverPlan() const;
    /// deletes it all, then Pegasus X starts again with setup at step 1:
    /// startOverFinished
    Q_INVOKABLE void startOver();
    /// setup again from step 1, nothing deleted: setupRequested
    Q_INVOKABLE void runSetupAgain();
    Q_INVOKABLE void closeMenu() { emit closeMenuRequested(); }
    /// the screen asked for with --pegasusx-open (testing), or empty
    Q_INVOKABLE QString startupScreen() const;
    /// Pegasus X: what the start's damaged-file recovery fixed (Recovery.h):
    /// [{ name, label, path, how ("good copy", "defaults", "put back", "left"),
    /// reason, moved: [paths in a damaged folder] }]; empty: nothing
    Q_INVOKABLE QVariantList recoveryReport() const;
    /// the game the test environment scrapes at startup (PEGASUSX_TEST_SCRAPE), or empty
    Q_INVOKABLE QString testScrapeTitle() const;
    /// the test environment: text written to PEGASUSX_TEST_DUMP (the art each game has)
    Q_INVOKABLE void testDump(const QString& text) const;
    /// the test environment: edits to save as the metadata editor does
    /// (PEGASUSX_TEST_EDITS), and each game's details (PEGASUSX_TEST_DETAILS + suffix)
    Q_INVOKABLE QVariantList testEdits() const;
    Q_INVOKABLE void testDetails(const QString& suffix, const QString& text) const;

    bool fullscreen() const { return AppSettings::general.fullscreen; }
    void setFullscreen(bool);

    bool mouseSupport() const { return AppSettings::general.mouse_support; }
    void setMouseSupport(bool);

    bool verifyFiles() const { return AppSettings::general.verify_files; }
    void setVerifyFiles(bool);

    bool scanOnLaunch() const { return AppSettings::general.scan_on_launch; }
    void setScanOnLaunch(bool);

    bool showMissingGames() const { return AppSettings::general.show_missing_games; }
    void setShowMissingGames(bool);

    QStringList gameDirs() const;
    Q_INVOKABLE void addGameDir(const QString&);
    Q_INVOKABLE void removeGameDirs(const QVariantList&);

    // Pegasus X: ES-DE import
    bool esdeImportSupported() const;
    QString esdeImportDir() const;
    void setEsdeImportDir(const QString&);
    Q_INVOKABLE QVariantList esdeImportSystems() const;
    QString esdeImportUse() const;
    void setEsdeImportUse(const QString&);
    bool esdeAppsAsAndroid() const;
    void setEsdeAppsAsAndroid(bool);
    bool esdeGamesAsAndroid() const;
    void setEsdeGamesAsAndroid(bool);
    bool esdeImportRunning() const { return m_esde_import_running; }
    /// Runs in the background: esdeImportProgress while it works, then esdeImportFinished
    Q_INVOKABLE void startEsdeImport(const QStringList& system_names);
    /// Pegasus X: a ROM folder's systems with games ([{ name, fullname, games, folders, hasGamelist, listed }])
    Q_INVOKABLE QVariantList romFolderSystems(const QString& folder);
    /// whether a folder has a Pegasus metadata file of its own
    Q_INVOKABLE bool folderHasMetadata(const QString& folder);
    /// Makes a ROM folder's game lists (background: romFolderImportFinished)
    Q_INVOKABLE void importRomFolder(const QString& folder);

    // Pegasus X: Settings > Game directory
    /// the systems in the game directory: [{ key, name, shortName, games, folders, source, file }]
    Q_INVOKABLE QVariantList gameDirectorySystems() const;
    /// every system known: [{ name, fullName, shortName, folder, extensions, inDirectory }]
    Q_INVOKABLE QVariantList knownSystems() const;
    /// a ROM folder's systems among those picked: [{ name, fullName, folders, games,
    /// ownMetadata, mediaFolder, gamelist }] plus the picked ones without a folder (games 0)
    Q_INVOKABLE QVariantList matchSystems(const QString& folder, const QStringList& picked);
    /// Pick my ROMs folder: the folders in it that aren't a system (listed, not
    /// guessed): [{ folder, system }] (system: "" for a name that isn't one; else
    /// the system it's named for, with no games of it in there)
    Q_INVOKABLE QVariantList unmatchedRomFolders(const QString& folder) const;
    /// imports these systems of a ROM folder (background: romFolderImportFinished)
    Q_INVOKABLE void importSystems(const QString& folder, const QStringList& systems);
    /// imports one folder as one system (background: romFolderImportFinished)
    Q_INVOKABLE void importFolderAs(const QString& folder, const QString& system);
    /// reads a system's folders again (background: romFolderImportFinished)
    Q_INVOKABLE void reimportSystem(const QString& key);
    /// Pegasus X: a game as its ROM folder has it (own metadata, media folders,
    /// ES-DE's gamelist and media), in the background: originalGameReady
    /// { found, folder, ownMetadata, gamelist, details, assets, error }
    Q_INVOKABLE void requestOriginalGame(const QString& collection_name, const QString& game_path);
    /// sets a system's file aside in backup/<system>/ and forgets its folders
    Q_INVOKABLE QString removeSystem(const QString& key);
    /// the ROM folders watched for new games: [{ folder, system, systems }]
    Q_INVOKABLE QVariantList watchedRomFolders() const;
    /// reads every watched folder again (background: romFolderImportFinished)
    Q_INVOKABLE void rescanRomFolders();
    /// one watched ROM folder (that folder only, not the ones next to it) no
    /// longer watched, its line out of the systems made from it; with
    /// `remove_games`, its games leave those systems (set aside in backup/).
    /// Returns how many games left
    Q_INVOKABLE int removeRomFolder(const QString& folder, bool remove_games);
    /// Pegasus X: a system's ROM folders: [{ folder, storage ("internal", "sd",
    /// ""), present, games (in the game directory from it), watched,
    /// ownMetadata (a metadata file of your own in it) }]
    Q_INVOKABLE QVariantList systemFolders(const QString& key) const;
    /// one more ROM folder for a system (its games, details, art and emulators
    /// stay; the new folder's games are added). A short reason when it can't be
    /// (already listed, inside or around a listed folder, another system's),
    /// else "" and the reading goes on in the background: romFolderImportFinished
    Q_INVOKABLE QString addSystemFolder(const QString& key, const QString& folder);
    /// one of a system's ROM folders out of it (only that folder, only that
    /// system): no longer watched, no line left; with `remove_games` its games
    /// go too (set aside in backup/). Returns how many games left (-1: error)
    Q_INVOKABLE int removeSystemFolder(const QString& key, const QString& folder, bool remove_games);
    /// Pegasus X: one of a system's ROM folders, its games restored from the
    /// metadata files of your own in it (their entries in the system file
    /// replaced as the import makes them; the file backed up first). In the
    /// background: romFolderImportFinished, with "restored" (entries replaced)
    Q_INVOKABLE void restoreOwnMetadata(const QString& key, const QString& folder);

    // Pegasus X: emulators
    Q_INVOKABLE QVariantList emulatorCollections() const;
    /// Same as emulatorCollections(), in the background: emulatorCollectionsReady
    Q_INVOKABLE void requestEmulatorCollections();
    /// Same as esdeImportSystems(), in the background: esdeImportSystemsReady
    Q_INVOKABLE void requestEsdeImportSystems();
    /// Changes the launch command of a loaded game right away (the metadata
    /// file is changed too, so this lasts until the next scan reads it)
    Q_INVOKABLE void setLiveLaunchCommand(QObject* game, const QString& command);
    Q_INVOKABLE QVariantMap gameEmulators(const QString& collection_name) const;
    /// The command the metadata had before Pegasus X changed it:
    /// { known: bool, command: string }; game_path empty for the collection
    Q_INVOKABLE QVariantMap originalLaunch(const QString& collection_name, const QString& game_path) const;
    Q_INVOKABLE QString setCollectionEmulator(const QString& collection_name, const QString& command);
    Q_INVOKABLE QString setGameEmulator(const QString& collection_name, const QString& game_path,
                                        const QString& game_title, const QString& command);
    Q_INVOKABLE QString testEmulatorCommand(const QString& command, const QString& game_path) const;

    /// Downloads ES-DE's latest Android emulator lists (emulatorListUpdated
    /// when done); they're used instead of the copy built into the app
    Q_INVOKABLE void updateEmulatorList();
    /// Pegasus X: the community launch rules (CustomRules.h): the latest
    /// release of GlazedBelmont/es-de-android-custom-systems, put in
    /// ES-DE/custom_systems; only when asked (customRulesUpdated when done)
    Q_INVOKABLE void updateCustomRules();
    /// what's there now: { text, sub, warn } for the row
    Q_INVOKABLE QVariantMap customRulesInfo() const;

    // Pegasus X: Android collections
    Q_INVOKABLE QVariantList androidApps() const;
    Q_INVOKABLE QVariantMap androidGameApps(const QString& collection_name) const;
    Q_INVOKABLE QString androidAppCommand(const QString& component) const;
    Q_INVOKABLE int matchAndroidGames(const QString& collection_name);
    Q_INVOKABLE int addAndroidGames(const QString& collection_name);
    // Emulators screen, kept responsive: reads and writes happen in the
    // background, one at a time and in order, and report back with signals
    /// The last list of emulatorCollectionsReady, to show at once
    Q_INVOKABLE QVariantList cachedEmulatorCollections() const { return m_emu_cache; }
    /// The games of a collection as { title, path, obj }, read in C++
    Q_INVOKABLE QVariantList collectionGames(QObject* collections, const QString& collection_name) const;
    /// collectionDetailsReady: { gameCommands, gameApps, apps, original, gameOriginals }
    Q_INVOKABLE void requestCollectionDetails(const QString& collection_name, bool android);
    /// Writes a launch command (game_path empty: the collection's); emulatorSaved
    Q_INVOKABLE void saveEmulator(const QString& collection_name, const QString& game_path,
                                  const QString& game_title, const QString& command);
    /// action "match" or "add"; androidGamesDone
    Q_INVOKABLE void requestAndroidGames(const QString& action, const QString& collection_name);
    /// The same command for many loaded games at once
    Q_INVOKABLE void setLiveLaunchCommands(const QVariantList& games, const QString& command);
    // Library: hidden games and collections, one Android collection
    bool mergeAndroid() const;
    void setMergeAndroid(bool);
    /// { collections: [names], games: [{ path, title, collections, kind }] }
    /// (kind: an Android entry's section when the library was last read)
    Q_INVOKABLE QVariantMap hiddenItems() const;
    /// What a game is hidden by: its first file's path, or its URI
    Q_INVOKABLE QString gameKey(QObject* game) const;
    Q_INVOKABLE void setCollectionHidden(const QString& name, bool hidden);
    Q_INVOKABLE void setGameHidden(const QString& path, const QString& title,
                                   const QStringList& collections, bool hidden);
    /// Android entries moved to "Game" / "Application" / "Emulator", by gameKey
    Q_INVOKABLE QVariantMap androidKinds() const;
    /// Moves an Android entry to a section; an empty kind: back to automatic
    Q_INVOKABLE void setAndroidKind(const QString& key, const QString& kind);
    /// Android apps to import: the installed apps that can be opened, A to
    /// Z: [{ package, label, kind, selected }]
    Q_INVOKABLE QVariantList androidAppChoices() const;
    /// ...the packages picked (empty before any is: every app imported)
    Q_INVOKABLE QStringList androidAppSelection() const;
    /// ...whether any pick is saved (a new install: yes, none picked)
    Q_INVOKABLE bool androidAppSelectionKnown() const;
    /// ...keeps the picked apps and their sections (package -> Game /
    /// Application / Emulator); read again with the library (reloadLibrary)
    Q_INVOKABLE void setAndroidAppChoices(const QStringList& packages, const QVariantMap& kinds);
    /// Puts a moved Android entry in its section right away, without reading
    /// the library again: its tags, and with Merge off, Android or Android
    /// Games. False when that can't be done live (back to automatic, or no
    /// Android Games collection yet): the library is read again instead.
    Q_INVOKABLE bool applyAndroidKind(QObject* collections, QObject* game, const QString& kind);
    /// { command, package } a game launches with now (for Android entries, the app)
    Q_INVOKABLE QVariantMap gameLaunchInfo(QObject* game) const;
    /// Removes the ES-DE import files of these folders; returns how many
    Q_INVOKABLE int deleteEsdeImport(const QStringList& folders);
    // Edit metadata
    /// { file, isImport, isNew } of where a game (or with an empty path, the collection) is saved
    Q_INVOKABLE QVariantMap metadataLocation(const QString& collection_name, const QString& game_path) const;
    /// Writes changed fields (see EsdeProvider.h); returns an error, or empty
    Q_INVOKABLE QString saveGameMetadata(const QString& collection_name, const QString& game_path,
                                         const QString& game_title, const QVariantMap& changes, QObject* game = nullptr);
    Q_INVOKABLE QString saveCollectionMetadata(const QString& collection_name, const QVariantMap& changes);
    /// Pegasus X: Library > Genres' change of a genre in many games. Each
    /// item: { obj, coll, path, title, genre } (genre: the game's whole new
    /// list). Each collection's file is backed up ("edit"), read and written
    /// once; the loaded games show it at once. Returns { saved, error }.
    Q_INVOKABLE QVariantMap saveGamesGenres(const QVariantList& games);

    // Pegasus X: Library > Metadata (Genres, Publishers, Developers). Merges are
    // aliases (MetadataAliases.h), never a change to a game's files.
    /// Every value of `field` ("genre", "publisher", "developer") in the
    /// loaded games, its spellings that differ in ways you can't see counted as
    /// one: [{ key, name, count, spellings: [{ name, count }] }], A to Z (the
    /// most used spelling is the name). Read in one pass here, its games kept
    /// for metadataGames and Merge.
    Q_INVOKABLE QVariantList metadataValues(QObject* all_games, const QString& field);
    /// The games of a value (its key): [{ obj, title, coll, spelling }], by title
    Q_INVOKABLE QVariantList metadataGames(const QString& field, const QString& key) const;
    /// Suggested merges, looked for in the background (never applied):
    /// metadataSuggested(field, [{ level (0 near-certain, 1 regional, 2 maybe),
    /// games, values: [{ key, name, count }] }], ms)
    Q_INVOKABLE void metadataSuggest(const QString& field);
    /// Merged names: [{ to, key, from: [{ name, count }], games }]
    Q_INVOKABLE QVariantList metadataMerged(const QString& field) const;
    /// Every spelling of these values (keys) shown as `to`: saved, and the
    /// loaded games show it at once. { error, spellings, games }
    Q_INVOKABLE QVariantMap metadataMerge(QObject* all_games, const QString& field, const QStringList& keys, const QString& to);
    /// Undo: the spellings shown as `to` shown as they are again. { error, spellings, games }
    Q_INVOKABLE QVariantMap metadataUndo(QObject* all_games, const QString& field, const QString& to);
    /// A game's list as its files have it (before merges)
    Q_INVOKABLE QStringList rawValues(QObject* game, const QString& field) const;
    /// A spelling as it's shown (its merge's name, or itself)
    Q_INVOKABLE QString shownValue(const QString& field, const QString& spelling) const;
    /// { shortname, extensions, launch, defaultLabel, defaultCommand } of a collection
    Q_INVOKABLE QVariantMap collectionDetails(const QString& collection_name) const;
    /// The emulators of a collection's system: [{ label, command, installed, recommended, retroarch }]
    Q_INVOKABLE QVariantList emulatorChoices(const QString& collection_name, const QString& short_name,
                                             const QString& rom_root) const;
    /// Saves an emulator of yours (a name and a command) for a collection's
    /// system; with `remove`, forgets it. Returns an error, or empty.
    Q_INVOKABLE QString saveCustomEmulator(const QString& collection_name, const QString& short_name,
                                           const QString& label, const QString& command, bool remove);
    /// Days since ES-DE's emulator list was downloaded, -1 if never
    Q_INVOKABLE int emulatorListAgeDays() const;

    // Scraper (Settings > Library > Scraper)
    /// Every scraper setting, with its default when it was never set
    Q_INVOKABLE QVariantMap scraperSettings() const;
    Q_INVOKABLE void setScraperSetting(const QString& key, const QVariant& value);
    /// Whether this build has the app's ScreenScraper developer login
    Q_INVOKABLE bool scraperHasScreenScraper() const;
    /// Asks ScreenScraper whether the login works
    /// (scraperAccountsChecked)
    Q_INVOKABLE void checkScraperAccounts();
    /// Scrapes the games the Scraper settings pick (systems and filter);
    /// returns an error, or empty when it started (scraperProgress, scraperFinished)
    Q_INVOKABLE QString startScraper(QObject* collections);
    Q_INVOKABLE QString startMiximageGenerator(QObject* collections);
    /// Pegasus X: only the ESRB descriptors step, for the picked systems'
    /// games with an x-esrb letter and no x-esrb-descriptors line
    Q_INVOKABLE QString startEsrbDescriptors(QObject* collections);
    /// the games the ESRB server had nothing for, remembered (skipped unless
    /// Retry games with nothing found / Overwrite): their paths
    Q_INVOKABLE QStringList esrbNothingPaths() const;
    /// Pegasus X: Find solid-colour art: the scraped art looked through
    /// (solidArtProgress, then solidArtScanned with what's placeholder art);
    /// "" when it started
    Q_INVOKABLE QString scanSolidArt();
    /// ...the ones listed deleted (each checked again first); { deleted,
    /// skipped, games (metadata updated), error }
    Q_INVOKABLE QVariantMap deleteSolidArt(QObject* collections, const QStringList& paths);
    Q_INVOKABLE void stopScraper();
    /// Interactive mode: the match picked (index in the choice's candidates),
    /// a new search name, or this game skipped
    Q_INVOKABLE void scraperChoose(int index);
    Q_INVOKABLE void scraperRefine(const QString& search_name);
    Q_INVOKABLE void scraperSkip();
    /// the picker highlighted a match: its picture is fetched next
    Q_INVOKABLE void scraperThumbFirst(int index);
    /// The choice waiting for a pick (see scraperNeedsChoice), or empty
    Q_INVOKABLE QVariantMap scraperPendingChoice() const;
    /// Scrapes one game (Library's game page) with the Scraper settings;
    /// `overwrite`: replace what it has, else only fill what's empty
    Q_INVOKABLE QString scrapeGame(QObject* game, const QString& collection_name, bool overwrite);
    /// Scrapes one collection with the Scraper's settings: `filter` "missing"
    /// (games missing details or art), "all" (fill what's empty) or "replace"
    /// (every game, replacing what's found). Returns an error, or empty
    Q_INVOKABLE QString scrapeCollection(QObject* collections, const QString& collection_name, const QString& filter);
    /// { running, done, total, current, title, result, ok, saved, notFound, failed, stopReason }
    Q_INVOKABLE QVariantMap scraperState() const;

    // Pegasus X: the LaunchBox database (a source without a login)
    /// { present, date, size, platforms, games, working, stage, progress, error }
    Q_INVOKABLE QVariantMap launchBoxStatus();
    /// downloads it (when missing or old, or `force`) and reads it in for the
    /// library's systems (launchBoxProgress, launchBoxFinished)
    Q_INVOKABLE void launchBoxUpdate(QObject* collections, bool force);
    Q_INVOKABLE void launchBoxCancel();
    /// Pegasus X: every LaunchBox platform: [{ name, games, saved }], A to Z
    /// (empty before the database was first read)
    Q_INVOKABLE QVariantList launchBoxPlatforms() const;
    /// Pegasus X: one more platform saved (read from the download, which is
    /// downloaded first if missing; launchBoxProgress, launchBoxFinished)
    Q_INVOKABLE void launchBoxAddPlatforms(const QStringList& platforms);
    /// Pegasus X: a saved platform's list removed, unless a collection of
    /// yours needs it; returns an error, or empty
    Q_INVOKABLE QString launchBoxRemovePlatform(QObject* collections, const QString& platform);
    /// Pegasus X: a platform's games closest to a name (Needs your check's
    /// system search): [{ id, name, info, score }]
    Q_INVOKABLE QVariantList launchBoxSearchOn(const QString& platform, const QString& name);
    /// the test environment: read the LaunchBox database in before the test scrape
    Q_INVOKABLE bool testLaunchBox() const { return qEnvironmentVariable("PEGASUSX_TEST_LAUNCHBOX") == QLatin1String("1"); }

    // Pegasus X: RetroAchievements (Settings > Library > RetroAchievements)
    /// { user, key, icons, autoRefresh }
    Q_INVOKABLE QVariantMap raSettings() const;
    Q_INVOKABLE void setRaSetting(const QString& key, const QVariant& value);
    /// raLoginChecked({ ok, text })
    Q_INVOKABLE void raCheckLogin();
    /// matches every game (or with `only_new`, the ones not checked yet):
    /// raProgress, then raFinished { matched, withAchievements, notFound,
    /// unsupported, progress, error }. Returns an error, or empty
    Q_INVOKABLE QString raMatch(QObject* collections, bool only_new);
    /// your progress on the matched games again (raProgress, raFinished)
    Q_INVOKABLE QString raRefreshProgress(QObject* collections);
    /// one game, hashed and looked up again
    Q_INVOKABLE QString raCheckGame(QObject* game, const QString& collection_name);
    /// matches one collection's games (picks made by hand are kept)
    Q_INVOKABLE QString raMatchCollection(QObject* collections, const QString& collection_name);
    /// picking a game by hand: makes sure its console's list is here,
    /// then raListReady(error) (empty error: raCandidates can be asked)
    Q_INVOKABLE void raLoadList(QObject* game, const QString& collection_name);
    /// the console's games looking like `query`, best first: [{ id, title, achievements, points, icon }]
    Q_INVOKABLE QVariantList raCandidates(QObject* game, const QString& collection_name, const QString& query) const;
    /// saves a game picked by hand ({ id, title, achievements, points }; id 0:
    /// not on RetroAchievements), kept by every later match; shows at once
    Q_INVOKABLE QString raSetMatch(QObject* game, const QString& collection_name, const QVariantMap& pick);
    /// the RA console id of a game in a collection (0: none)
    Q_INVOKABLE int raConsoleOf(QObject* game, const QString& collection_name) const;
    /// the versions RA unlocks for, of a matched game: raHashesReady(id, [{ md5, name, labels }], error)
    Q_INVOKABLE void raLoadHashes(QObject* game);
    Q_INVOKABLE void raStop();
    /// the cached game lists removed (downloaded again on the next match)
    Q_INVOKABLE void raForgetLists();
    /// a game's entries starting with `prefix` as in its file now (key -> values)
    Q_INVOKABLE QVariantMap gameExtraFields(const QString& collection_name, const QString& game_path, const QString& prefix) const;
    /// { running, stage, done, total }
    Q_INVOKABLE QVariantMap raState() const;
    /// of the library as loaded: { games, checked, matched, withAchievements,
    /// notFound, unsupported, earned, total, lists, listsDate }
    Q_INVOKABLE QVariantMap raStatus(QObject* collections) const;
    /// Pegasus X: the games raStatus counts as wrongVersion (on RA with
    /// achievements, not this file), all systems, by title: [{ title,
    /// collection, raTitle, achievements, hash, game }]. Stored results only.
    Q_INVOKABLE QVariantList raWrongVersionGames(QObject* collections) const;
    /// a game just played: its progress again, in the background (Auto refresh)
    void raAfterGame(model::Game* game);

    // Pegasus X: play times on Android, from the usage history
    /// Android's "Usage access" given to Pegasus X (false elsewhere)
    Q_INVOKABLE bool playtimeUsageAccess() const;
    /// Android's Usage access settings page
    Q_INVOKABLE void openUsageAccess();

    // Pegasus X: Settings > Library's status rows
    /// { games, box, shots, details, fanart, videos, any (games missing what
    /// Complete my library fills by default), review, collections: { name: missing art },
    /// ss, launchbox (sources there) }
    Q_INVOKABLE QVariantMap libraryStatus(QObject* collections) const;
    /// Pegasus X: backups (backup/<system>/) and games whose files are gone
    /// { backupFiles, backupMB, goneGames, goneFiles, goneTitles }
    Q_INVOKABLE QVariantMap libraryHousekeeping() const;
    /// the same in the background (it checks every game's file: slow on a
    /// big card): libraryHousekeepingReady
    Q_INVOKABLE void requestLibraryHousekeeping();
    Q_INVOKABLE int clearBackups();
    /// sets aside the entries and scraped art of games whose files are gone
    /// (into backup/<system>/cleanup/); the library is read again
    Q_INVOKABLE QVariantMap cleanUpGoneGames();
    /// Complete my library: only what's missing, the kinds ticked in `what`
    /// { boxes, shots, details, fanart, videos }; games it isn't sure about go
    /// to Needs your check. Returns an error, or empty when it started
    Q_INVOKABLE QString completeLibrary(QObject* collections, const QVariantMap& what);
    /// Needs your check: [{ path, title, collection, system, closest, info, score, launchbox }]
    Q_INVOKABLE QVariantList reviewList() const;
    /// a game there: "use" its closest match (LaunchBox id), or "choose" from the matches
    Q_INVOKABLE QString reviewScrape(QObject* collections, const QString& path, const QString& mode, int launchbox_id,
                                     const QString& launchbox_platform = QString());
    /// never scraped again (Complete my library, the Scraper's runs)
    Q_INVOKABLE void setNeverScrape(const QString& path, const QString& title, bool never);
    /// Pegasus X: what the scraper did lately (Library > Scraper > Log)
    Q_INVOKABLE QStringList scraperLog() const;
    /// Settings > Library is open: it reads the library again when you leave;
    /// otherwise a finished scrape does it
    Q_PROPERTY(bool libraryOpen MEMBER m_library_open)

    // Pegasus X's data folder: where art you pick (and later, scraped art) is kept
    Q_PROPERTY(QString dataDir READ dataDir WRITE setDataDir NOTIFY dataDirChanged)
    /// The folder a file browser was last used in (its "Last folder" jump)
    Q_PROPERTY(QString lastBrowseFolder READ lastBrowseFolder WRITE setLastBrowseFolder NOTIFY lastBrowseFolderChanged)
    QString lastBrowseFolder() const;
    void setLastBrowseFolder(const QString&);
    /// The last 5 folders file browsers were used in, newest first
    Q_PROPERTY(QStringList recentBrowseFolders READ recentBrowseFolders NOTIFY lastBrowseFolderChanged)
    QStringList recentBrowseFolders() const;
    /// Asked once whether to set up the data folder
    Q_PROPERTY(bool dataDirAsked READ dataDirAsked WRITE setDataDirAsked NOTIFY dataDirChanged)
    bool dataDirAsked() const;
    void setDataDirAsked(bool);
    QString dataDir() const;
    void setDataDir(const QString&);
    /// Makes a folder (and the ones above it); true if it exists now
    Q_INVOKABLE bool makeDir(const QString& path) const;
    /// A copy of `source` in the data folder (<data>/<collection>/<kind>/<name>.<ext>),
    /// or `source` itself if there's no data folder, it's already in it, or copying fails
    Q_INVOKABLE QString importArt(const QString& source, const QString& collection_name,
                                  const QString& kind_folder, const QString& name, const QString& short_name) const;
    /// The first of these folders that exists, or empty
    Q_INVOKABLE QString firstExistingDir(const QStringList& paths) const;
    /// Every genre used in the library, A to Z
    Q_INVOKABLE QStringList libraryGenres(QObject* all_games) const;
    Q_INVOKABLE QStringList libraryValues(QObject* all_games, const QString& field) const;
    /// every word in the library (titles, descriptions, names, genres), the
    /// most used first: the keyboard's word suggestions (read once per library)
    Q_INVOKABLE QStringList libraryWords(QObject* all_games);
    /// Reads the games again from the cache (quick), applying the changes
    Q_INVOKABLE void reloadLibrary();
    /// Settings' "Reload all games": scans again and lands on the theme
    /// (reloadAllRequested, then the scan), the menu closed
    Q_INVOKABLE void reloadAllGames();
    /// The current theme's own art for a system, found by the collection's
    /// short name (or name) in the theme's folder: { logo, background } paths
    /// (empty when the theme has none, or isn't a folder on disk)
    Q_INVOKABLE QVariantMap themeSystemArt(const QString& collection_name, const QString& short_name) const;
    /// Where the emulator list comes from, eg. "Downloaded Oct 20, 2026"
    Q_INVOKABLE QString emulatorListInfo() const;

    QStringList androidGrantedDirs() const;
    Q_INVOKABLE void requestAndroidDir();

    Q_INVOKABLE void reloadProviders();

signals:
    /// Library > Metadata: its suggestions are ready (metadataSuggest)
    void metadataSuggested(QString field, QVariantList suggestions, int ms);
    void pegasusxSettingsChanged();
    /// setRootDir finished: `error` is empty when the folder is set
    void rootDirChanged(QString error);
    /// Pegasus X: setRootDir's copy as it goes: { bytes, totalBytes, files,
    /// totalFiles, file (the one now), stage ("copying", "paths": fixing the
    /// paths in the copied files) }
    void rootDirProgress(QVariantMap progress);
    void solidArtProgress(int done, int total);
    /// [{ path, rel, why, colour, share, bytes }]
    void solidArtScanned(QVariantList found);
    // Pegasus X: Backup & reset
    void backupArtSize(double mb);
    void backupProgress(int percent);
    void backupFinished(QString path, QString error);
    void restoreFinished(QVariantMap result);
    void startOverFinished(QString error);
    /// first-time setup to open now (Run setup again)
    void setupRequested(bool reload);
    void setupActiveChanged();
    /// Start over deleted Pegasus X's data: what's held in memory goes too
    /// (the theme's settings, api.memory)
    void dataWiped();
    /// Pegasus X: the theme in use was updated in the theme downloader: built again
    void currentThemeUpdated();
    /// Pegasus X: the menu closes, back to the theme (eg. "Use it now")
    void closeMenuRequested();
    /// { ss: text, ssOk }
    void scraperAccountsChecked(QVariantMap result);
    void scraperProgress(QVariantMap state);
    /// { title, collection, searchName, source, candidates: [...] }
    void scraperNeedsChoice(QVariantMap choice);
    /// a match's picture arrived (url: a local file) or didn't (error)
    void scraperThumb(int index, QString url, int error);
    void reloadAllRequested();
    void scraperFinished(QVariantMap state);
    void launchBoxProgress(QVariantMap status);
    void launchBoxFinished(QVariantMap status);
    void fullscreenChanged();
    void mouseSupportChanged();
    void verifyFilesChanged();
    void scanOnLaunchChanged();
    void showMissingGamesChanged();
    void gameDirsChanged();
    void esdeImportDirChanged();
    void esdeImportRunningChanged();
    void esdeImportProgress(int done, int total, QString system);
    void esdeImportFinished(QVariantMap result);
    void romFolderImportFinished(QVariantMap result);
    void romFoldersRefreshed(int lists);
    void originalGameReady(QString game_path, QVariantMap result);
    void raProgress(QVariantMap state);
    void raFinished(QVariantMap result);
    void raLoginChecked(QVariantMap result);
    void raListReady(QString error);
    void raHashesReady(int id, QVariantList hashes, QString error);
    void libraryHousekeepingReady(QVariantMap result);
    void emulatorCollectionsReady(QVariantList collections);
    void collectionDetailsReady(QString collection, QVariantMap details);
    void emulatorSaved(QString collection, QString gamePath, QString error);
    void androidGamesDone(QString action, QString collection, int count);
    void emulatorListUpdated(bool ok, QString message);
    void customRulesUpdated(bool ok, QString message, QString detail);
    void esdeImportSystemsReady(QVariantList systems);
    void androidDirsChanged();
    void providerReloadingRequested();
    void libraryReloadRequested();
    void libraryRulesChanged();
    void dataDirChanged();
    void lastBrowseFolderChanged();

private:
    QStringList m_words;       ///< libraryWords, for this many games:
    int m_words_games = -1;
    bool m_esde_import_running = false;
    bool m_rom_refresh_started = false;
    QNetworkAccessManager* m_netman = nullptr;
    bool m_custom_rules_busy = false;  // Update custom emulator rules running
    std::atomic<bool> m_backup_cancel { false };
    bool m_backup_busy = false;
    bool m_solid_scanning = false;   ///< Find solid-colour art looking
    bool m_setup_active = false;
    bool m_restarting = false;
    scraper::Scraper* m_scraper = nullptr;
    mutable scraper::LaunchBoxDb* m_launchbox = nullptr;
    scraper::LaunchBoxDb& launchBox() const;
    scraper::RetroAchievements* m_ra = nullptr;
    bool m_ra_quiet = false;  ///< a run after a game: no library read when it's done
    scraper::RetroAchievements& ra();
    QString raStart(QObject* collections, bool only_new, bool progress_only, model::Game* one_game, const QString& one_collection,
                    const QString& only_collection = QString());
    QPointer<model::Game> m_single_game;
    // Library > Metadata: the last read of each field (metadataValues)
    struct MetaGroup {
        QString key;
        QString name;
        int count = 0;
        QHash<QString, int> spellings;   ///< as shown
        QHash<QString, int> raws;        ///< as the files have them
        std::vector<std::pair<QPointer<model::Game>, QString>> games;  ///< and its spelling
    };
    std::vector<MetaGroup> m_meta[3];
    QHash<QString, int> m_meta_index[3];   ///< key -> m_meta
    QHash<QString, int> m_meta_raw_count[3];  ///< a spelling as the files have it -> games
    int m_meta_gen = 0;
    QHash<QString, QPointer<model::Game>> m_scrape_games;  ///< the games of the run, by path (updated in place when saved)
    int m_scrape_unapplied = 0;                            ///< saved games no longer loaded (a read is needed)
    QHash<QString, QPointer<model::Game>> m_ra_games;
    ThemeStore* m_theme_store = nullptr;
    Updater* m_updater = nullptr;
    QString startScraperWith(QObject* collections, bool offline, const QVariantMap& overrides = QVariantMap());  ///< scraped alone: updated when done
    QString runScraper(std::vector<scraper::Job>&& jobs, const QVariantMap& settings);
    bool m_library_open = false;
    QVariantList m_emu_cache;
    QVariantList m_android_apps_cache;
};

} // namespace model
