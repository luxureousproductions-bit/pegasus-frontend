# Pegasus X changelog

Newest first. Each entry is one commit on `pegasus-x`, so any of them can be
rolled back on its own with `git revert <commit>`.

## 2026-12-14

### Library: a game's File row shows its full path; no Extensions row

- **What:** on a game's page in Library, the File row (below Title) can now
  be selected like the other rows: A / Enter, a click or a tap opens a
  dialog with the game file's full path (the row only has room for part of
  it); A or B closes it. A collection's page no longer has an Extensions
  row: Pegasus X finds the games by their file types without it.
- **Why:** you asked for it: the File row showed a cut-off path that couldn't
  be opened, and Extensions was almost always empty (it only showed an
  `extensions:` line the collection's own metadata file has).
- **How:** the File row is a row of its own kind (it was an info line,
  which can't be selected) and opens the editor's usual dialog with an OK
  button. That dialog's text now also breaks inside a word that's too long
  for a line (a path has no spaces), instead of running past the edge.
- **Not changed:** an `extensions:` line already in a metadata file stays
  and still works (it just isn't shown or edited here); the file itself (no
  renaming); the other rows, keys and touch; themes; stock Pegasus.
- **Tests:** checks.py and dupprops.py pass on MetadataEditor.qml. Locally,
  desktop build: a collection page (GameCube) shows Name, Short name,
  Emulator, no Extensions; on Metroid Prime's page, D-pad Down to File and
  Enter opened the dialog with the full path wrapped over three lines; Enter
  closed it; a mouse click on the row opened it again; Escape (B) closed
  it; X on the row did nothing; no QML errors. The test environment's
  Library step (12 Downs on a collection page, then Enter) now lands on the
  first game, one row further, as the Extensions row is gone: only a
  screenshot is taken there.
- **Files:** `src/frontend/menu/settings/MetadataEditor.qml`, `CHANGELOG.md`.
- **Commit:** "Library: a game's File row shows its full path; no Extensions row".

### Nintendo Switch takes .nup too; Peanuts Native for Switch and Switch 2

- **What:** `.nup` files (Peanuts Native's packages) in a Nintendo Switch
  folder are now Switch games, eg. a Switch game with its Switch 2 update,
  which stays a Switch game; before, only Nintendo Switch 2 took them and a
  Switch folder skipped them. Peanuts Native is now an emulator Pegasus X
  knows: it's offered in Library for Nintendo Switch and Nintendo Switch 2
  (for the system or for one game), and it's how a Switch 2 game launches
  when nothing else is set. For Nintendo Switch, ES-DE's emulators stay
  first and its default (Eden) is still the default: pick Peanuts Native in
  Library for the .nup games (or the whole system). As for every system, if
  the default emulator isn't installed, the first installed one is used.
- **Why:** the .nup games of a Switch collection didn't show up, and Peanuts
  Native couldn't be picked anywhere, for Switch or Switch 2.
- **How:** Pegasus X's own systems file (`pegasusx_systems.xml`) now also
  adds to a system that's already there (ES-DE's, or your ES-DE
  custom_systems one): the file types and emulators it doesn't have yet,
  after its own; a system that isn't there is still added as it is. Library
  reads that file too now (it didn't, so Switch 2 had no emulators there).
  Peanuts Native is in a new file of the same kind, `pegasusx_find_rules.xml`
  (`dev.nxnative.android.peanuts/.Launch`, the game file's path in the
  `game` extra, as Peanuts Native's Launch screen takes it), read after
  ES-DE's lists, so an emulator of the same name there wins. ES-DE's own
  files aren't edited (the Android build refreshes them from ES-DE).
- **Not changed:** ES-DE's files, the other systems and their emulators,
  launch lines you've set (collection or game), where Switch 2 games go (the
  switch2 folder), art, scraping, MainActivity, the power menu service,
  themes. Stock Pegasus: no such files.
- **Tests:** the test environment's Switch folder has a .nsp and a .nup now,
  and its check expects both in Nintendo Switch (it checked the .nup was
  left out before); Nintendo Switch 2 still gets its .nup and no launch line
  written into its file. Locally (desktop build with the test environment's
  ES-DE code, not committed): a small program on a switch folder (a .nsp and
  a .nup) and a switch2 folder (a .nup) found 2 Switch games and 1 Switch 2
  game; Library's choices for Nintendo Switch were ES-DE's (Eden first and
  recommended) and then Peanuts Native, launching `am start -n
  dev.nxnative.android.peanuts/dev.nxnative.android.peanuts.Launch -e game
  {file.path}`; for Nintendo Switch 2, Peanuts Native (it had none before).
  The unit tests pass (three QML tests can't run locally: no QtTest QML
  module here). The test environment couldn't finish its first-start setup
  locally, so its results come from CI only.
- **Files:** `src/backend/providers/esde/EsdeProvider.cpp`,
  `src/backend/providers/esde/resources/pegasusx_systems.xml`,
  `src/backend/providers/esde/resources/pegasusx_find_rules.xml` (new),
  `src/backend/providers/esde/esde.qrc`,
  `src/backend/providers/esde/resources/README.md`,
  `tests/testenv/fixture.sh`, `tests/testenv/run.sh`, `CHANGELOG.md`.
- **Commit:** "Nintendo Switch takes .nup too; Peanuts Native for Switch and Switch 2".

## 2026-12-10

### Home button: closes Pegasus X's menu first, then the theme shows its Home

- **What:** a Home press while Pegasus X's own menu is open (the main menu,
  Settings, any screen or dialog in it, or a Shutdown / Restart dialog opened
  from it) now closes all of it and gives the focus back to the theme, and the
  theme gets `api.device.homeButtonClosedMenu()` (new) instead of
  `homeButtonPressed()`, so it can show its Home page with the Guide closed.
  Nothing is saved that wasn't: settings are saved as they're changed and
  edits as they're confirmed; an open screen or dialog is just dropped (no
  screen saves anything as it closes). With the theme in front, Home still
  sends `homeButtonPressed()` (its Guide), and from a game or another app it
  still only brings Pegasus X back. With another Pegasus X screen over the
  theme (first-start setup, the splash, the recovery notice, the update
  prompt, the multi-file picker, a message), the press is left alone: it
  isn't sent to the theme behind it.
- **Why:** 2308: Home with Settings open reached the theme as "open Guide"
  while Pegasus X's menu stayed open over it; the menu was only closed later
  (B), and the theme came back with its focus and prompts gone.
- **How:** DeviceInfo now sends a Home press to main.qml first
  (`homeButtonRequested`, for Pegasus X itself, not themes); main.qml closes
  the menu with its own `closeAll()` (as after Reload all games), or passes
  the press on with `api.device.deliverHomeButton()`: `homeButtonPressed()`,
  or `homeButtonClosedMenu()` after closing the menu.
- **Not changed:** when a press counts (only with Pegasus X already in
  front), `homeButtonSupported`, the Guide button, Power and the power menu
  service, the search keyboard, the theme. Stock Pegasus: no such signals.
- **Tests:** a local desktop build of this tree with a test-only trigger (not
  committed) and a test theme that counts both signals, with screenshots:
  Home from the main menu, Settings, a Settings screen (Game directory), a
  dialog in one (Advanced > Pegasus X folder: nothing changed), the Shutdown
  dialog from the menu (not confirmed): each time the menu closed, the theme
  had the focus back and got `homeButtonClosedMenu()` only; with the theme in
  front, two presses: `homeButtonPressed()` twice; over setup and the update
  prompt: left alone; the menu opens as before afterwards. The Android
  build, the compile check and the test environment. Not run on a device.
- **Files:** src/backend/model/device/DeviceInfo.{h,cpp}, src/frontend/main.qml,
  CHANGELOG.md.
- **Commit:** "Home button: closes Pegasus X's menu first, then the theme shows its Home".

## 2026-12-09

### No blue box around text fields: Qt's QtEditText patched in the Android build

- **What:** every APK the Android workflow builds now has Qt's `QtEditText`
  (the invisible native view Qt puts over a text field, such as the search
  box, so Android's keyboard can type into it) with Android 8+'s default
  focus highlight off from the moment it's made. Brought in from upstream
  PR #1187 (mmatyas/pegasus-frontend), adapted to Pegasus X's build.
- **Why:** Qt 5.15.10 moves that view over the text field and gives it
  focus when the keyboard comes up, and doesn't take the focus back when
  the keyboard goes, so Android kept drawing its focus highlight (the "blue
  box") where the field was. Pegasus X already turned that highlight off
  from MainActivity since 2026-10-19 (a focus listener on every view, as it
  gets focus); with the patch, QtEditText never has it, so it can't show
  for a moment before the listener runs, and it doesn't depend on the
  listener.
- **How:** a new workflow step, "Patch Qt Android focus highlight", right
  after Install Qt (the same Qt 5.15.10 download upstream uses): it
  downloads Qt's own `QtEditText.java` for 5.15.10 (qtbase tag
  `v5.15.10-lts-lgpl`), applies `etc/patches/qt-5.15.10-android-disable-focus-highlight.patch`
  (two lines in its constructor: `setDefaultFocusHighlightEnabled(false)` on
  API 26+), compiles it with the workflow's JDK 17 for Java 8 against Qt's
  `QtAndroid.jar` and the android-30 `android.jar` (the platform the APK is
  packaged for; else the newest installed), puts the class back into
  `QtAndroid.jar`, and checks with `javap` that the call is in it. The build
  then packages that jar into both APKs (armeabi-v7a, arm64-v8a) as before.
  If the download, the patch, the compile or the check fails, the build
  stops, so no APK goes out without it. Differences from upstream: the
  patch file is generated from the real 5.15.10 source and applies exactly
  (upstream's hunk header is one line off and only applies through
  `patch`'s fuzz); android-30 first; `-nowarn`; a notice in the run summary.
- **Not changed:** typing, the keyboard, focus moving into and out of text
  fields, the theme's own focus look, MainActivity's listener (kept), the
  app's code, art, launch commands, keyboard / mouse / touch handling,
  performance (nothing runs at runtime that didn't before). Desktop and
  other platforms: not affected (the step is Android-only).
- **Tests:** the patch file applied to Qt's real 5.15.10 `QtEditText.java`
  here: no fuzz, the result has exactly the two lines added. The Android
  workflow's own `javap` check (the call is in the jar) and both APK builds.
  Not run on a device.
- **Files:** .github/workflows/android.yml,
  etc/patches/qt-5.15.10-android-disable-focus-highlight.patch (new),
  CHANGELOG.md.
- **Commit:** "No blue box around text fields: Qt's QtEditText patched in the Android build".

## 2026-12-08

### Home button: only a press with Pegasus X in front reaches the theme

- **What:** `api.device.homeButtonPressed()` now comes only for a Home
  press while Pegasus X is already the app in front. The press that brings
  Pegasus X back from a game or another app (Android settings too) only
  brings it back: no signal, so the theme's Guide stays as it was (with XBSX
  379, closed). Pressed again in Pegasus X: the signal (379: the Guide
  opens; again: it closes).
- **Why:** 2306 sent it for both, so coming back from a game with Home
  opened the Guide.
- **How:** in `MainActivity.onNewIntent` (Home's ACTION_MAIN +
  CATEGORY_HOME, as before), "already in front" is: the window has the focus
  and the intent isn't flagged `FLAG_ACTIVITY_BROUGHT_TO_FRONT`, as Android's
  own launcher (Launcher3) tells them apart. A press with the notification
  shade or a system dialog over Pegasus X (no window focus) isn't passed on
  either. The log says which it was.
- **Not changed:** `homeButtonSupported`, what Home does (Pegasus X comes to
  the front), startup, resume, screen on (still never sent), the Guide
  button, the power menu service, the theme. No permission, no key events.
- **Tests:** the Android build and the compile check. Not run on a device.
- **Files:** src/app/platform/android/src/org/pegasus_frontend/android/MainActivity.java,
  src/backend/model/device/DeviceInfo.h (its comment), CHANGELOG.md.
- **Commit:** "Home button: only a press with Pegasus X in front reaches the theme".

### Home button for themes: api.device.homeButtonPressed (default home app)

- **What:** with Pegasus X as the default home app, pressing the device's
  Home button now reaches the theme, so it can open its Guide:
  - `api.device.homeButtonPressed()`: a signal, once for each Home press.
  - `api.device.homeButtonSupported` (bool, notifies
    `homeButtonChanged`): Pegasus X is the default home app, so Home presses
    can come. Read at start and each time Pegasus X comes back to the front
    (eg. after changing the default home app in Android settings). Not on
    Android: false, and the signal never comes.
  - A theme checks `api.device.homeButtonSupported !== undefined` first
    (stock Pegasus and older builds have neither).
- **How it's told apart:** Android's launcher route, not key events. For
  Home, Android sends the default home app an `ACTION_MAIN` +
  `CATEGORY_HOME` intent; Pegasus X's activity is `singleTop`, so when it's
  already open that intent comes to `MainActivity.onNewIntent`, which now
  checks for exactly that action and category (Qt's own `onNewIntent` runs
  first, as before) and calls DeviceInfo (`nativeHomePressed`, registered at
  startup), which sends the signal on Qt's thread. The first start
  (`onCreate`'s intent), coming back to the front (from a game, Android
  settings, Recents), resuming and the screen turning on bring no new intent,
  so nothing is sent. Home pressed while a game or another app is in front
  brings Pegasus X forward and sends it too (Android delivers the same
  intent, flagged `FLAG_ACTIVITY_BROUGHT_TO_FRONT`; logged, not passed on).
  An app that opens the home screen with that intent itself counts the same.
- **Not changed:** the manifest (the activity already had MAIN / LAUNCHER /
  LEANBACK_LAUNCHER / HOME / DEFAULT and `singleTop`), what Home does (Pegasus
  X still comes to the front), startup, resume, restart after an update. When
  Pegasus X isn't the default home app, Android doesn't send it Home intents:
  nothing changes. No permission, no key monitoring, the power menu service
  untouched. The theme isn't changed (it connects to the signal).
- **Tests:** the Android build (Java, JNI registration) and the compile check
  (the desktop branch: nothing happens). Not run on a device here.
- **Files:** src/app/platform/android/src/org/pegasus_frontend/android/MainActivity.java,
  src/backend/model/device/DeviceInfo.{h,cpp}, CHANGELOG.md.
- **Commit:** "Home button for themes: api.device.homeButtonPressed".

## 2026-12-07

### Power menu for themes: api.device.openPowerMenu() (accessibility service)

- **What:** a theme can open Android's power menu (Power off / Restart),
  for the Guide's Power:
  - `api.device.powerMenuEnabled` (bool, notifies `powerMenuChanged`):
    Pegasus X's power menu service is on. Read at start and each time
    Pegasus X comes back to the front (eg. from Accessibility settings).
  - `api.device.openPowerMenu()` (returns bool): with the service on,
    opens the power menu (`performGlobalAction(GLOBAL_ACTION_POWER_DIALOG)`)
    and returns true. With it off, opens Android's Accessibility settings,
    on Pegasus X's entry on Android 13+
    (`android.settings.ACCESSIBILITY_DETAILS_SETTINGS`), else the list, and
    returns false. Not on Android: false, a log line, nothing else.
  - A theme checks `typeof api.device.openPowerMenu === "function"` first
    (stock Pegasus and older Pegasus X builds have neither).
  - The service, PowerMenuService ("Pegasus X power menu" in Accessibility
    settings), is off until you turn it on there. It asks for no events (no
    event types), can't read window content, no gestures, keys or other
    flags; it only performs that one action when asked. Only the system
    can bind it (`BIND_ACCESSIBILITY_SERVICE`). Its description says what it
    does in plain words.
- **Why:** turning the device off or restarting it needs root or system
  rights; an accessibility service may show the power menu, as holding the
  power button does, and you choose there.
- **Not changed:** no Pegasus X screen or setting uses it; the theme and the
  Guide aren't touched (the theme calls it). Nothing new is asked for at
  start, no new permission in `uses-permission`.
- **Tests:** the Android build (manifest, the service's XML and strings,
  the Java class) and the compile check (Linux / Windows: the desktop
  branch). Not run on a device here.
- **Files:** src/app/platform/android/AndroidManifest.xml,
  src/app/platform/android/src/org/pegasus_frontend/android/PowerMenuService.java (new),
  src/app/platform/android/res/xml/power_menu_service.xml (new),
  src/app/platform/android/res/values/strings_power_menu.xml (new),
  src/backend/model/device/DeviceInfo.{h,cpp}, CHANGELOG.md.
- **Commit:** "Power menu for themes: api.device.openPowerMenu()".

## 2026-12-06

### RetroAchievements: Need another version, reachable and opened with A

- **What:** on Settings > RetroAchievements, the **Need another version**
  summary is a row the D-pad stops on (after Match my games / Check every
  game again, before Your progress), showing "N games ›". A opens a page
  listing every game stored as on RA with achievements but not for your
  file, **all systems in one list**, by title: each with its system, RA's
  title and its achievements. A on a game shows the versions RA supports
  for it and your file's hash ("yours" marks a match), as Library >
  a collection > Matches does: that one game's list is asked from RA
  (Settings `raLoadHashes`). B goes back a page each time, to the row you
  were on.
- **Why:** the summary was an `info` row, and the main page's navigation
  skips every `info` row (`selectable()`), so Down went from the match rows
  straight to Your progress; the list existed only per collection.
- **Stored results only:** the list is read from what the last match
  stored on each game (`ra-id` > 0, `ra-achievements` > 0, `ra-version`
  "wrong"), with Settings `raWrongVersionGames`. It never starts a match,
  a scan or hashing. The main page's count and the list use the same check
  (`ra_needs_other_version`, now shared by `raStatus`), Android apps left
  out and a game in two collections once, as before.
- **Not changed:** matching, Match my games / Check every game again
  (what A on them does, and that they can't be cancelled from here, is
  separate and untouched), the Matched summary (still a line to read),
  Library's Matches page, art, the theme, the Guide.
- **Tests:** test environment step 20 (last, the game files put back
  after): two games stored as another version (GameCube, PlayStation) and
  one supported (SNES); the summary is reached with Down, A lists exactly
  the two, by title ("OK" / "FAILED" in the summary), A on one shows its
  versions page, B, B back; checks that no match started.
- **Files:** src/backend/model/internal/settings/Settings.{h,cpp},
  src/frontend/menu/settings/RetroAchievementsScreen.qml,
  tests/testenv/run.sh, CHANGELOG.md.
- **Commit:** "RetroAchievements: Need another version list (all systems)".

### Test data fix for the Players 1 change

- **What:** test_PegasusProvider's data: the Subdir Game's `players: 1`
  takes the place of a blank line instead of adding one.
- **Why:** the previous commit's added line moved the lines below it by
  one, and the test expects warnings at given line numbers (62 to 71), so
  the compile check failed ("Not all expected messages were received").
  The test is unchanged; the data keeps its line numbers.
- **Not changed:** the app; the test's checks.
- **Tests:** compile check (test_PegasusProvider with its line-numbered
  warnings and the Players 1 checks).
- **Files:** tests/backend/providers/pegasus/data/with_meta/metadata.pegasus.txt,
  CHANGELOG.md.
- **Commit:** "Players 1: test data keeps its line numbers".

### Metadata editor: Players 1 saves and shows again

- **What:** a Players value of 1 typed in the metadata editor now shows
  when the editor opens again, after a restart (cached library too) and a
  rescan, and a scrape keeps it (Overwrite still replaces it, as for every
  field). Clearing Players still takes the line out of the file.
- **Why (the cause):** Players was saved fine ("players: 1" in the game
  directory file), but 1 is also the count every game without a players
  line has, and everything read 1 as "not set": the editor showed Players
  only above 1 (MetadataEditor readGame: `g.players > 1`), so a saved 1
  came back empty; the scraper's "has players" (`playerCount() > 1`) let
  a scrape fill it again; the files' gap-filling and the override layer
  treated it as empty. 2 and more always saved (the test environment
  checks 2, 3 and 4 through restarts). A game now remembers that it has a
  players line (Game `playersSet`, `hasPlayers()`): set by the Pegasus and
  ES-DE gamelist readers, by the editor's save (any number from 1; cleared:
  not set), kept by the override and gap-fill merges and the import's own
  entry, and stored in the library cache (schema 4: one full read at the
  first start after the update). The editor's number check takes 1 and up
  (0 was saved and read back as 1).
- **Not changed:** the file format ("players: N"), how 2 and more read,
  ranges ("2-4" reads as 4, as before), the theme (it shows `players` as
  before), art, launch commands, RetroAchievements. Other fields.
- **Tests:** test_PegasusProvider: "players: 1" reads as set, no line as
  not set (a Subdir Game line added to its data). Test environment 17b:
  Players 1 saved on Metroid Fusion (Game Boy Advance) and Super Mario
  Odyssey (Switch), checked right after saving, after a restart and after
  a cached restart; each line of the details dump says whether players is
  set.
- **Files:** src/backend/model/gaming/Game.h,
  src/backend/model/internal/settings/Settings.cpp,
  src/backend/providers/{GameDataCache.cpp, Overrides.cpp,
  es2/Es2Metadata.cpp, esde/EsdeProvider.cpp,
  pegasus_metadata/PegasusMetadata.cpp},
  src/frontend/menu/settings/MetadataEditor.qml, src/frontend/main.qml
  (the test dump), tests/backend/providers/pegasus/{test_PegasusProvider.cpp,
  data/with_meta/metadata.pegasus.txt}, tests/testenv/run.sh, CHANGELOG.md.
- **Commit:** "Metadata editor: Players 1 saves and shows again".

### Update custom emulator rules (community launch rules, on request)

- **What:** a new row in Settings > Library > Options, **Update custom
  emulator rules**, right under the official Emulator list. Pressing A:
  - asks GitHub for the latest published release of
    GlazedBelmont/es-de-android-custom-systems (`releases/latest`, never
    the tags sorted by name: they go v1.6.2, then v1.63 to v1.69);
  - takes that release's `es_systems.xml` and `es_find_rules.xml` from its
    own files (assets) when it has both, else the repository's files at
    the release's tag (v1.69 has both: the assets are used);
  - checks both before touching anything: XML that reads to its end, a
    `<systemList>` with named `<system>`s and a `<ruleList>` with named
    `<emulator>`s (an HTML error page, a cut-off download or the files
    swapped are refused: "Invalid file: ... Nothing changed.");
  - copies the files there now to
    `ES-DE/custom_systems/pegasusx-backups/<date-time>/` (never removed by
    Pegasus X), then saves both the safe way (SafeFile.h); if the second
    can't be saved, the first is put back as it was;
  - notices your own files: a record in the Pegasus X folder
    (`pegasusx-custom-rules.json`: the release and each file's checksum)
    tells files this updater put there from files you put there or
    edited; then the row says your files were kept, and where;
  - "up to date: v1.69" (no download) when the latest release is the one
    installed and both files are as it put them; pressed again after you
    edited one, it installs again, with your edit kept in the backup;
  - after an update, the emulator choices are read again (as the official
    update does): no restart. Games keep the emulator they have; new
    emulators are in each collection's emulator choice.
  The row says what's there ("v1.69 installed", "your own files", "not
  installed", "no ES-DE folder", "folder not readable"), and under it the
  folder or the exact error: no network, GitHub's rate limit (with the time
  it's over), invalid file, folder not readable or not writable.
- **Where it writes, as the code reads it (checked, not assumed):**
  Pegasus X reads custom systems and find rules only from
  `ES-DE/custom_systems/es_systems.xml` and `es_find_rules.xml`, in the
  first storage whose `ES-DE` folder has `settings/es_settings.xml` or
  `gamelists/` (EsdeProvider `esde_default_dir()`). Custom ones come before
  the official list: a custom system of the same name replaces the official
  one in an import (as in ES-DE), its commands come first in the emulator
  choices, and a custom emulator in the find rules replaces the official
  one of that name. With no such ES-DE folder nothing reads them, so the
  row writes nothing then and says why. The app has All files access
  (MANAGE_EXTERNAL_STORAGE) to write there.
- **Why:** to get launch commands for newly released emulators without
  copying files by hand.
- **Not changed:** the official Emulator list (its update, `esde-lists/`,
  its weekly refresh), the theme, Guide, art. No check runs by itself.
  Installed emulator apps aren't touched. A new emulator only shows once
  the repository has it (v1.69: one "Lemon (Standalone)" Switch command,
  with the regular, Lite and other packages under LEMON; ARMSX3 under
  ps3). No GitHub token is sent.
- **Tests:** new test_CustomRules (35 test programs): the release's files
  from assets or from the tag, a release without a tag or a prerelease,
  GitHub's errors (no network, rate limit with its time, 404), both files'
  checks (swapped, empty, HTML, cut off, nothing in them), a fresh install,
  an update with its backup, your own files and edited files noticed, an
  invalid file changing nothing, the rules' save failing (SafeFile's test
  hook) putting the systems back, up to date. Test environment: section 19,
  last of all, presses the row twice against the real GitHub and shows the
  result in the summary (not counted as OK or FAILED: it depends on
  GitHub).
- **Files:** src/backend/CustomRules.{h,cpp} (new),
  src/backend/{CMakeLists.txt, backend.pro},
  src/backend/model/internal/settings/Settings.{h,cpp},
  src/frontend/menu/settings/MetadataEditor.qml,
  tests/backend/customrules/ (new), tests/backend/backend.pro,
  tests/CMakeLists.txt, tests/testenv/run.sh, CHANGELOG.md.
- **Commit:** "Update custom emulator rules (GlazedBelmont's custom systems)".

## 2026-12-04

### Setup: Log ins is step 4, Complete my library step 5

- **What:** setup has five steps now. New step 4, **Log ins**, with:
  - **RetroAchievements...**: the RetroAchievements screen with the
    Account section only (username, web API key, status, how to get your
    key), headed "Setup > RetroAchievements" (new `loginOnly` / `title`).
  - **Scraper...**: the Scraper's ScreenScraper login only (username,
    password, use this account, how to get an account, status), headed
    "Setup > Scraper log in" (new `loginOnly`: opens on Accounts without
    the LaunchboxDB part; B leaves; Start doesn't start a scrape).
  - **Download the LaunchboxDB database** (Update... once it's there,
    Stop the LaunchboxDB download while it runs), its progress or date on
    the row. Like Scraper > Accounts it saves the platforms of the
    library's systems, so when setup changed the library it's read first
    and the download starts once that read ends (or after 5 s if no read
    started). It carries on in the background through step 5.
  - Each row shows who's logged in (or "not logged in"); Next goes on.
  Complete my library is step 5 (the library is read there, as it was at
  step 4). The step bar sizes itself to the steps. A saved setup step 5
  is valid now (SetupState read 1-4).
- **Why:** asked for: log in before the library is completed, and get
  the LaunchboxDB database from setup.
- **Not changed:** the RetroAchievements and Scraper screens from
  Settings are as they were. Where logins are kept. Someone mid-setup at
  the old step 4 goes on at the new step 4 (Log ins), then 5.
- **Tests:** test_SetupState: step 5 reads back as 5 (9 still isn't a
  step). Test environment: the first start goes through Log ins (opens
  both login screens, back, Next) to step 5; new shots 01-wizard-4-ra,
  01-wizard-4-scraper, 01-wizard-4-back, 01-wizard-5 (no LaunchboxDB
  download is started there).
- **Files:** src/frontend/menu/settings/{FirstRunWizard,
  RetroAchievementsScreen, ScraperScreen}.qml, src/backend/SetupState.{h,cpp},
  src/backend/model/internal/settings/Settings.h,
  tests/backend/setupstate/test_SetupState.cpp, tests/testenv/run.sh,
  CHANGELOG.md.
- **Commit:** "Setup: Log ins step (RetroAchievements, Scraper, LaunchboxDB)".

### App Importer in Settings, Data sources gone, tidier prompts

- **What:**
  - **App Importer** (the Android apps picker) has its own row in
    Settings, between Library... and Scraper... (on Android, or with the
    test environment's apps). Its screen now has a **Done** button under
    the list with the Start picture on it (Down past the last row reaches
    it, Up goes back, Start presses it from anywhere, a tap does too), a
    clearer note ("Tick the apps you want... then choose Done below") and a
    header for where it was opened from (Settings / Library / Setup >
    App Importer). B still leaves. From Settings, leaving reads the
    library again when something changed; Library and setup keep reading
    it as before. Library's row and setup's row are named App Importer...
  - **Data sources** (Settings > Advanced) is removed, with its screen
    (ProviderEditor.qml). The Android apps source is always on: a saved
    `providers.androidapps.enabled: false` from an older build is read as
    on (one log line). The other sources keep how they're set.
  - **Prompt bars** (Settings' round prompts): no LB / RB / LT / RT
    prompts on any screen (the buttons still work), and every prompt's
    words start with a capital ("A Select · B Back"). Done in the shared
    bar (RoundPromptBar), and the LB / RB / LT / RT parts taken out of
    each screen's prompt text too.
  - **Scraper:** no ◂ ▸ prompt and no "Start run the scraper" prompt; the
    Start button has the Start picture in it. A highlighted row you change
    with left / right (Scrape from...) has two small drawn arrows either
    side of its value instead of the ◂ ▸ characters, which showed as boxes
    on the device.
  - **Theme downloader:** A updates a theme that has an update on every
    tab (Links too), not only on Updates; Y then uses the theme as it is
    (when it isn't the one in use); without an update Y downloads it again,
    as before. The prompts say so.
- **Why:** App Importer was hard to find and it wasn't clear how to leave
  it (only B). The ◂ ▸ boxes came from the font having no such glyphs (the
  prompt bar already drew the d-pad for the same reason). The LB / RB / LT
  / RT and d-pad prompts were noise. Data sources only mattered for
  turning Android apps off, which App Importer now covers.
- **Not changed:** what's imported: a new install (or Start over) still
  starts with no app picked, so nothing is imported until you pick; a
  library from an older build still keeps the apps it has as picked. The
  LB / RB / LT / RT keys and the d-pad do what they did. The XBSX theme
  and PromptBar (plain messages) are untouched. The other data sources'
  settings.
- **Tests:** test environment: new shots 14-picker-done,
  14-picker-done-up (Done reached and left) and 14-settings-app-importer.
- **Files:** src/frontend/menu/settings/{AndroidAppPicker, SettingsMain,
  SettingsScreen, SettingsAdvanced, ScraperScreen, ThemeDownloader,
  BackupResetScreen, MetadataScreen, MetadataEditor, GameDirectory,
  FirstRunWizard}.qml, src/frontend/menu/settings/common/RoundPromptBar.qml,
  src/frontend/menu/settings/ProviderEditor.qml (removed),
  src/frontend/frontend.qrc, src/backend/parsers/SettingsFile.cpp,
  tests/testenv/run.sh, CHANGELOG.md.
- **Commit:** "App Importer in Settings, remove Data sources, tidier prompts".

## 2026-12-01

### Quit game removed (build 2292's proof of concept)

- **What:** build 2292's Quit game is taken out again (commit 5e8e9a3
  reverted): the `KILL_BACKGROUND_PROCESSES` permission in the manifest,
  `MainActivity.killBackgroundApp()`, the two lines in `sessionStart()` /
  `sessionEnd()` that told `api.device` about the last game, and
  `api.device.lastGameQuittable` / `quitLastGame()` /
  `lastGameChanged`. Those five files are as they were in 2291.
- **Why:** the Quit game idea is dropped.
- **Not changed:** the 2291 restart fix (after an update or a restart as
  the home app, the home screen comes back once: `RestartActivity`,
  `UpdateReceiver`) stays, tested on the Odin. 2292's changelog entry and
  ledger line stay as history. Play sessions are as before 2292.
- **Files:** src/app/platform/android/AndroidManifest.xml,
  src/app/platform/android/src/org/pegasus_frontend/android/MainActivity.java,
  src/backend/Backend.cpp, src/backend/model/device/DeviceInfo.{h,cpp},
  CHANGELOG.md.
- **Commit:** "Remove Quit game (revert 5e8e9a3)".

### Quit game: the last game's app closed from the theme (proof of concept)

- **What:** two new members on `api.device`, for a theme's Guide:
  `lastGameQuittable` (bool, NOTIFY `lastGameChanged`) and
  `quitLastGame()` (returns a short status). `lastGameQuittable` is true
  only on Android before 14 (SDK < 34), when the last game's session has
  ended (Pegasus X in front again), its app's package is known (from its
  `am start` command, as play sessions keep it), and it wasn't quit yet;
  false on desktop. `quitLastGame()` returns the reason and does nothing
  when it's false; otherwise it asks Android to kill that package's
  background processes (`ActivityManager.killBackgroundProcesses`, new
  `MainActivity.killBackgroundApp`, which refuses an empty package, Pegasus
  X's own, a `com.android.` one and Android 14+), forgets the package (so
  it's offered once a session) and returns the Java status ("requested").
  It's told again on each session start and end and after a quit. One log
  line each time: "Quit game: <package> (<path>): kill requested" (or the
  refusal or error): Android gives no reliable way to tell the app
  stopped, so nothing checks it. Manifest: `KILL_BACKGROUND_PROCESSES` (a
  normal permission, no prompt).
- **Why:** to close the emulator after a game from the theme's Guide, on
  stock Android 13 (the Odin), without root or Shizuku.
- **Know before using it:** unsaved progress in the game is lost (it's
  killed, not asked to save). Android 14 and newer aren't supported (they
  ignore other apps' packages). If Android kills Pegasus X while the game
  runs, the package is forgotten (it isn't taken back from playing.json),
  so Quit game isn't offered for that game.
- **Not changed:** play time (offered only after the session ended, so the
  time is recorded once, as now; quitting never ends, restarts or records a
  session), game launches, Pegasus X's own screens and menus (no UI here),
  `api.device.homePressed` (not in Pegasus X; the theme checks for it), the
  XBSX theme, the 2291 restart change.
- **Tests:** the Android build compiles it (both ABIs), the compile check
  (Linux, Windows). Not tried on a device: the Odin checks are yours.
- **Files:** src/app/platform/android/AndroidManifest.xml,
  src/app/platform/android/src/org/pegasus_frontend/android/MainActivity.java,
  src/backend/model/device/DeviceInfo.{h,cpp}, src/backend/Backend.cpp,
  CHANGELOG.md.
- **Commit:** "Quit game: api.device.quitLastGame (proof of concept)".

## 2026-11-30

### Android: after an update (or a restart), the home app comes back once

- **Root cause:** after an update started from Pegasus X, UpdateReceiver
  opened Pegasus X again with a launcher intent (as the app icon does) in a
  new task. With Pegasus X as the home app, Android also starts it again by
  itself as the home screen, in the home task: two copies, one as home and
  one as an app. RestartActivity (Start over, the Pegasus X folder change)
  opened it again the same way.
- **Fix:** both now ask Android whether Pegasus X is the default home app.
  If it is, they open the home screen (ACTION_MAIN + CATEGORY_HOME), which
  brings back the one home instance (the one Android starts, or that one
  started now); otherwise the app as before (its icon's intent, a fresh
  task).
- **Not changed:** when Pegasus X isn't the home app; the update check and
  install; the theme, the server.
- **Tests:** the Android build compiles it (both ABIs). Not tried on a
  device: an update while Pegasus X is the home app needs your Odin.
- **Files:** src/app/platform/android/src/org/pegasus_frontend/android/
  {RestartActivity.java, UpdateReceiver.java}, CHANGELOG.md.
- **Commit:** "Android: open the home screen again, not a second Pegasus X".

### Metadata editor: edits kept after a restart (titles, genres, players)

- **Root cause:** a game listed in more than one system's game-directory
  file (eg. SNES and a collection of your own like My SNES picks) is owned by
  the file Pegasus reads first (folder-name order): that file's title,
  genres and players win, and the others only fill what it lacks. The
  editor (and the scraper) saved into the file of the system the game was
  opened from: right away the game showed the edit (it's changed in place),
  but after a restart the owning file's values came back. A title always
  went back; genres and players went back when the owning file had its own
  (an import or a scrape writes them), which is why players looked like
  they never saved and titles and genres only "at times". Build 2289's
  test showed it: Chrono Trigger, edited from SNES, lost its title after a
  restart, and kept its genres and players only because My SNES picks had
  none for it.
- **Fix:** an edit is written into every game-directory entry that lists
  the game (the system's file it was opened from, and each other file, and
  any second entry in the same file), so whichever file owns the game has
  it. The scraper's saves go the same way. Each other file is read and
  written once, backed up first for a hand edit (as the file itself is).
  The log names the other files ("saved in its other entries too: ..."),
  and warns when a file read before the game directory (the Pegasus X
  folder's metafiles folder) lists the game too, as its values would still
  win there.
- **Also:** clearing Players set the loaded game to 0 players until the
  next start; it's 1 now (as a game with no players line reads).
- **Faster saves:** finding a collection's file and the other entries no
  longer reads every system's file each save: what each file has
  (collections, game files) is kept and read again only when the file
  changes (size or time); a file Pegasus X just wrote is kept as written.
- **Not changed:** the files Pegasus reads and their order, what the
  editor shows, the XBSX theme, the server.
- **Tests:** test-env 17b (as 2289, harder): My SNES picks now has its own
  genre and players for Chrono Trigger before the edit from SNES; after
  saving, after a restart and after a cached restart, Chrono Trigger, Super
  Mario World and Zelda must have the edited title, genres and players, and
  both of Chrono Trigger's entries must have the edit.
- **Files:** src/backend/providers/esde/EsdeProvider.cpp,
  model/internal/settings/Settings.cpp, tests/testenv/run.sh, CHANGELOG.md.
- **Commit:** "Metadata editor: edits go into every entry of the game".

### Test environment: do the metadata editor's saves survive a restart? (no fix yet)

- **What:** a test-only hook (PEGASUSX_TEST_EDITS, PEGASUSX_TEST_DETAILS:
  nothing happens without them) saves edits at the start exactly as the
  metadata editor's Save does (Settings.saveGameMetadata, with the
  collection the editor passes), and writes down every game's title, genres
  and players; test-env section 17b edits three SNES games (title, genres,
  players; Chrono Trigger is in two systems and is edited from SNES), then
  restarts twice (a full read, then the cached library) and checks them.
- **Why:** players never saving, and titles and genres sometimes going back
  after a restart: this build shows where, before anything is changed.
- **Not changed:** the app's behaviour, the theme, the server.
- **Files:** src/frontend/main.qml, model/internal/settings/Settings.{h,cpp},
  tests/testenv/run.sh, CHANGELOG.md.
- **Commit:** "Test environment: metadata edits across restarts".

## 2026-11-27

### Scraper: placeholder art rejected (solid colour), and a cleanup for what's there

- **What (1), checked before saving:** every scraped picture, whatever its
  source (ScreenScraper, LaunchBox, libretro) and kind, is checked before
  it's written. It's rejected when it's effectively one colour (99.5% of its
  pixels, at 96 px a side at most, within 20 of one colour per channel),
  fully transparent, or 2 px or less a side. Quick: a picture the scraper
  resizes anyway is decoded once and checked on that; the others are only
  decoded when the file is small for its pixels (under 64 KB, or under 2.5
  bytes a pixel), JPEGs at the small size straight away. Size alone never
  rejects anything.
- **What (2), when one's rejected:** not written, logged ("Rejected: solid
  colour #00FF00 image from ScreenScraper (backcovers, 2 KB): ...; trying
  LaunchBox next"), and the slot's next picture is tried: ScreenScraper's
  other regions and types for that kind first (another file only: not one
  with the same md5; 3 at most), then LaunchBox's when LaunchBox fills
  after ScreenScraper. Nothing else to try: the slot stays as it was, so
  art a game has is never written over by a rejected picture (Overwrite on
  too). The run's count is in the log's Done line.
- **What (3), cleanup:** Scraper > Other settings > Find solid-colour art.
  "Look through the scraped art" checks every picture in Pegasus X's
  scraped-art folder (downloaded_media; videos and manuals left out; with
  progress), then lists the placeholder ones (path, colour, size) with a
  count. Nothing is deleted until "Delete these N pictures..." and Delete
  in its confirmation (Cancel is picked first). Each file is checked again
  when it's deleted (still placeholder art, a picture inside the art folder,
  not a link); the games' metadata lines that name a deleted file lose it
  (backed up first, as Library's edits).
- **Why:** ScreenScraper stores a pure green image as the PC box-2D-back of
  Grand Theft Auto III (gameid 302894) and GTA III Definitive Edition
  (502145), and the scraper saved it as it came.
- **Not changed:** the XBSX theme, the server, videos and manuals (not
  pictures), the offline miximage generator, what a failed download does
  (still no next source: only a rejected picture tries one). libretro isn't
  asked again for a rejected slot (it only fills what nobody had).
- **Test data:** test_Scraper's made-up download pictures were solid colours
  (they'd be rejected now): each has a square of another colour.
- **Tests (in compile-check):** new test_SolidArt: solid green (the GTA
  case), solid black (JPEG), near-solid with noise (PNG and JPEG, two
  amounts), real art kept (a cover, a dark title screen with a logo and a
  line, a sky over a strip of land, a logo on transparency), a 16 px icon
  and a 4 px one kept, 1x1 / 2 px / fully transparent rejected, not a
  picture, detailed art passed without decoding, speed, the folder scan
  (videos and non-pictures left out, nothing deleted, progress), and only
  inside the art folder (no "..", no link, no other folder). test_Scraper:
  a green back cover replaced by the next source's, a green screenshot with
  nothing else to try not saved and the game's own kept with Overwrite on,
  the cover saved as ever, the log lines.
- **Files:** src/backend/SolidArt.{h,cpp} (new), Scraper.{h,cpp},
  backend.pro, CMakeLists.txt, model/internal/settings/Settings.{h,cpp},
  src/frontend/menu/settings/ScraperScreen.qml, tests/backend/solidart/*
  (new), tests/backend/scraper/test_Scraper.cpp, tests/backend/backend.pro,
  tests/CMakeLists.txt, CHANGELOG.md.
- **Test fix (compile check, Linux, before any install):** test_SolidArt's
  pictures were saved as PNGs with "quality 90", which for a PNG means
  nearly no compression (~3 bytes a pixel): the quick size test rightly
  passed them as detailed art, so the solid ones weren't rejected. They're
  saved as Qt does by default now (a solid one is a few KB, as
  ScreenScraper's green back cover is). Along the way (2286), only a JPEG is
  read small now, other pictures decoded whole and made small after (the
  same work for a PNG), and a read that gives nothing is tried again whole.
  Then (2287) a near-solid PNG with noise came out bigger with Qt than
  estimated (over 1.5 bytes a pixel) and was passed unlooked: the quick
  size test now looks at anything under 2.5 bytes a pixel.
- **Commits:** "Scraper: reject solid-colour placeholder art, Find
  solid-colour art cleanup", "Solid-colour check: PNGs decoded whole",
  "test_SolidArt: PNGs compressed as a server's are" and "Solid-colour
  check: noisy PNGs looked at too".

### Pegasus X folder: where it is now, and a progress bar for moving the data

- **What:** Settings > Advanced > Pegasus X folder... now shows where the
  folder is under its description ("Now: /storage/emulated/0/PegasusX";
  "(inside the app)" while it's the app's own storage; "(X isn't there)" when
  the folder picked can't be found and the app's own is used). The Pegasus X
  folder screen says the path too, also while it's the app's own storage
  (before, only "the app's own storage").
- **Progress:** "Use it and move my data there" shows a progress bar while
  it copies: percent, MB copied of the total, files of the total, and the
  file being copied; then "Updating the folder paths in them..." before the
  restart. The total is counted first (the same files the move copies),
  then files are copied 1 MiB at a time so a big video moves the bar too;
  the screen is told 5 times a second at most. ("Use it, start fresh"
  copies nothing: no bar.)
- **How:** the copy moved out of Settings.cpp into
  src/backend/FolderCopy.{h,cpp} (the same files, the same files left out,
  what's there replaced, an error stops it as before; a part-written file is
  removed). New signal Settings.rootDirProgress.
- **Why:** you asked for the path to be shown, and moving a big library
  gave no sign of how far along it was.
- **Not changed:** what's moved, the checks before it, the restart after,
  setup's use of the screen, the XBSX theme, the server.
- **Tests (in compile-check):** new test_FolderCopy: the count (skips,
  hidden files, an empty file), copying with progress (never backwards,
  ends at the count, what's left out stays out, empty folders kept), a 3 MB
  file reported in parts, an old file replaced, a failed copy reported.
- **Files:** src/backend/FolderCopy.{h,cpp} (new), backend.pro,
  CMakeLists.txt, model/internal/settings/Settings.{h,cpp},
  src/frontend/menu/settings/{RootFolderSetup.qml, SettingsAdvanced.qml,
  SettingsEntry.qml}, tests/backend/foldercopy/* (new),
  tests/backend/backend.pro, tests/CMakeLists.txt, CHANGELOG.md.
- **Commit:** "Pegasus X folder: show where it is, progress bar for moving the data".

### ESRB descriptors: "nothing found" remembered, cleaned-up names

- **What (1), nothing found remembered:** a game the ESRB server answered
  `none` or `mismatch` for, or `ok` with no descriptors in it, is remembered in
  metadata/esrb-nothing.json in the Pegasus X folder (path, how it was asked,
  the answer, when) and skipped on later runs. It's asked again when it's
  asked another way (a new x-esrb letter, a new name, an IGDB id), with
  Overwrite on, or with the new **Retry games with nothing found** toggle
  (Content settings > ESRB descriptors, off). A game found later is taken out
  of the file. `later`, `invalid` and failed saves aren't remembered. The
  file is written every 10 requests and at the end; a missing or damaged one
  means nothing is remembered (everything asked). The Get ESRB descriptors
  now row shows "N games · M skipped (nothing found before)"; the log counts
  them.
- **What (2), cleaned-up names:** the name sent (no IGDB id) is cleaned:
  tags in () and [] removed, a trailing ", The / A / An" moved to the front,
  " : " and the first " - " before a subtitle (when there's no colon yet) as
  ": ", look-alike apostrophes and dashes made plain, quotes and TM/R/C signs
  removed, spaces evened ("Legend of Zelda, The - A Link to the Past (USA)"
  -> "The Legend of Zelda: A Link to the Past"). The server still matches
  exactly (name, platform, year), nothing fuzzy. The log says "asked as"
  when the name sent isn't the title.
- **Why:** later runs on a ~4,000-game library shouldn't re-ask the games
  the server had nothing for, and file/scraper spellings shouldn't miss
  exact IGDB names.
- **Not changed:** the server, the XBSX theme, what's written (only
  x-esrb-descriptors / x-esrb-interactive, on ok with a list), Overwrite and
  typed lines, ROM checksums (not added, as asked).
- **Tests (in compile-check):** test_Scraper: 22 name cases (moved
  articles, tags, subtitles, look-alikes, ones left alone, nothing left);
  the ask key (letter, name, id); which answers are remembered; five runs
  against a server on the machine: remembered after run 1, skipped in run 2,
  a new letter asked again, Retry asks all and forgets one found now,
  Overwrite asks again, a damaged file remembers nothing. The other ESRB
  step tests use a temporary file for it.
- **Files:** src/backend/EsrbDescriptors.{h,cpp}, Scraper.{h,cpp},
  model/internal/settings/Settings.{h,cpp},
  src/frontend/menu/settings/ScraperScreen.qml,
  tests/backend/scraper/test_Scraper.cpp, CHANGELOG.md.
- **Commit:** "ESRB descriptors: remember nothing found, send cleaned-up names".

## 2026-11-26

### Scraper: ESRB descriptors from the Pegasus X server (optional, off)

- **What:** an optional scraper step, **off by default** (Settings > Scraper >
  Content settings > ESRB descriptors). For games that already have an
  `x-esrb` letter, it asks the Pegasus X ESRB server (server/esrb-worker; no
  key, no login) and writes `x-esrb-descriptors` ("Blood and Gore, Strong
  Language", joined with ", ") only on status `ok` with a non-empty list, and
  `x-esrb-interactive` only when the server gives a non-empty interactive
  list. `none`, `mismatch`, `invalid` (and `ok` with nothing in it): nothing
  written, the reason in the log. Never the letter, the star score, art or
  anything else; a line the game has (typed by hand too) is kept unless
  Overwrite is on.
- **How it runs:** with the step on, after a scrape's games (for the games of
  that run, a letter written in it too), or alone with **Get ESRB
  descriptors now** (the picked systems' games with a letter and no
  descriptors line; Overwrite: every one with a letter; nothing else is
  scraped). 10 games a request, one request at a time, 2.2 s apart at least
  (under the server's 30 a minute per address). `later` results are asked
  again after the server's wait, longer each try (6 tries, then left for the
  next run); a 429, 503, Cloudflare error or no answer waits (5 s, 10 s,
  20 s... or the server's Retry-After) and asks again, nothing else asked
  meanwhile; 6 in a row without a
  usable answer end the step with "what's left is asked next time". A 400 /
  404-type answer ends it with "check the address". None of it fails the run.
- **Server address:** Content settings > Server address, by default
  `https://pegasusx-esrb.pegasusx.workers.dev/v1/esrb` (https only; a bare
  address gets /v1/esrb).
- **What's sent:** IGDB's id when known, else name + IGDB platform id + year,
  and the letter (as the server takes it: "T - Teen" -> T). The platform id
  comes from a copy of worker.js's PLATFORMS table (a test compares the two,
  name for name). The IGDB id is Hasheous': when a scrape already asks
  Hasheous for a game (by checksum) and it has IGDB mapped, the id is kept
  in metadata/library-index.json (`ids.igdb`) and used from then on. Not
  asked: no letter, a letter that isn't one of the seven, no IGDB platform
  for the system, no year, a name with a quote or backslash (the log counts
  each reason, with examples).
- **Saving:** a collection's games of a request at once
  (save_games_metadata, as RetroAchievements' matches and Library's edits),
  backed up once a run when Overwrite is on, as a scrape. The loaded games
  take the lines at once (game.extra["esrb-descriptors"],
  game.extra["esrb-interactive"]).
- **Progress and log:** the scraping page as for games ("ESRB descriptors ·
  <game>", n of total, Last games); each game's result in the Log
  ("ESRB descriptors: "GoldenEye 007": ok (IGDB 1638), T -> ...: saved").
  The end message has the step's counts.
- **Why:** the XBSX ESRB badge can show the descriptors with the letter.
- **Not changed:** the server, the XBSX theme, the x-esrb step, "Missing
  anything" (a game without descriptors isn't "missing": the step has its
  own button), the other scraper steps.
- **Tests (in compile-check):** test_Scraper: the platform table against
  worker.js; the address rules; what's asked (by id / by name, what isn't);
  every status (ok, ok with interactive, ok empty, none, mismatch, invalid,
  later, unknown), typed lines kept / Overwrite, lines cleaned; the step
  against a server on the machine (11 of 15 games asked, 10 a request,
  spacing, a 429 then the same games, "later" asked again and saved, only
  the two keys saved, the counts and log); a server always busy (gives up
  after 6, waits growing, run not failed); Stop while waiting (ends at once).
- **Files:** src/backend/EsrbDescriptors.{h,cpp} (new), Scraper.{h,cpp},
  backend.pro, CMakeLists.txt, model/internal/settings/Settings.{h,cpp},
  src/frontend/menu/settings/ScraperScreen.qml,
  tests/backend/scraper/{test_Scraper.cpp, scraper.pro}, CHANGELOG.md.
- **Fix found by the tests (compile check, before any install):** after a
  busy answer the next waiting games were sent at once; now every request
  waits for the busy wait.
- **Commits:** "Scraper: ESRB descriptors from the Pegasus X server (optional,
  off)" and "ESRB descriptors: a busy server holds every request".

### Server: ESRB content descriptors from IGDB (server/esrb-worker)

- **What:** a new folder, `server/esrb-worker`: a Cloudflare Worker plus a D1
  database (free tier) with one endpoint, `POST /v1/esrb`. It takes up to 10
  games (an IGDB id, or name + platform + year; plus the ESRB letter the game
  has) and gives each one's ESRB content descriptors, with ESRB interactive
  elements in a separate list only when IGDB lists them on the ESRB rating.
  IGDB's current age-rating fields only (`age_ratings.organization`,
  `rating_category`, `rating_content_descriptions` ->
  `age_rating_content_descriptions_v2`), ESRB's organization only.
- **Matching:** the IGDB id first; otherwise exactly one game with that name
  (IGDB's case-insensitive exact match), on that platform, released that year
  on it. None or several: `none`. Descriptors only when IGDB's ESRB letter is
  the one sent (`mismatch` otherwise). Never a guess.
- **Keys:** read from the Worker secrets `TWITCH_CLIENT_ID` and
  `TWITCH_CLIENT_SECRET`; the app access token is fetched and renewed by the
  Worker (kept in D1), with one retry when IGDB says it ran out. No key in
  the repo, the tests or GitHub secrets.
- **Cache:** every answer in D1, "checked, none found" and "several" too, so
  a repeat lookup never asks IGDB. "Try again later" answers aren't kept.
- **Limits:** IGDB's 4 requests a second and 8 open, counted in D1 across
  every copy of the Worker (over them: `later` with `retryAfter`); 10 games a
  request, 16 KB a body, 30 requests a minute per address (429). D1 or
  free-tier errors: 503 "later". Not a proxy: one path, fixed queries, names
  with quotes or backslashes refused, only ESRB descriptions go out.
- **Platforms:** the ES-DE -> IGDB platform map from the IGDB scraper removed
  on Oct 28 (its token request and name matching too), plus ps5, xboxseries,
  switch2. The old scraper isn't restored.
- **Why:** XBSX's ESRB badge can show descriptors next to the letter x-esrb
  gives; ScreenScraper and LaunchBox don't have them.
- **Not changed:** the Pegasus X app and the XBSX theme (nothing calls the
  Worker yet). The Android build number still moves with this push (every
  push builds), with the same app.
- **Tests:** `server/esrb-worker/test/test.mjs` (Node 22, run here, 16
  passing): D1 as an in-memory SQLite, Twitch and IGDB faked (made-up
  data): the four test games, D1 cache (none found kept), letter mismatch,
  several of one name, token expiry and one retry, IGDB 429, 4/s and 8-open
  limits, per-address limit, wrong path/method/size/JSON, injection-shaped
  names, missing keys/binding, D1 failing. Not run against Cloudflare or the
  real IGDB: `README.md` has the deploy steps and the four-game test
  (`test.json`).
- **Files:** server/esrb-worker/{worker.js, schema.sql, README.md, test.json,
  test/test.mjs}, CHANGELOG.md.
- **Commit:** "Server: ESRB content descriptors from IGDB (esrb-worker)".

## 2026-11-25

### Scraper: the ESRB rating (x-esrb)

- **What:** the scraper writes `x-esrb` (themes read it as `game.extra.esrb`:
  XBSX's ESRB badge) with one of EC, E, E10+, T, M, AO or RP, from the
  source's own ESRB value only: ScreenScraper's `classifications` entry of
  type "ESRB" (its text: "E10+"), LaunchBox's `ESRB` element ("E10+ -
  Everyone 10+": the code before " - "). KA, Not Rated, K-A, blank, PEGI,
  ages, the review score or anything else: nothing written. Each game's
  log says what the source had and what was written.
- **How it's filled:** under Other metadata (Details), like the other
  details: only when the game has no x-esrb line (one typed by hand is
  kept) unless Overwrite is on; ScreenScraper first, LaunchBox for what's
  still missing. Saved as the other scraped fields (save_game_metadata,
  scraped): the same files, backups and recovery.
- **Games scraped before:** "Missing anything" (Settings > Scraper > Games)
  counts a game with no x-esrb as missing something (with Other metadata
  on), so a scrape of what's missing fills it, nothing else changing (no
  Overwrite: the art and details they have stay). The count on that row
  matches.
- **LaunchBox's indexes** keep each game's ESRB now (`esrb` in
  launchbox/index/*.json; status.json `"index": 2`). Indexes read in before
  don't have it: the scraper's log says so at each run (and status() has
  `lacksEsrb`) until LaunchboxDB is updated once (Scraper > Accounts), which
  reads them in again from the download. Reading them in logs the ESRB
  values the database has.
- **Not changed:** the review score (`rating`, Ratings), art, the other
  fields and x- lines, the theme; no new setting or row.
- **Tests:** test_Scraper: every ESRB value (ScreenScraper's and
  LaunchBox's) to x-esrb or nothing; ScreenScraper answers: E10+ gives
  x-esrb: E10+ (the review score as before), KA nothing, a PEGI entry only
  nothing, no classifications nothing, a game's own x-esrb kept (replaced
  with Overwrite), Details off nothing; LaunchBox games: "E - Everyone"
  gives E, Not Rated / blank nothing, a game's own kept.
  test_LaunchBoxDb: a sample Metadata.xml read into the index, ESRB kept
  as written, the old-index flag. Test env: the real LaunchBox download's
  ESRB values and Super Mario World's x-esrb line.
- **Files:** `src/backend/Scraper.h`, `Scraper.cpp`, `src/backend/LaunchBoxDb.h`,
  `LaunchBoxDb.cpp`, `src/backend/model/internal/settings/Settings.cpp`,
  `src/frontend/menu/settings/ScraperScreen.qml`,
  `tests/backend/scraper/test_Scraper.cpp`,
  `tests/backend/launchboxdb/test_LaunchBoxDb.cpp`, `tests/testenv/run.sh`,
  `CHANGELOG.md`.
- **Commit:** "Scraper: the ESRB rating (x-esrb)".

### Gamepad layout: your controller picture; Look is Appearance

- **What:** Settings > Gamepad layout shows your controller picture
  (Xbox, front view, 839 x 561, transparent around it) in place of the
  Xbox Series outline of 2271, used as it is: `src/frontend/assets/gamepad/preview.png`
  (sha256 8369922d7993d3baa0a16ad683aa73573d26caff874c4f4f18a4e6f0cd0ebc93,
  the file as it came through the chat). It keeps its shape (fit, never
  stretched), is read in at the size it's shown and drawn smoothly.
  Every button's highlight was moved onto it, measured on the picture: A,
  B, X, Y, the d-pad's four arms, both sticks (axes and presses), View,
  Menu, the Xbox button. Bumpers and triggers can't be seen from the
  front: LB / RB sit in the middle of the white shoulder pieces at the top,
  LT / RT on those pieces' outer ends (where the triggers are, behind
  them). Settings' group "Look" reads "Appearance": the same rows, in the
  same order.
- **Not changed:** the button list, labels, prompts and pictures on the
  page; `preview.svg` (the 2271 drawing's source) stays in the folder,
  unused; everything else.
- **Tests:** test env step 18: the picture alone (GamepadPreview.qml as the
  app has it) in qmlscene, every button's highlight at 0.3 of 854, 1280 and
  1920 wide screens, its middle checked against the button on the picture
  (qmlscene added to the test environment's optional packages). The
  Settings screenshots show Appearance.
- **Files:** `src/frontend/assets/gamepad/preview.png`,
  `src/frontend/menu/settings/gamepad/GamepadPreview.qml`,
  `src/frontend/menu/settings/SettingsMain.qml`,
  `tests/testenv/gamepad_points.qml` (new), `tests/testenv/run.sh`,
  `.github/workflows/test-env.yml`, `CHANGELOG.md`.
- **Commit:** "Gamepad layout: your controller picture; Look is Appearance".

### Metadata analyzer, first build: tabs, suggested merges, merges as aliases

- **What:** Library > Genres is Library > Metadata, with three tabs
  (LB / RB on a tab's list, or a tap): Genres, Publishers, Developers. Each
  lists its values with game counts, Search..., Only ... with 1 game and
  Sort; a value opens its games (a game opens in Library) and its spellings
  that differ in ways you can't see, side by side. Genres keeps "Change this
  genre in all N games" as it was.
- **Suggested merges** (a row at the top of each tab), looked for on a
  thread of their own, never applied by themselves. Near-certain: the same
  once lowercased, accents and punctuation out, "&" as "and", a leading
  "The" and a trailing Inc / Ltd / Co / Corp / LLC / GmbH / S.A. / K.K.
  out. Regional: the same once a trailing NA / USA / of America / Europe /
  EU / UK / Japan / JP is out too. Maybe: the same without spaces, one
  inside the other, or 1-2 letters off (by length; not when only numbers
  differ). A division is never suggested with its parent (one's words all
  in the other's: Sega AM2 / Sega, Nintendo EAD / Nintendo).
- **Merge:** a suggestion opens Merge: every spelling with its game count,
  A ticks or unticks, Show as (the most used to start with; A takes the
  next ticked one), the games that change, then a confirm. It's an alias,
  never a game edit: `metadata/aliases.json` in the Pegasus X folder
  (SafeFile), applied when games are loaded, after the game list cache (so
  the cache and each game keep their files' spellings), and to the loaded
  games at once (themes too). It survives a reload, a restart and a
  rescrape (the old spelling folds in again). A game with two spellings
  that now match shows the name once. Chains are folded (A->B then B->C
  keeps A->C and B->C) and loops refused.
- **Merged** (a row per tab): the merges, A undoes one (with a confirm).
- **Change this genre** now builds each game's new list from the genres
  its file has (a merged name never goes into a file it didn't come from);
  every in-place change of a game (Library, Change this genre, the scraper)
  keeps its file's spellings and shows them through the aliases.
- **The alias file** is in damaged-file recovery (a JSON object; empty is
  not damage), in backups and restores (with metadata/), and Start over
  deletes it (with metadata/).
- **Big libraries:** the values are read in one pass in C++ (timed in the
  log), the suggestions on their own thread.
- **Controls:** D-pad, LB / RB tabs on a tab's list and 10 rows elsewhere,
  LT / RT top / bottom, A open / tick, B back; one hint bar with the round
  A/B/LB/RB/LT/RT pictures; touch works (tabs, rows, the confirms).
- **Not in this build:** the Missing tab (missing-field counts by system,
  open in the editor), rescrape hooks, "Looks wrong" checks, any option to
  write a merge into game files.
- **Not changed:** scraped files, gamelists, ROM-folder metadata.pegasus.txt
  and the read-once copies are never written by a merge or undo; setup,
  logins, backups' secrets, the theme, the scraper, file and library formats,
  launch commands, artwork.
- **Tests:** test_MetadataAliases (new: the keys, Nintendo grouped and Sega
  AM2 / Nintendo EAD never with their parents, chains and loops, undo,
  aliases on loaded games and the files' spellings kept, the file across a
  restart and a rescrape, recovery's check, 5000 values); test_BackupReset
  (the alias file in a backup, restored, deleted by Start over); test env:
  the Genres steps as before (one more row above them), and step 17: a
  publisher and developer fixture, two merges, Developers' suggestions,
  Merged, checksums of every metadata file, gamelist and game directory file
  before and after, a restart with a rescraped old spelling, undo, the alias
  file junked and put back.
- **Files:** `src/backend/MetadataAliases.h`, `MetadataAliases.cpp` (new),
  `src/backend/backend.pro`, `CMakeLists.txt`, `src/backend/model/gaming/Game.h`,
  `src/backend/providers/ProviderManager.cpp`, `src/backend/Recovery.h`,
  `Recovery.cpp`, `src/backend/model/internal/settings/Settings.h`,
  `Settings.cpp`, `src/frontend/menu/settings/MetadataScreen.qml` (was
  `GenresScreen.qml`), `GenreKey.js`, `MetadataEditor.qml`,
  `src/frontend/frontend.qrc`, `tests/backend/metadataaliases/` (new),
  `tests/backend/backend.pro`, `tests/CMakeLists.txt`,
  `tests/backend/backup/test_BackupReset.cpp`, `tests/testenv/run.sh`.
- **Commit:** "Metadata analyzer: tabs, suggested merges, merges as aliases".

## 2026-11-24

### Setup: on screen at the start too

- **What:** build 2275's setup opened at the start and was covered at once:
  the start's theme switch (`theme.finishSwap`, 120 ms after the theme is
  set) gave the loading screen the focus, and setup is only visible with the
  focus. Its test env run showed it (the splash on every setup screenshot,
  setup never finished, the restarts at step 1, and the checks that read the
  library after the first start failing with it). While setup is open the
  switch now only sets the theme's source back (still empty until setup is
  done) and leaves the focus alone. A "Setup: on screen" / "off screen" log
  line, and the test env checks the order: on screen, finished, off screen,
  theme.
- **Not changed:** everything else of 2275.
- **Tests:** test env again (setup's steps, restarts, the library checks).
- **Files:** `src/frontend/main.qml`, `tests/testenv/run.sh`, `CHANGELOG.md`.
- **Commit:** "Setup: on screen at the start too".

### Setup that stays done, nothing behind it, Pick my ROMs folder

- **Why setup never finished (the cause):** any library read while setup
  was open gave the loading screen the focus (main.qml, the scanner's
  `onRunningChanged`), and setup's screen is only visible while it has the
  focus. Leaving Game directory after adding systems reads the library, so
  setup vanished, the theme came up, `finish()` never ran, and its step
  file stayed: every start went on a step back. The theme was also already
  loaded under setup (it opened from the theme's first load, lead 1: chime,
  welcome toast).
- **Leads:** 1 confirmed (with the focus cause above). 2: safe-save
  leftovers or recovery can't bring a step file back (recovery doesn't
  check it; removing it leaves no `.pxsave`/`.pxold`); `finish()` ran on
  every way out but the one above; step 1's copy did copy `pegasusx-wizard`
  into the new folder (unused there, now left out). 3: on Android "inside
  the app" is `/storage/emulated/0/pegasus-frontend`, shared storage (Qt
  5.15's GenericDataLocation): Clear data doesn't empty it, so the old
  setup, library and art loaded with no question. Start over did delete a
  picked App Data Folder's data and kept `pegasusx-root.txt`, but left the
  older copy in the app's own folder, and what the running app held in
  memory (theme settings, Pegasus X settings) was written back afterwards.
- **One done marker:** `pegasusx-setup-done` in the app's own storage
  (AppDataLocation: Clear data and an uninstall empty it), the step beside
  it (`pegasusx-setup-step`), both with SafeFile; decided once at the start
  (`SetupState.cpp`), one "Setup:" log line. An older build's finished
  setup (`pegasusx-root-asked` or a folder setting, no step, the app's
  cache not empty) counts as done and gets the marker; an older build's
  step goes on. Done or skipped, setup only comes back with Run setup again
  or Start over.
- **While setup is open:** no theme (so no theme sounds or toasts), no
  update check, no Pegasus X toasts, no background ROM folder refresh, no
  library read at the start; setup reads the library for step 4 and when
  it ends, staying on screen ("Reading your games..."). Finished or
  skipped: the theme loads once, then what a start shows (update check,
  recovery notice). Done installs start as before.
- **Data found:** no marker but Pegasus data in the Pegasus X folder (game
  folders, favorites, game directory, theme settings, art...; not a
  settings.txt alone): step 1 asks: Use it (setup goes on with it), Start
  fresh (a confirm, then what Start over deletes, then a restart), or Pick
  another folder.
- **Start over** (as agreed) deletes Pegasus X's data and logins
  (pegasusx.ini), theme settings, the game directory, art, caches, the
  GitHub token, setup's marker, in the picked App Data Folder and, now,
  the older copy in the app's own folder too; never ROMs, ES-DE's folder,
  installed themes or which folder is used. Then Pegasus X starts again
  (nothing from before stays in memory; the theme's settings held in
  memory are dropped first) with setup at step 1. Run setup again deletes
  nothing: the theme closes until setup is finished or skipped.
- **App Data Folder:** after the copy Pegasus X starts again by itself
  (2.5 s to read the note, or Restart now) and setup goes on at step 2.
  Android: a small activity in its own process (`RestartActivity`, opened
  while Pegasus X is on screen) opens it again once the old process is
  gone; desktop: started again with the same options.
- **Pick my ROMs folder** (setup step 2, and Settings > Game directory,
  where "Add a ROM folder..." was): the folder, then every system found in
  it by folder name and the games' file types, all ticked, Select all /
  Deselect all; folders that aren't a system listed with why ("not a
  system's folder name", or "named for X, but none of its games are in
  it"), never guessed; nothing found: said so, with Pick another folder,
  Tick my systems instead, Cancel. Cancel / B adds nothing. A, touch, the
  round A/B prompts, one hint bar. Add systems (tick first) unchanged.
- **Not changed:** metadata import, art, launch commands, custom systems,
  the app picker, the scraper, other Settings screens, the theme, file and
  library formats.
- **Tests:** test_SetupState (new: new install, marker, step, older
  build's step and finished setup, Clear data with data found, defaults
  aren't data, finish then 3 starts, reopen); test_BackupReset (the older
  copy and the marker deleted, themes kept). Test env: the first start
  (data found, Start fresh's confirm cancelled, Use it, Pick my ROMs folder,
  Import, Next, Skip, step 4 with setup on screen, the theme after), 3
  restarts, Run setup again (no file changed), closed at step 2 and going
  on there, Start over with a picked App Data Folder (both copies, themes
  kept, closes itself, setup on the next start), Pick my ROMs folder
  matched / unmatched / Deselect all / Select all / Cancel / nothing found.
- **Files:** `src/backend/SetupState.h`, `SetupState.cpp` (new),
  `src/backend/backend.pro`, `CMakeLists.txt`, `src/app/main.cpp`,
  `src/backend/Backend.cpp`, `src/backend/BackupReset.cpp`,
  `src/backend/model/internal/settings/Settings.h`, `Settings.cpp`,
  `src/backend/model/memory/Memory.h`, `Memory.cpp`,
  `src/backend/providers/esde/EsdeProvider.h`, `EsdeProvider.cpp`,
  `src/app/platform/android/.../RestartActivity.java` (new),
  `MainActivity.java`, `AndroidManifest.xml`, `src/app/install.pri`,
  `src/frontend/main.qml`, `menu/settings/FirstRunWizard.qml`,
  `GameDirectory.qml`, `RootFolderSetup.qml`, `BackupResetScreen.qml`,
  `tests/backend/setupstate/` (new), `tests/backend/backend.pro`,
  `tests/CMakeLists.txt`, `tests/backend/backup/test_BackupReset.cpp`,
  `tests/testenv/run.sh`.
- **Commit:** "Setup that stays done, nothing behind it, Pick my ROMs folder".

### Damaged-file recovery: an emptied pegasusx.ini isn't damage

- **What:** an empty pegasusx.ini, pegasusx-private.ini or
  sdl_controllers.txt passes the check now, whatever its last good copy
  had (like favorites.txt and game_dirs.txt); its good copy becomes the
  empty file.
- **Why:** build 2273's test env showed QSettings writes pegasusx.ini as an
  empty file when its last entry is removed (the first start takes out an
  old `[genres] hidden=platform`). Recovery took that for damage and put
  the good copy back, old entry and all, at every start after (8 times,
  8 empty files in `damaged/`). An empty file can't be told apart from a
  save cut short, so emptied wins (never flag a file emptied on purpose).
- **Not changed:** the other checks; JSON files, stats.db, settings.txt,
  the ROM folder list and pegasusx-root.txt as before.
- **Tests:** test_Recovery: empty ini, private ini and sdl_controllers.txt
  with a non-empty good copy aren't flagged; test env step 16 again.
- **Files:** `src/backend/Recovery.cpp`,
  `tests/backend/recovery/test_Recovery.cpp`, `CHANGELOG.md`.
- **Commit:** "Damaged-file recovery: an emptied pegasusx.ini isn't damage".

### Damaged-file recovery: build fix (the list of copies to put back)

- **What:** `Recovery.cpp` filled its list of `.pxsave` / `.pxold` copies
  with `list = { ... }`, which Qt 5.15's QStringList can't tell apart from
  its other assignments; every build (Android, Linux, Windows, test env)
  stopped there. It's filled with `<<` now, the same names in the same
  order.
- **Why:** build 2272 (the commit below) didn't compile, so no APK came
  of it; this is the build to test.
- **Not changed:** anything the recovery does.
- **Tests:** the same as the commit below, now that it compiles.
- **Files:** `src/backend/Recovery.cpp`, `CHANGELOG.md`.
- **Commit:** "Damaged-file recovery: build fix (the list of copies to put back)".

### Damaged-file recovery, build 2: last good copies, startup check, notice

- **Why:** with a damaged settings.txt, favorites.txt, stats.db,
  pegasusx.ini or pegasusx-hidden.json, Pegasus X started at defaults or
  empty with no warning, and the next save wrote over the damaged file.
- **Files checked at each start, before anything reads them**
  (`src/backend/Recovery.cpp`): in the Pegasus X folder settings.txt,
  pegasusx.ini, game_dirs.txt, pegasusx-rom-folders.txt, favorites.txt,
  pegasusx-hidden.json, pegasusx-android-apps.json,
  pegasusx-android-kinds.json, stats.db, pegasusx-emulators.json,
  sdl_controllers.txt; in the private folder pegasusx-root.txt (first,
  before the Pegasus X folder is decided) and pegasusx-private.ini.
- **Damaged means:** JSON files: doesn't parse, or not an object (an
  array for pegasusx-emulators.json). stats.db: no SQLite header, or
  `PRAGMA integrity_check` isn't "ok". Text files: zero bytes in it, not
  UTF-8, or control characters; then settings.txt / the .ini files /
  sdl_controllers.txt / the ROM folder list are damaged when fewer than
  half their lines are lines of their kind ("key: value", "key=value" or
  "[section]", a mapping, "folder<TAB>system"); pegasusx-root.txt must be
  one absolute path. An empty file is damage only when its last good copy
  isn't empty (and for the ROM folder list, when it had folders);
  favorites.txt and game_dirs.txt may always be empty (and, from the next
  commit up, the .ini files and sdl_controllers.txt), so emptying
  favorites or hidden on purpose is never flagged (an emptied list empties
  its good copy too).
- **Last good copy:** `<name>.pxgood` beside the file, written with
  SafeFile, only from a file that passed, made again when they differ.
  pegasusx-private.ini's and pegasusx-root.txt's stay in the private
  folder; backups never take them.
- **Damaged file:** moved (never deleted or written over) to `damaged/`
  in the Pegasus X folder (`damaged/` in the private folder for the
  private files), named "yyyy-MM-dd_HH-mm-ss <name>" (stats.db's
  -journal/-wal/-shm with it). Its good copy takes its place if it passes,
  else that file starts at its defaults (no file); a good copy that fails
  goes to `damaged/` too. A file that can't be moved is left as it is.
- **Missing after a cut save:** with `.pxsave` and `.pxold` both there,
  `.pxsave` is tried first (written in full before the old file was
  moved), then `.pxold`; with one, that one. The first that passes the
  check is renamed back; if none passes they go to `damaged/` and the
  good copy (or defaults) is used. Missing with neither: left alone (first
  start, or removed on purpose). A fine file's leftover `.pxsave` /
  `.pxold` are removed.
- **Notice** (`RecoveryNotice.qml`): once after the start, only when
  something was fixed: which files and how, with Keep (B), Restore from a
  backup (X: Backup & reset's restore picker) and Details (Y: the reason
  and what went to `damaged/`, full paths). A on a button and touch too;
  the round A/B/X/Y prompts. Each action is a "Recovery:" log line.
- **Start over** (your answer) also deletes the `.pxgood` copies and the
  `damaged/` folders (Pegasus X folder and private), listed on its page;
  pegasusx-root.txt's good copy stays with the folder setting.
- **Not changed:** file and library formats, defaults, the theme, other
  screens, logging, backups' contents.
- **Tests:** new test_Recovery (junk / half-cut / wrong-type per kind,
  empty on purpose, ROM folders emptied, missing with .pxold, .pxsave,
  both, both with .pxsave cut, nothing whole, damaged good copy ->
  defaults, leftovers cleaned, other files byte-for-byte unchanged);
  test_BackupReset checks Start over removes them; test env step 16
  (settings.txt junk, hidden/favorites cut in half, game_dirs.txt only as
  .pxold, pegasusx.ini zeros; the notice, Details, Keep, Restore, and a
  clean start with no notice).
- **Files:** `src/backend/Recovery.h`, `Recovery.cpp` (new),
  `src/backend/backend.pro`, `CMakeLists.txt`, `src/app/main.cpp`,
  `src/backend/BackupReset.cpp`,
  `src/backend/providers/esde/EsdeProvider.cpp`,
  `src/backend/model/internal/settings/Settings.h`, `Settings.cpp`,
  `src/frontend/menu/settings/RecoveryNotice.qml` (new),
  `BackupResetScreen.qml`, `src/frontend/main.qml`, `MenuLayer.qml`,
  `frontend.qrc`, `tests/backend/recovery/` (new), `tests/backend/backend.pro`,
  `tests/CMakeLists.txt`, `tests/backend/backup/test_BackupReset.cpp`,
  `tests/testenv/run.sh`.
- **Commit:** "Damaged-file recovery: last good copies, startup check, notice".

### Settings: three rows back on the main list; Gamepad layout's controller and icons

- **Main list:** Reload all games (Games, below RetroAchievements), Gamepad
  layout and Mouse support (Controls, each its own row below Change
  controls) moved back from Advanced, with the same labels, descriptions
  and actions (Reload: the main list's own reload, as before the regroup).
  Main: Games (5 rows), Look (3), Controls (3), Pegasus X (3), Advanced...
  Advanced keeps Pegasus X folder, Accessible Android directories, Scan
  for games on launch, Missing games, Data sources, Fullscreen mode; its
  row's description says so. Gamepad layout from the main list opens as
  its own full screen with its bottom bar (as it did before the regroup),
  and B comes back to its row.
- **Gamepad layout's controller** (`assets/gamepad/preview.png`, source
  `preview.svg` beside it): an Xbox Series controller in thin white
  outlines, no fill, on a transparent background, 512 x 340: body and
  grips, outlined bumpers on the top edge with the triggers above them,
  sticks as double rings (left upper left, right lower right), the d-pad
  as an outlined cross lower left, A B X Y as outlined circles with white
  letters (Y top, X left, B right, A bottom), View and Menu as small
  circles. Guide: the XBSX-Experience theme's sphere
  (`assets/images/Xbox-logo2-tight.png`), embedded as it is, not redrawn.
- **The dots on it:** checked on a render of each of the 21 inputs at
  1280 x 720 and 1920 x 1080. The dots and the axis bars sit on their
  inputs. LB and RB moved into the middle of the new bumpers (fieldPoints).
  One more fix was needed in `GamepadPreview.qml`: the dots were placed on
  the item's box, but the picture keeps its shape inside it (the item gets a
  width; its height stays 340), so on a 1280 x 720 screen they sat about 12
  px low and on 1920 x 1080 about 15-20 px to the side. They're placed on
  the picture as drawn now (its painted size and offset).
- **Gamepad layout's icons** (`assets/gamepad/x360/`, the names as they
  were): Guide is the theme's sphere (`Xbox-logo2-tight.png`, copied as
  it is; the old picture is the fallback in `stock/guide.png`). Left Press
  is the theme's stick-press badge (`assets/images/kb_badge_l3.svg`, as it
  is, `lsb.svg`); the theme has no R one, so Right Press is a copy of it
  with its "L" drawn as an "R" (`rsb.svg`, same size, lines and colour).
  The old `lsb.png` / `rsb.png` (the theme's 6.png / 9.png press arrows) are
  gone; the stock ones stay the fallback. Only Gamepad layout uses these
  three files. The other icons are as they were.
- **Not changed:** any setting or saved value, the field list, its hint
  bar, header, gamepad picker, navigation, mapping, the recorder,
  sdl_controllers.txt, other screens, the theme.
- **Tests:** test env: the main list (top, bottom), Advanced, the
  updater's switch, Gamepad layout from the main list and back on its row.
- **Files:** `src/frontend/menu/settings/SettingsMain.qml`,
  `SettingsAdvanced.qml`, `SettingsScreen.qml` (a comment),
  `gamepad/GamepadPreview.qml`, `gamepad/GamepadField.qml`,
  `src/frontend/assets/gamepad/preview.png`, `preview.svg`,
  `x360/guide.png`, `x360/lsb.svg`, `x360/rsb.svg` (new),
  `x360/lsb.png`, `x360/rsb.png` (removed), `stock/guide.png` (the old
  Guide), `src/frontend/frontend.qrc`, `tests/testenv/run.sh`.
- **Commit:** "Settings: three rows back on the main list; Gamepad layout's controller and icons".

### Scraper part 2: the game, not its edition (LaunchBox, libretro)

- **Where the wrong picks came from:** LaunchBox's matching compares plain
  names: lowercase letters and digits only, with anything in brackets
  taken out (meant for "(USA)"). So on the database's SNES list
  "Chrono Trigger+" (a 2024 entry) is "chronotrigger", and on its Xbox list
  "Need for Speed: Most Wanted (Black Edition)" is "needforspeedmostwanted":
  both scored 100, the same as the game itself, and the order of the
  database decided (the edition came first). The system's own platform's
  best is used at once, so nothing else looked again. The Android entry
  that got the 2012 game: its 2005 original (PlayStation 2) and the 2012
  Android game both scored 100, and nothing told them apart.
  ScreenScraper matches on its own server (checksum, then the name sent),
  and Hasheous by checksum only: neither picks among names here. libretro
  takes the exact file name first, and only else the closest name (85 or
  more): that last step is where an edition could come in.
- **Now:** a name with an edition the wanted one doesn't have (a "+" or
  "Plus", "... Edition", Deluxe, HD, Remastered, GOTY / Game of the Year,
  Collector's, Director's Cut, Definitive, Anniversary; in brackets too)
  costs 10 points per edition (and so does one the wanted name has that
  the found one lacks): the game itself (100) beats its edition (90). An
  edition the file's name or the game's title names is the one wanted, so
  that file gets the edition. An edition with no plain game on the platform
  is still found (90 is sure enough). The same cost in libretro's closest
  name.
- **Year:** each game to scrape carries a year: the file name's "(2005)",
  else the game's release date. On the same score the game of that year
  comes first, and when two platforms tie (an Android port and its
  original), the only one of that year is used; with no year, or none or
  both of that year, it's still left for your check, as before. LaunchBox's
  data has no region; libretro's closest name already prefers the ROM's
  region.
- **Not changed:** a game you picked (Needs your check > Use this match,
  or Choose) is used by its id as before: the scoring isn't asked;
  ScreenScraper and Hasheous; the sources and their order; the speed
  changes of the last build; any setting or default.
- **Tests:** `test_LaunchBoxDb`: the editions of names (10 cases); SNES
  Chrono Trigger gets Chrono Trigger, not Chrono Trigger+ (listed first);
  Xbox Need for Speed Most Wanted gets the game, not the Black Edition
  (listed first); a file or title that names the edition gets it (Black
  Edition, Chrono Trigger+), and an edition alone is still found; a picked
  game by its id is that game; a year breaks the 2005 / 2012 tie (and no
  year, or another one, leaves it a tie).
- **Files:** `src/backend/LaunchBoxDb.cpp`, `src/backend/LaunchBoxDb.h`,
  `src/backend/Scraper.cpp`, `src/backend/Scraper.h`,
  `src/backend/model/internal/settings/Settings.cpp` (the year of a game to
  scrape), `tests/backend/launchboxdb/test_LaunchBoxDb.cpp`.
- **Commit:** "Scraper part 2: the game, not its edition (LaunchBox, libretro)".

### Scraper speed, part 1: shorter waits, downloads at once, smaller files, timings

- **Shorter waits** (`Scraper::get`): every request waited up to 120 s with
  no data, and a stalled one was tried again after that, so one stuck
  request could cost 2 to 8 minutes. Now a lookup (ScreenScraper, Hasheous,
  libretro's lists) gives up after 15 s with no data and is tried once more
  after 2 s; a 429 still waits Retry delay and is tried Retries times, as
  before. A picture, video or manual (and a match's picture in Choose)
  gives up after 20 s with no data, isn't tried again, is logged ("no data
  for 20 s, skipped") and the next file goes on. The wait is for no data at
  all (Qt's transfer timeout starts again with each piece that arrives): a
  slow download that keeps coming is never cut. The stop after 3 requests in
  a row with no answer is as it was.
- **Downloads at once:** a game's files were fetched one at a time. Now up
  to 4 at once from images.launchbox-app.com and thumbnails.libretro.com,
  and from ScreenScraper as many as your account's `ssuser.maxthreads`
  (read from each jeuInfos answer; 1 without it), any other server one at a
  time. They're stored in the order they were asked for, whatever order
  they arrive in, so the slots come out as before (the 2D box before the 3D
  one); the checks (a picture, a PDF, a video), the resizing off the main
  thread and storeMedia are as they were. The miximage is made after the
  last one, and Stop ends the ones on their way at once and saves what came.
- **Smaller files from ScreenScraper:** its picture links ask for the size
  Image size keeps (`maxwidth` / `maxheight`: 2560x1440, 1920x1080,
  1280x720, 640x480; nothing for Original), logos at most 1000x600; not
  videos or manuals. The final resize is still made here (process_image).
  The two items are added to the link as it came, so nothing else in it is
  written differently.
- **Timings in the Scraper log:** the checksum ("Checksum made (12.0 MB,
  0.3 s)"), each lookup (ScreenScraper, with how many downloads at once;
  Hasheous; LaunchBox), each download with its size ("Downloaded covers
  (175 KB, 0.4 s)"), all the downloads ("Downloads done: 7 of 7 in 1.9 s (at
  most 4 at once)"), the miximage, the save and the game ("Game done in
  12.3 s"). Links in the log still lose their query (no password or key).
- **Not changed:** the Scraper settings and their defaults, the settings
  screens, how matches are made, file names, folders, the metadata format,
  the theme.
- **Tests:** `test_Scraper` (new), against a server on the same machine: a
  lookup with no answer (given up at 15 s, once more after 2 s, done at
  about 32 s); a picture with no answer (skipped at about 20 s, asked once);
  a picture that arrives slowly over 28 s (all of it, not cut); nine
  pictures four at once (all saved, the same slots, files and order as one
  at a time, never more than four on their way, arriving out of order);
  Stop with four on their way (ends within a second, nothing new started).
- **Files:** `src/backend/Scraper.cpp`, `src/backend/Scraper.h`,
  `tests/backend/scraper/*` (new), `tests/backend/backend.pro`,
  `tests/CMakeLists.txt`.
- **Commit:** "Scraper speed, part 1: shorter waits, downloads at once, smaller files, timings".

### Test env builds again (fix to the own metadata test)

- **What:** the test environment's build stopped at Settings.cpp: its new
  own-metadata test reads a file with Pegasus' reader, whose result (a list
  of `FileFilter`) needs `PegasusFilter.h`, which wasn't included. That code
  is only built for the test environment, so the app and the compile check
  weren't affected. The header is included now.
- **Files:** `src/backend/model/internal/settings/Settings.cpp`.
- **Commit:** "Test env builds again (fix to the own metadata test)".

### Lists: LB / RB 10 rows, LT / RT top / bottom (the XBSX standard)

- **What:** Pegasus X's long lists had the bumpers and triggers the other
  way round from the XBSX-Experience theme. Now LB / RB move 10 rows up /
  down (stopping at the ends) and LT / RT go to the top / bottom, in
  Library, Game directory, Scraper, RetroAchievements, Genres, Android apps
  to import and Backup & reset (the file browser already does, previous
  entries). The hints say so: "LT / RT top / bottom" where they said
  "LB / RB top / bottom", and the two prompt bars that show both have them
  swapped.
- **Its own commit**, to be rolled back alone with `git revert`.
- **Not changed:** the Theme downloader (LB / RB change its tabs there, no
  list jump), the on-screen keyboard (LB / RB move the cursor, LT / RT
  change page), the button mapping itself.
- **Tests:** test env: the steps that went to the top with LB or the bottom
  with RB now use LT / RT.
- **Files:** `src/frontend/menu/settings/MetadataEditor.qml`,
  `GameDirectory.qml`, `ScraperScreen.qml`, `RetroAchievementsScreen.qml`,
  `GenresScreen.qml`, `AndroidAppPicker.qml`, `BackupResetScreen.qml`,
  `tests/testenv/run.sh`.
- **Commit:** "Lists: LB / RB 10 rows, LT / RT top / bottom".

### Test env: Add a ROM folder goes through the new browser

- **What:** the test step for Game directory > Add a ROM folder pressed LB
  for the last folder and Down to "Use this folder", as the old browser had
  them; the reworked browser (previous entry) has them in the quick jumps
  and on X. The step now goes Y > Suggested > X. Test only.
- **Files:** `tests/testenv/run.sh`.
- **Commit:** "Test env: Add a ROM folder goes through the new browser".

### Legacy cleanup, own metadata files at import, file browser rework

- **GameDirEditor.qml deleted** (and its line in `frontend.qrc`): nothing
  opened it since 80571ecb / 77fc6f60, and no test opens it by name
  (`--pegasusx-open` is used for other screens only). There were no
  translation files with its strings. `GameDirEditorEntry.qml` and
  `GameDirEditorButton.qml` stay (Advanced > Accessible Android directories
  uses both), and so does `FilePicker.qml`.
- **A ROM folder's own metadata file** (metadata.pegasus.txt, metadata.txt,
  *.metadata[.pegasus].txt), checked: a ROM folder added through Game
  directory or setup isn't a game directory (game_dirs.txt lists only
  `gamedirectory`); its own file is read once, when the folder is imported,
  into `gamedirectory/<system>/metadata.pegasus.txt`, and that copy is the
  one used and edited from then on (kept as it is, as decided). What was
  missing at import, now carried into the copy:
  - each game's `workdir:` (was dropped; a relative one is made a full path
    against the file's folder, as Pegasus reads it from there);
  - each game's `launch:` when it was your collection's and the system's
    collection has another one (a game used the system's then); a launch
    whose program is a relative path (`./run.sh ...`) is made a full path.
  Titles, fields, x- fields and assets carry over as before. Not supported
  (as before): your file's collection rules (`extensions:`, `files:`,
  `regex:`, `ignore-files:`), games whose files the system's extensions
  don't match, a game file's own `launch:`.
- **Restore from a ROM folder's own file** (new, manual): Settings > Game
  directory > a system > Folders > a folder > "Restore its games from its
  own metadata file...", only for a folder that has one, asked first. The
  copy's entries for the games your file lists are taken out (the system
  file backed up in `backup/<system>/` first, as "restore") and the folder
  read again, so they come back as the import makes them; other games stay
  as they are.
- **File browser** (`FilePicker.qml`: Game directory, setup, Backup &
  reset, Library art, ES-DE import, the Pegasus X folder): the folder's name
  and its whole path at the top; "Up a folder (<parent>)" as the first row;
  folders with their icon and a ›, files that can be picked bold, others
  grey; "Use this folder" (and "Create new folder...") over the list, always
  in view, X picks it; the row lights at once and the list scrolls to it
  smoothly; a scroll mark on long folders; going up lands on the folder you
  left. Buttons: A open, B up a folder (out on the drives), X use this
  folder, Y quick jumps (Drives and Last folder are there), LB / RB 10 rows,
  LT / RT top / bottom. One hint bar, the round one, with few prompts.
  Touch: tap a row, the up row, the buttons; drag to scroll; tap outside to
  close. What it returns (pick, pickFile, pickFolder, cancel) and how paths
  are kept are the same.
- **One hint bar:** Backup & reset hides its own while the browser is open
  (it showed two), and so does setup while a step's screen is open.
- **Tests:** test env: a ROM folder with its own metadata.pegasus.txt
  (titles, developer / publisher / genre / summary, an x- field, box art, a
  relative launch and workdir, an absolute one) added as Game directory adds
  one; the copy checked line by line and read back the way Pegasus reads the
  game directory (title, developer, players, release, art, x- field, each
  game's launch and workdir); an edit undone by Restore, other games kept, a
  backup made, a wrong folder refused; then taken out again. The browser:
  shots on the drives, in a folder, at the bottom (Game directory) and in
  Backup & reset; Add a folder now goes Y > Suggested > X.
- **Files:** `src/frontend/menu/settings/GameDirEditor.qml` (deleted),
  `src/frontend/frontend.qrc`, `src/backend/providers/esde/EsdeProvider.cpp/.h`,
  `src/backend/providers/GameDirectory.cpp/.h`,
  `src/backend/model/internal/settings/Settings.cpp/.h`,
  `src/frontend/menu/settings/GameDirectory.qml`,
  `src/frontend/menu/settings/gamedireditor/FilePicker.qml`,
  `src/frontend/menu/settings/BackupResetScreen.qml`,
  `src/frontend/menu/settings/FirstRunWizard.qml`, `tests/testenv/run.sh`.
- **Commit:** "Legacy cleanup, own metadata files at import, file browser rework".

### Two "Data folder" labels renamed

- **What:** "Data folder" named two different folders. Setup step 1 (the
  whole Pegasus X folder: settings, themes, game details, scraped art) is
  now **App Data Folder**; Library > Options' row for where scraped art and
  art you pick are kept (`Internal.settings.dataDir`) is now **Scraped Art
  Folder**. Neither name was shown anywhere else (the step list draws step
  1 from the same name; the row's folder picker has no title of its own).
- **Not changed:** "Pegasus X folder..." in Settings > Advanced, Library's
  "Clear backups", any path, setting key, saved value, folder move,
  import / scrape behaviour, code comments or variable names.
- **Tests:** test env screenshots (Library > Options); setup's step list
  isn't reachable there (setup never opens in the test env).
- **Files:** `src/frontend/menu/settings/FirstRunWizard.qml`,
  `src/frontend/menu/settings/MetadataEditor.qml`.
- **Commit:** "Two \"Data folder\" labels renamed".

### Gamepad layout from Advanced: a full screen again

- **What:** opened from Settings > Advanced, Gamepad layout was drawn on
  top of the Advanced list, both showing (test env shot). Root cause: from
  the main list it was a screen that slid in over the list; from Advanced
  it opens on top of Advanced (so B comes back to Advanced), and its screen
  has no background of its own. Advanced is now hidden while Gamepad
  layout is open, and shown again when it closes, so it looks as it did.
  The other three screens Advanced opens (Pegasus X folder, Android
  directories, Data sources) are dialogs and stay drawn over it, as they
  were over the main list.
- **Not changed:** Gamepad layout itself, what B does, the mapping.
- **Tests:** test env: Gamepad layout shot, and Advanced again after B.
- **Files:** `src/frontend/menu/settings/SettingsScreen.qml`.
- **Commit:** "Gamepad layout from Advanced: a full screen again".

### Gamepad layout: the footer loads again (fix to the button art)

- **What:** Settings > Advanced > Gamepad layout lost its footer (B back,
  and with it the screen's layout below the list). Root cause: the button
  art build added `mipmap: true` to the footer's B picture, and
  `GamepadFooter.qml` imports QtQuick 2.0, where Image has no `mipmap`
  (it came in 2.3), so QML refused the file ("Type GamepadFooter
  unavailable"). Removed there, and from `GamepadField.qml` too (it
  imports 2.15, so it worked, but it isn't needed: the pictures are drawn
  smooth anyway).
- **Not changed:** the pictures (still the theme's, the stock ones as the
  fallback), the screen, the mapping.
- **Tests:** test env: Gamepad layout shot; the log is checked for
  "unavailable" / "not available" lines.
- **Files:** `src/frontend/menu/settings/gamepad/GamepadFooter.qml`,
  `src/frontend/menu/settings/gamepad/GamepadField.qml`.
- **Commit:** "Gamepad layout: the footer loads again (fix to the button art)".

### Settings > Advanced: the rows show (fix to the regroup)

- **What:** Settings > Advanced opened empty, so its rows (and Missing
  games) couldn't be used. Root cause: `SettingsEntry` has a *required*
  `section`, and the Advanced rows had none, so QML refused to make the
  list ("Required property section was not initialized" in the log). Each
  row now has `section: "advanced"` (one section, no title drawn).
- **Also:** `SimpleButton` read `parent.width` while the list was letting
  go of a row scrolled out of view (parent null for that moment): four
  "Cannot read property 'width' of null" warnings when scrolling the main
  list. It's 0 then.
- **Not changed:** what the rows do, their order, any setting.
- **Tests:** test env: Advanced, Missing games (each saved pair, and picked
  both ways, `settings.txt` read back), Gamepad layout, the updater switch.
- **Files:** `src/frontend/menu/settings/SettingsAdvanced.qml`,
  `src/frontend/menu/settings/common/SimpleButton.qml`.
- **Commit:** "Settings > Advanced: the rows show (fix to the regroup)".

### Settings regroup, XBSX button art, new controller picture, themed keyboard

- **What, Settings:** the main list goes from 22 rows to 12 plus an
  Advanced page. Main: **Games** (Game directory, Library, Scraper,
  RetroAchievements) · **Look** (was General: Theme, Theme downloader,
  Language) · **Controls** (Change controls) · **Pegasus X** (Check for
  updates, Backup & reset, Accurate play times) · **Advanced...**.
  Advanced (`SettingsAdvanced.qml`, the same rows, focus and B / swipe /
  right-click as the other screens), in order: Pegasus X folder, Accessible
  Android directories, Scan for games on launch, Missing games, Data
  sources (was Enable/disable data sources), Reload all games, Gamepad
  layout (was Change gamepad layout), Mouse support (was Enable mouse
  support), Fullscreen mode (shown everywhere, as before).
- **Missing games** is one choice over the two settings there were, nothing
  new saved: Hide = `verifyFiles` on + `showMissingGames` off; Show = on +
  on; Don't check (faster) = `verifyFiles` off, `showMissingGames` left as
  it is. It shows what's saved now (`verifyFiles` off reads as Don't check
  whatever the other one says).
- **Check for updates** is one row; its automatic switch
  (`checkUpdatesOnStart`, same default) is now the top row of the updater
  screen (Up to it, A or a tap toggles it, Down back to the buttons).
- **What, button art:** every A B X Y, LB RB, LT RT, L3 R3, Start (Menu)
  and Select (View) picture in Pegasus X is now the XBSX-Experience theme's
  (`assets/images/controller/0-11.png` in luxureousproductions-bit/
  XBSX-Experience main, copied byte for byte into `assets/gamepad/x360/`
  under the names Pegasus X used). The old ones are kept in
  `assets/gamepad/stock/` as the fallback for Gamepad layout. Prompt bars:
  `RoundPromptBar` shows the pictures for all ten keys (it had them for
  A B X Y only; LB / RB / LT / RT / Start / Select were drawn), 30 px as
  A B X Y were, drawn shapes if a picture can't be loaded; the d-pad stays
  drawn (the theme has no d-pad art). `PromptBar` (setup, RetroAchievements
  messages) puts the same pictures in its text, the coloured keys if they
  can't be loaded.
- **What, controller picture:** `assets/gamepad/preview.png` (Gamepad
  layout) is a new flat drawing of an Xbox Series layout controller: left
  stick upper left, d-pad lower left, right stick lower right, A B X Y,
  View / Guide / Menu, bumpers and triggers, no logo. Same style (light
  grey body, dark parts, black outline), same 512 x 340, transparent; its
  source `preview.svg` beside it. Every `fieldPoints` entry in
  `GamepadPreview.qml` moved to the new spots.
- **What, keyboard:** Pegasus X's own on-screen keyboard
  (`OnScreenKeyboard.qml`) reskinned to the theme's keyboard look (its
  dark palette): the theme's panel, key colours, rounded keys, Xbox green
  focus frame, and its icons copied as they are (`assets/keyboard/kb_*.svg`:
  LT, LB, L3, RB, Start badges, chevrons, shift, space, backspace, enter;
  X / Y from the button art). Each icon falls back to the old words
  (`KbGlyph.qml`). Not a port: the theme's keyboard owns its own text, and
  the eleven screens that use Pegasus X's type into their own fields, with
  suggestions; the layout, keys, buttons, touch and typing are unchanged.
- **Not changed:** what any row opens, the setting keys, saved values,
  defaults, file formats, the theme API, the library, launch commands; the
  old signals of SettingsMain (kept); everything listed out of scope (Library
  Options names, Scraper extra systems, RetroAchievements beyond the
  pictures, setup wording, Help, button mapping, GameDirEditor).
- **Tests:** test env: the main list (top / bottom), Advanced, Gamepad
  layout, the updater's switch; Missing games shown for each pair of saved
  values and picked both ways, with `settings.txt` read back after each.
- **Files:** `src/frontend/menu/settings/SettingsMain.qml`,
  `SettingsAdvanced.qml` (new), `SettingsScreen.qml`, `UpdateDialog.qml`,
  `common/RoundPromptBar.qml`, `common/PromptBar.qml`,
  `common/OnScreenKeyboard.qml`, `common/KbGlyph.qml` (new),
  `gamepad/GamepadField.qml`, `gamepad/GamepadFooter.qml`,
  `gamepad/GamepadPreview.qml`, `src/frontend/assets/gamepad/x360/*`
  (12 theme files), `assets/gamepad/stock/*` (the old 12),
  `assets/gamepad/preview.png`, `preview.svg` (new),
  `assets/keyboard/*` (11 theme files), `src/frontend/frontend.qrc`,
  `tests/testenv/run.sh`.
- **Commit:** "Settings regroup, XBSX button art, new controller picture, themed keyboard".

### Damaged-file recovery, build 1: safe saves for nine files

- **What:** nine files were saved by writing straight into them (the old
  text emptied first), so a dead battery, a crash or a full storage during
  the save could leave one half-written or empty (an empty `game_dirs.txt`
  is an empty library). They're saved the safe way now, by one shared
  helper (`SafeFile`): `settings.txt` (`SettingsFile.cpp`),
  `game_dirs.txt` (`Settings.cpp`), `favorites.txt` (`Favorites.cpp`), the
  custom emulators file `pegasusx-emulators.json` (`EsdeProvider.cpp`), the
  downloaded ES-DE lists `esde-lists/es_systems.xml` and
  `es_find_rules.xml` (`Settings.cpp`), the setup step file
  `pegasusx-wizard` (`Settings.cpp`), the play session file (`Backend.cpp`),
  and two more found the same way: `pegasusx-root.txt`, which Pegasus X
  folder is used (`Paths.cpp`), and `sdl_controllers.txt`, the gamepad
  layouts (`GamepadManagerSDL2.cpp`).
- **How:** as the other Pegasus X files are saved (QSaveFile): the whole new
  text into a temporary file beside it, flushed to the storage, then renamed
  over the old one in one step. Qt's own "direct write" fallback is off.
- **Fallback** (a storage refusing that temporary file or that rename):
  a. the whole new text into `<name>.pxsave` beside it, flushed to the
  storage, its size checked; b. the old file renamed to `<name>.pxold`;
  c. `<name>.pxsave` renamed to the file's name; d. `<name>.pxold` deleted.
  (a) failing stops there; (b) failing deletes `.pxsave`; (c) failing puts
  `.pxold` back. The old file is never written into. A power cut: during
  (a), the old file is whole (a part of the new beside it); after (a), the
  old file whole, the new one whole beside it; between (b) and (c), for that
  instant, the file isn't there but both whole copies are beside it (to be
  put back by the startup check of a later build); after (c), the new file
  whole (the old copy beside it).
- **A save that can't be done** keeps the old file and logs a warning (as
  the old code's messages, and "Save:" lines); no message on screen.
- **Not changed:** the files' contents and formats, when they're saved,
  every other file (`pegasusx.ini` is saved by Qt's QSettings, already
  this way; caches, markers, downloads and one-time moves aren't changed).
- **Tests:** `test_SafeFile` on a throwaway folder: a save; a new file;
  text mode; a save cut before the swap (the old file whole); the rename
  refused (the fallback saves); the fallback cut at each step (old whole,
  new whole, or between its renames both whole copies beside it; never part
  of a file, never empty); a save after a cut one; a folder that refuses new
  files (the old file kept, not written into).
- **Files:** `src/backend/SafeFile.h/.cpp` (new), `src/backend/backend.pro`,
  `src/backend/CMakeLists.txt`, `src/backend/parsers/SettingsFile.cpp`,
  `src/backend/model/internal/settings/Settings.cpp`,
  `src/backend/providers/pegasus_favorites/Favorites.cpp`,
  `src/backend/providers/esde/EsdeProvider.cpp`, `src/backend/Backend.cpp`,
  `src/backend/Paths.cpp`, `src/backend/model/internal/GamepadManagerSDL2.cpp`,
  `tests/backend/safefile/*` (new), `tests/backend/backend.pro`,
  `tests/CMakeLists.txt`.
- **Commit:** "Damaged-file recovery, build 1: safe saves for nine files".

## 2026-11-23

### Prompts: every prompt on the bar's middle line

- **What:** with the A, B, X, Y pictures 30 px tall (2259), a prompt with a
  picture was taller than one with a pill (LB / RB, LT / RT, Start), and the
  bar lined the prompts up by their tops: the words after the pills sat
  about 3 px higher than the others. Each prompt is centred on the bar now.
- **Not changed:** anything else.
- **Files:** `src/frontend/menu/settings/common/RoundPromptBar.qml`.
- **Commit:** "Prompts: every prompt on the bar's middle line".

### Prompts: the A, B, X, Y pictures at the size of the drawn buttons

- **What:** the gamepad layout menu's pictures have a clear margin round the
  button (about a fifth of the picture), so in 2258 they showed smaller
  than the drawn buttons (about 19 px instead of 24) and the letters were
  hard to read. They're given 30 px now: the button itself is 24 px again.
- **Not changed:** words, keys, the bar's place and height, anything else.
- **Files:** `src/frontend/menu/settings/common/RoundPromptBar.qml`.
- **Commit:** "Prompts: the A, B, X, Y pictures at the size of the drawn buttons".

### Prompts: the gamepad layout menu's A, B, X, Y pictures; theme downloader too

- **What:** the round prompt bars show A, B, X and Y with the stock
  pictures of Settings > Change gamepad layout: the files that menu loads
  (`gamepad/GamepadField.qml`: `qrc:/frontend/assets/gamepad/x360/<name>.png`;
  one set, no other layout's pictures exist), `a.png`, `b.png`, `x.png`,
  `y.png`. If a picture can't be loaded, the drawn round button with its
  letter is shown, as before. LB / RB (pills), LT / RT (triggers), Start /
  Select and the drawn d-pad are as they were; the stock LB / RB pictures
  aren't used.
- **Where:** every round prompt bar: Android apps to import (its own copy of
  the bar is now the shared `RoundPromptBar`, same buttons and words),
  Backup & reset, Game directory and its folder picker, Library, every
  Scraper screen, and now the theme downloader (it had the square keys; its
  words, `◂ ▸ pictures` and `LB / RB filter` included, are as they were).
- **Not changed:** any word, key, layout or behavior; setup's own bar and
  RetroAchievements (still the square keys).
- **Files:** `src/frontend/menu/settings/common/RoundPromptBar.qml`,
  `src/frontend/menu/settings/AndroidAppPicker.qml`,
  `src/frontend/menu/settings/ThemeDownloader.qml`.
- **Commit:** "Prompts: the gamepad layout menu's A, B, X, Y pictures; theme downloader too".

### Round button prompts on Game directory, Library and Scraper screens

- **What:** the button prompts of Settings > Game directory (and its folder
  picker), Library (every page, and its RetroAchievements match dialog,
  Needs your check, a game's file picker) and every Scraper screen (the
  Scraper, Account settings, Extra systems for Android, the scraper's match
  choice) are drawn as in Android apps to import: A, B, X, Y round with the
  letter in Xbox colours, LB / RB as bumpers, LT / RT as triggers, Start /
  Select as small pills, and the d-pad drawn (◂ ▸, ▴ ▾, ▾ were characters a
  font may not have, shown as boxes). `RoundPromptBar` now also takes the
  old bar's words ("A edit · X undo · B back"), so each screen keeps its
  text; a message of a screen's still shows as plain text, as before.
- **The folder picker showed two hint lines** (its own, and the screen's
  behind it, eg. "A tick · B back"): the screen's bar is hidden while the
  picker is open (Game directory, Library), and the picker's own line is the
  round bar, same keys as before (A Open, B Up / Close, X Close, LB Last
  folder, RB Drives, Y Quick jumps, ▾ Use this folder).
- **Labels checked against each screen's keys:** Scraper's Extra systems for
  Android, Log and the running page said "◂ ▸ change", which changes
  nothing there: now "A select · LB / RB top / bottom · B back" and "B
  back". "LB / RB top / bottom" added on the long lists (Game directory's
  systems and Add systems, Library's collection and Needs your check,
  Scraper's systems and Extra systems for Android); the keys worked there
  already.
- **Also in setup:** setup's step 1 (Pegasus X folder), step 2 (Add
  systems: the Game directory screen) and step 3 (Import gamelist) use the
  same folder picker, and step 2 the same Game directory screen, so they
  show the round prompts too. The setup screen's own bar isn't changed.
- **Not changed:** any key, layout or behavior; the old `PromptBar` (theme
  downloader, RetroAchievements, setup); the Android apps picker; Backup &
  reset (already round).
- **Tests:** the test environment's screenshots of these screens (one more:
  Extra systems for Android).
- **Files:** `src/frontend/menu/settings/common/RoundPromptBar.qml`,
  `src/frontend/menu/settings/gamedireditor/FilePicker.qml`,
  `src/frontend/menu/settings/GameDirectory.qml`,
  `src/frontend/menu/settings/MetadataEditor.qml`,
  `src/frontend/menu/settings/ScraperScreen.qml`,
  `src/frontend/menu/settings/ScraperChoice.qml`, `tests/testenv/run.sh`.
- **Commit:** "Round button prompts on Game directory, Library and Scraper screens".

### Fix: Backup & reset's highlight jumped when the art size or progress came in

- **What:** on the Back up page, the scraped art's size (measured in the
  background), the tick and the progress were part of the rows, so the
  rows were made again when they changed, and the highlight went back to
  the top: a key pressed just then landed on the wrong row (the test
  environment's run ticked "Include scraped art" instead of pressing "Back
  up now", so no backup was made). They're live values of their rows now;
  the rows only change on what you do.
- **Not changed:** anything else.
- **Files:** `src/frontend/menu/settings/BackupResetScreen.qml`.
- **Commit:** "Fix: Backup & reset's highlight jumped when the art size or progress came in".

### Test fix: test_BackupReset's damaged-file case

- **What:** the test cut its own backup file short and then compared the
  folders with the snapshot taken before the cut, so the changed test file
  itself made it fail. It compares with a snapshot taken after the cut now.
- **Not changed:** the app.
- **Files:** `tests/backend/backup/test_BackupReset.cpp`.
- **Commit:** "Test fix: test_BackupReset's damaged-file case".

### Fix: Backup & reset's build (C++11)

- **What:** two lists in `BackupReset.cpp` were filled with `{ ... }` items
  of structs that have default values, which C++11 (this project's
  standard) can't build from braces: the compile check failed on Linux and
  Windows. They're made explicitly now.
- **Not changed:** what anything does.
- **Files:** `src/backend/BackupReset.cpp`.
- **Commit:** "Fix: Backup & reset's build (C++11)".

### Settings > Backup & reset: back up, restore, run setup again, start over

- **Where:** Settings, Pegasus X section, under "Pegasus X folder...":
  "Backup & reset...". The same list, controls (A, B, LB/RB top/bottom,
  LT/RT 10 rows, touch) and the round Xbox-style prompts of Android apps to
  import (now a shared `RoundPromptBar`; the picker itself isn't changed).
- **Back up:** one file, `PegasusX-backup-<date>-<time>-build<n>.tar`
  (a tar: no 4 GB or 65,535-file limit, unlike a plain zip), saved in
  Download by default or a folder you pick. It holds, from the Pegasus X
  folder: `pegasusx.ini` (passwords, keys and tokens taken out: any key
  named *password*, *token*, *secret*, *apikey*, `key` or `*_key`, so
  `scraper/ssPassword`, `retroachievements/key`, `github/token`; usernames
  stay), `settings.txt`, `game_dirs.txt`, `sdl_controllers.txt`,
  `favorites.txt`, `stats.db`, `pegasusx-hidden.json`,
  `pegasusx-android-kinds.json`, `pegasusx-android-apps.json`,
  `pegasusx-emulators.json`, `pegasusx-rom-folders.txt`,
  `pegasusx-themes/links.json`, and the folders `gamedirectory/`,
  `metadata/` (but not `metadata/library-index.json`, made again),
  `metafiles/`, `imported/`, `theme_settings/`; `downloaded_media/` only
  with "Include scraped art" (off; its size shown). Never: caches, logs,
  `backup/`, `launchbox/`, the theme store cache, `themes/`, the GitHub
  token file, links (not followed). A manifest (date, build, art) comes
  first, a list of every file's size and CRC-32 last. Progress and Stop;
  written as `.part` and renamed when done, so a stopped or failed backup
  leaves no file.
- **Restore:** pick the file; its date, build, art and size are shown;
  "Restore this backup..." asks first (Cancel focused). The whole file is
  checked before anything changes (each header, that every file is one a
  backup may hold, no `..` or absolute path, sizes, every CRC-32): a bad
  file changes nothing. Then the data as it is is saved to
  `backup/before-restore-<date>.tar` (no art), the backup's files replace
  the current ones (art in the backup is added), and the device's logins
  are kept; a login the device doesn't have is named ("Sign in again:
  ScreenScraper, RetroAchievements"). Settings are read again, and the
  library on closing the result.
- **Run setup again:** setup from step 1 in the same session; nothing is
  deleted. Step 1 says "Keep using this folder" when a Pegasus X folder is
  set, and picking the folder in use again just carries on (before, it
  waited forever: the same folder never finished).
- **Start over:** a page with Cancel focused, "Back up first...", and
  "Delete Pegasus X's data..." (its size), every item deleted with its size,
  and what's kept; then two confirms (Cancel focused in both). It deletes
  only these names: in the Pegasus X folder `pegasusx.ini`, `settings.txt`,
  `game_dirs.txt`, `sdl_controllers.txt`, `favorites.txt`, `stats.db`,
  `pegasusx-hidden.json`, `pegasusx-android-kinds.json`,
  `pegasusx-android-apps.json`, `pegasusx-emulators.json`,
  `pegasusx-rom-folders.txt`, `pegasusx-themes/`, `gamedirectory/`,
  `metadata/`, `metafiles/`, `imported/`, `theme_settings/`,
  `downloaded_media/`, `backup/`, `launchbox/`, `esde-lists/`; in app
  storage `pegasusx-wizard`, `pegasusx-root-asked`, `pegasusx-private.ini`
  (GitHub token); in the cache `gameindex-v1.json`, `netcache/`,
  `scraper-pictures/`, `import-conflicts.txt`, `update/`, `androidapps/`,
  `steam/`. Each must be directly in its folder (links resolved); a link is
  deleted, never what it points to; a folder that's a storage root, the
  home folder or `/` is refused. Kept: `themes/`, which Pegasus X folder is
  used (`pegasusx-root.txt`), `lastrun.log`, everything else. Then, in the
  same session, the library is read again and setup opens at step 1, like a
  new install (no Android app picked).
- **Not changed:** the Android apps picker, the scraper, imports, themes,
  every other screen; changing to another Pegasus X folder still closes
  Pegasus X (a folder is fixed at start).
- **Tests:** `test_BackupReset` (throwaway folders: a theme and a ROM folder
  inside the Pegasus X folder, ROMs with ES-DE files and a file outside,
  links pointing out): no secret in a backup, what's left out, art,
  a stopped backup leaves no file, backup -> restore round trip with the
  device's logins kept, sign in again, damaged / cut / not-a-backup /
  foreign-path files change nothing, Start over deletes only its list,
  refuses a storage root, `safe_target`. Test environment: Back up from the
  screen (no planted secret in the file), Run setup again (no file
  changed), Start over through both confirms (ROMs, ES-DE, the theme and an
  outside file unchanged).
- **Files:** `src/backend/BackupReset.h/.cpp` (new),
  `src/backend/model/internal/settings/Settings.h/.cpp`,
  `src/backend/backend.pro`, `src/backend/CMakeLists.txt`,
  `src/frontend/menu/settings/BackupResetScreen.qml` (new),
  `src/frontend/menu/settings/common/RoundPromptBar.qml` (new),
  `src/frontend/menu/settings/SettingsMain.qml`,
  `src/frontend/menu/settings/SettingsScreen.qml`,
  `src/frontend/menu/settings/FirstRunWizard.qml`,
  `src/frontend/menu/settings/RootFolderSetup.qml`, `src/frontend/main.qml`,
  `src/frontend/frontend.qrc`, `tests/backend/backup/*` (new),
  `tests/backend/backend.pro`, `tests/CMakeLists.txt`, `tests/testenv/run.sh`.
- **Commit:** "Settings > Backup & reset: back up, restore, run setup again, start over".

### Test environment: the new-install and older-library cases of Android apps to import

- **What:** the test environment never runs first-time setup, so to Pegasus
  X it's always a new install: build 2251's run found that, and its "older
  library" checks failed for that reason (not the app). The new-install
  case now opens the picker directly (setup to do); the older-library case
  marks setup as done first (`pegasusx-root-asked`), as on a device after
  setup.
- **Not changed:** the app; only `tests/testenv/run.sh`.
- **Files:** `tests/testenv/run.sh`.
- **Commit:** "Test environment: new-install and older-library cases of the app picker".

### Android apps to import: none picked on a new install; round button prompts

- **New installs start with no app picked.** When Pegasus X starts with
  first-time setup still to do (no Pegasus X folder asked yet, or setup in
  progress) and no picks are saved, an empty pick is saved before the first
  scan: every app is unticked, in setup's step 2 ("none yet") and in the
  picker, and no app is imported until you tick it. The library then has no
  Android collection; Library > Options keeps "Android apps to import"
  ("none").
- **Not changed:** a library from an older build (no setup to do, no picks
  saved) still keeps the apps it has as picked, with their sections, at its
  first start with the picker (build 2250's rule). Picks already saved are
  never replaced.
- **The picker's button prompts:** the same bar in the same place, with the
  buttons drawn Xbox-style: A, B, X round with the letter inside, LB / RB as
  bumpers and LT / RT as triggers with their label. Only the picker's bar;
  Settings' shared PromptBar (square keys, every other screen) is as it was.
  The keys are as they were: LB top, RB bottom, LT / RT 10 rows (as Genres),
  A tick, X section, B back.
- **Tests:** test environment: the first start (setup to do) saves no app
  picked; setup from step 2 with apps, the picker opened and closed: still
  none; Library's Options with no Android collection (screenshot); the 2250
  checks (an older library keeps its apps) unchanged.
- **Files:** `src/backend/providers/LibraryRules.h/.cpp`,
  `src/backend/model/internal/settings/Settings.h/.cpp`,
  `src/frontend/menu/settings/AndroidAppPicker.qml`,
  `src/frontend/menu/settings/MetadataEditor.qml`,
  `src/frontend/menu/settings/FirstRunWizard.qml`, `tests/testenv/run.sh`.
- **Commit:** "Android apps to import: none picked on a new install; round button prompts".

### Android apps to import (a picker); a hidden app keeps its section

- **Android apps to import:** a new screen listing every installed app that
  can be opened, with its icon and name, a tick, and its section
  (Application, Emulator or Games). Only the ticked apps are in the library,
  each in its section. Search apps... narrows the list (part of a name or
  package); Select all and Deselect all act on the apps shown (all of them
  without a search). A ticks or unticks, X (or a tap on the section) changes
  the section, B clears the search, then goes back; LB/RB top and bottom,
  LT/RT 10 rows, as in Genres. Touch works on every row. Each change is
  saved at once (`pegasusx-android-apps.json` in the config folder; the
  sections of the ticked apps go into the Android moves file, as a move in
  Library does, so an app update doesn't change them). The library takes it
  when it's read again: on leaving Library, or in setup.
- **Where:** Settings > Library > the Android collection ("Android apps to
  import", under "Android games"), and Library > Options (so it can still be
  reached when no app is picked and there's no Android collection); first-
  time setup, step 2 ("Android apps to import..."), on Android only.
- **Existing libraries:** the first start of this build keeps every app the
  library has now as picked (hidden ones too), with the section it has; no
  app goes. Until that's written (eg. before the first scan), every app is
  imported, as before.
- **New installs:** the first scan imports every app, as before, and keeps
  them as picked; setup's step 2 has the picker to untick what you don't
  want.
- **How it works:** Pegasus' own app import still reads every app into the
  game list cache (so ticking one later needs no rescan); the library rules
  leave out the installed apps (android:<package> entries) that aren't
  ticked. Your other Android entries (a game you added, a ROM launched with
  an app) aren't touched. An app that isn't installed isn't in the picker
  and isn't changed.
- **Fix: a hidden app showed in Games.** Hiding a game takes it out of the
  library, so Library > Android listed the hidden ones from the hidden list,
  which has no section: all of them went under Games. The library rules now
  remember each Android entry's section when they run (before the hidden
  ones are left out), and the hidden list gives it: a hidden app stays in its
  own section (your move first). Hiding and showing again are as before.
- **Not changed:** Hide and Show it again; Move to Games / Apps / Emulators
  (and Back to automatic); Android games' own collection; the scraper; ES-DE
  import; non-Android collections; themes.
- **Tests:** the test environment (`PEGASUSX_TEST_APPS`: apps that can be
  opened, on Linux): a first start keeps the library's apps as picked; the
  picker ticks, unticks, changes a section, searches, Deselect all / Select
  all on the search; the library then has only the picked ones; Library >
  Android shows the hidden emulator under Emulators (screenshots).
- **Files:** `src/backend/providers/LibraryRules.h/.cpp`,
  `src/backend/model/internal/settings/Settings.h/.cpp`,
  `src/backend/platform/AndroidHelpers_testenv.cpp`,
  `src/frontend/menu/settings/AndroidAppPicker.qml` (new),
  `src/frontend/menu/settings/MetadataEditor.qml`,
  `src/frontend/menu/settings/FirstRunWizard.qml`,
  `src/frontend/frontend.qrc`, `tests/testenv/run.sh`.
- **Commit:** "Android apps to import: a picker; a hidden app keeps its section".

### LaunchboxDB: search any system from Needs your check; extra systems for Android

- **Needs your check > Start on a game: search a system.** A list of every
  LaunchboxDB system (from the last Update), the ones already saved with
  their game count, the others with an estimate of what saving them
  costs ("about N MB to save"). A on a system: if its list is saved, its
  closest games for that title (up to 15, each with system, year and
  score); if not, its list is saved first (read from the LaunchboxDB
  download, 1 to 3 minutes; the download first if it isn't there), with
  its progress, then the results. B (or Stop) stops it at any point: the
  read stops between games and nothing is written; B on the results goes
  back to the systems, B on the systems to Needs your check. A on a
  result scrapes the game with it (LaunchboxDB, on the system it was
  picked on). The page's hint line has the new key. A saved system stays
  saved, so a second search on it is instant.
- **Scraper > Account settings > Extra systems for Android.** Every
  LaunchboxDB system with its game count and estimated size, ticked or
  not. Ticked systems are saved with the next Update LaunchboxDB, or now
  with "Save the ticked systems now" (Stop on the same row). Unticking a
  system removes its list, unless one of your collections uses that
  system (it says which). Saved systems are what Android collections are
  compared against (build 2248's tie rule, unchanged: within 5 points
  goes to Needs your check, choices with system and year).
- **Note:** a system saved from Needs your check is also a saved system,
  so it joins the Android comparisons too (and shows as ticked-or-saved
  in Extra systems for Android, where it can be removed).
- **Not changed:** ScreenScraper and its matching; matching for every
  collection that isn't Android (their own system's list first, the
  Switch 2 to Switch fallback); the tie margin; what Update LaunchboxDB
  saves for your collections.
- **Tests:** `test_LaunchBoxDb`: the saved systems list, a search on one
  system (and none on an unsaved one), a pick found on the system it was
  picked on, an extra system joining the Android comparisons and leaving
  them when removed (non-Android collections never see it, the other
  systems stay).
- **Files:** `src/backend/LaunchBoxDb.h/.cpp`, `src/backend/Scraper.h/.cpp`,
  `src/backend/model/internal/settings/Settings.h/.cpp`,
  `src/frontend/menu/settings/MetadataEditor.qml`,
  `src/frontend/menu/settings/ScraperScreen.qml`,
  `tests/backend/launchboxdb/test_LaunchBoxDb.cpp`.
- **Commit:** "LaunchboxDB: search any system from Needs your check; extra systems for Android".

### Fixes: Back from Scraper options, a game's "Nothing saved", Android namesakes

- **Back from Scraper options (a game in Library):** the Scraper opened on
  top of the game stayed loaded and drawn over everything after Back,
  while the keys went to the game's page under it: the screen looked
  frozen, and the presses that followed went on, unseen, to the pages
  under it and out of Library, whose library read on the way out (with its
  loading screen) looked like a restart. Now the Scraper is unloaded when
  Back closes it (just after its close signal, not from inside it), and
  the game's page is in front with its keys. Only the Scraper opened from
  Library; the other screens opened on top are as before.
- **"Nothing saved" after any scrape:** in Library, the check that a
  finished scrape was the one started from that game's page had a stray
  `if (state.saved > 0)` in front of it (a comment line between them), so
  a scrape that saved nothing skipped the check and the game's page said
  "Nothing saved: ..." for any scrape (Complete my library, a collection).
  The stray line is gone.
- **Android collections, a namesake on another platform:** the Android
  platform's sure match is no longer taken by itself: it's compared with
  your other saved platforms' best matches. If one of them is about as
  good (within 5 points), none is guessed: the game goes to Needs your
  check with each one listed with its platform and year (eg. "Need for
  Speed: Most Wanted" on Android, 2012, and on PlayStation 2, 2005), and
  Choose lists them. A clearly better match elsewhere is used; an Android
  match with no namesake elsewhere is used as before. Other collections:
  unchanged (their own platform's sure match first). ScreenScraper isn't
  changed: it's asked about one system per game (Android's, for these),
  so comparing would mean asking it again per other system, against its
  daily quota; not in this change.
- **Tests:** `test_LaunchBoxDb`: a new case (the Android 2012 entry and the
  PlayStation 2 2005 one: none used, both kept with platform and year;
  Switch 2 still takes its own platform's match), and the platform count
  for Android updated (a sixth saved platform in the test data).
- **Files:** `src/frontend/menu/settings/SettingsScreen.qml`,
  `src/frontend/menu/settings/MetadataEditor.qml`,
  `src/backend/LaunchBoxDb.h/.cpp` (`best`),
  `tests/backend/launchboxdb/test_LaunchBoxDb.cpp`.
- **Commit:** "Fixes: Back from Scraper options, a game's Nothing saved, Android namesakes".

### Fix: the scrape progress bar's binding loop

- **What:** the moving bar of the scrape progress panel (shown only when a
  scrape's total isn't known) now runs on the scrape's state alone; its
  own visibility in the condition made Qt log "Binding loop detected for
  property running" (build 2246's test run).
- **Not changed:** what the panel shows; everything else.
- **Files:** `src/frontend/menu/settings/MetadataEditor.qml`.
- **Commit:** "Fix: the scrape progress bar's binding loop".

### Library: a scrape's progress in the preview panel

- **What:** while a scrape runs (any route: a collection, a game, Complete
  my library, Needs your check; LaunchboxDB or ScreenScraper), the preview
  panel on the right of a collection's or a game's page in Library shows
  it instead of the picture: "Scraping", the game being scraped, its
  collection and system, the source it's looked up in (ScreenScraper,
  LaunchboxDB, or libretro thumbnails when neither has the system), a bar
  of the games done and "X of Y" (a moving bar and a running count if the
  total weren't known), and Saved / Not found / Failed so far. When the
  scrape ends (done, stopped, or failed) the panel shows the picture
  again, as before.
- **How:** the scraper's state (what the panel and the other scrape views
  already read) also tells the current game's collection, system and
  source; the source is worked out the way the scraper picks it. Nothing
  in how it scrapes changed.
- **Not changed:** the panel when nothing is scraping; the scrape itself,
  matching, the ScreenScraper list, the Switch 2 / Android fallbacks, the
  genre tools, the keys, touch, saving, the library refresh, themes, the
  Companion app.
- **Tests:** the test environment opens Library on a collection while a
  LaunchBox scrape runs (`13c-library-collection`, `13c-scrape-progress`,
  `13c-scrape-done`).
- **Files:** `src/backend/Scraper.cpp` (`state()`: collection, system,
  source), `src/frontend/menu/settings/MetadataEditor.qml` (the panel),
  `tests/testenv/run.sh`.
- **Commit:** "Library: a scrape's progress in the preview panel".

## 2026-11-22

### LaunchBox: Switch 2 falls back to Switch, Android to your other platforms

- **What:** when a game is matched against LaunchBox's database without
  asking (a scrape, Complete my library, LaunchBox filling in after
  ScreenScraper):
  - **Nintendo Switch 2:** the "Nintendo Switch 2" platform first; with no
    match there at the auto-match threshold, "Nintendo Switch" (a Switch
    game with a Switch 2 upgrade). On both: the Switch 2 one. A name with
    "Nintendo Switch 2 Edition" at the end ("- ...", "– ...", ": ...", or
    "Switch 2 Edition") counts as the name without it, on both sides, so
    "Breath of the Wild" matches its Switch 2 Edition by itself. (Only for
    Switch 2 games: other names are compared as before.)
  - **Android collections (Android, Android Games, Android Apps):** the
    "Android" platform first; else every other platform that's saved (the
    platforms of your collections), the best match used. When two or more
    platforms' best matches are within 5 points of each other, none is
    guessed: the game goes to Library > Needs your check, its line naming
    each one with its platform, and "Use" there becomes "Choose".
  "Choose" (interactive, and Needs your check) lists the matches of the
  same platforms, each with its platform, the system's own first on the
  same score; a match you picked is found on any of them and is used as
  it is. A game that still doesn't match goes to Needs your check, as
  before.
- **Update LaunchboxDB:** with a Switch 2 collection, the "Nintendo Switch"
  platform is saved too, also without a Switch collection. Android Games
  and Android Apps now count as LaunchBox's "Android" platform (before,
  only a collection called Android did), so it's saved for them too.
- **Why the Android fallback only searches the platforms you have:**
  saving every LaunchBox platform (190 platforms, ~190,000 games against
  ~18,600 for 7 now) would make the saved data about 10× bigger (roughly
  300 MB+), Update LaunchboxDB would hold several hundred MB in memory
  while writing it, and searching it all would load most of it; looking a
  platform up in the download only when needed would take tens of seconds
  or more per game. Only the platforms already saved are searched, and
  each is loaded the first time a fallback needs it in a run: no extra
  download, disk or Update time. A recomp whose original console has no
  collection of yours isn't found by itself (Needs your check, Choose).
- **Not changed:** the original Switch and every other collection (their
  own platform only, names compared as before); ScreenScraper and its
  system list; the threshold; saving; library refresh; XBSX; the genre
  tools; the controls.
- **Tests:** `test_LaunchBoxDb` (new): the platforms saved and searched,
  Switch 2 on its own platform first, the fall back to Switch, the Edition
  names (5 spellings, and on the LaunchBox side), Edition left alone for
  the original Switch, no fallback for the Switch, Android first, the
  Android fallback (an alternate name on Nintendo 64), the tie (Nintendo
  64 and Sega 32X: none used, both kept with their platform), a picked id
  found on a fallback platform, Choose's list with platforms.
- **Files:** `src/backend/LaunchBoxDb.h/.cpp` (`saved_platforms_for`,
  `search_platforms`, `best`, `platform_candidates`, Edition names, the
  Android names), `src/backend/Scraper.cpp` (`lbAuto`),
  `tests/backend/launchboxdb/` (new), `tests/backend/backend.pro`,
  `tests/CMakeLists.txt`.
- **Commit:** "LaunchBox: Switch 2 falls back to Switch, Android to your other platforms".

### Scraper: Nintendo Switch 2 is a LaunchBox system

- **What:** `Scraper::system_of()` now gives `switch2` for the Nintendo
  Switch 2 collection (build 2242). It only knew the systems on its
  ScreenScraper list and a few nicknames, so it gave nothing for Switch 2:
  Update LaunchboxDB didn't read the "Nintendo Switch 2" platform from the
  download, and every scrape route that uses `system_of()` had no system
  for its games ("LaunchBox has no platform for the system"). `switch2` is
  accepted as a LaunchBox-only system: LaunchBoxDb's `platform_for()`
  already maps it to "Nintendo Switch 2", and the scraper already skips
  ScreenScraper for a system that isn't on its list ("not a ScreenScraper
  system: LaunchBox and libretro only" in the log).
- **Not changed:** the ScreenScraper list and the other scraper tables (no
  Switch 2 there), the LaunchBox name matching, the original Switch, the
  genre work, themes, the Companion app.
- **Tests:** the test environment's LaunchBox step (with the real
  download) now has a Nintendo Switch 2 collection; a new step scrapes its
  game (Donkey Kong Bananza, a .nup) from LaunchBox, and the summary shows
  the platform's game count in the download, its index, the scrape's log
  and the files saved.
- **Files:** `src/backend/Scraper.cpp`, `tests/testenv/run.sh`.
- **Commit:** "Scraper: Nintendo Switch 2 is a LaunchBox system".

### Nintendo Switch 2 system for .nup files

- **What:** a new built-in system, "Nintendo Switch 2" (`switch2`), for
  `.nup` files (Peanuts Native's packages). It's in Settings > Game
  directory > Add systems like the others, a folder named `switch2` is
  recognized by its name, and it imports, rescans and is watched the same
  way. It has no launch command: none is documented for Peanuts Native, so
  none is made up; set one in Library (the system's emulator, or an
  emulator of yours) once you have one. The original Nintendo Switch is
  unchanged: it still takes .nca .nro .nso .nsp .xci, not .nup.
- **How:** ES-DE's bundled lists stay as ES-DE ships them; the system is in
  a small file of Pegasus X's own in the same format
  (`resources/pegasusx_systems.xml`), read after ES-DE's list (and after
  an ES-DE custom_systems file), so a `switch2` system there would be the
  one used. It's read even when a custom_systems file says loadExclusive.
- **Not changed:** the Switch system, ES-DE's files, the emulator lists,
  the genre work, builds 2234-2241, themes, the Companion app. The
  scrapers aren't told about Switch 2 (ScreenScraper has no id for it here;
  LaunchBox already knew the name).
- **Tests:** the fixture has MyGames/switch2/ (a .nup) and MyGames/switch/
  (a .nsp and a .nup); the summary checks that the .nup is a Nintendo
  Switch 2 game with no launch line, and that Nintendo Switch took only
  the .nsp.
- **Files:** `src/backend/providers/esde/resources/pegasusx_systems.xml`
  (new), `src/backend/providers/esde/esde.qrc`,
  `src/backend/providers/esde/EsdeProvider.cpp` (`load_import_setup`),
  `src/backend/providers/esde/resources/README.md`,
  `tests/testenv/fixture.sh`, `tests/testenv/run.sh`.
- **Commit:** "Nintendo Switch 2 system for .nup files".

### Watched-folder refresh: no library re-read while the theme is in use

- **What:** when the background check of the watched ROM folders (build
  2236) made lists again, the library was read again as soon as the theme
  was in front, a few seconds after the start: the theme was closed, the
  loading splash came back and your place (the Guide too) was lost. Now
  it's only noted ("ROM folders: new or removed games, read when the theme
  is next left and returned to" in the log), and the re-read happens when
  Pegasus X comes back from the background (a game, or the home screen),
  once the theme has its focus again, or when the menu is closed, or at the
  next start (the lists are already written). Pulling down the
  notification shade doesn't count as leaving.
- **Why:** reported on the handheld: a surprise reload while using the
  theme.
- **Not changed:** the background check itself, what it writes, nothing
  at all when nothing changed, Rescan, Reload all games, the genre work.
- **Files:** `src/frontend/main.qml`.
- **Commit:** "Watched-folder refresh: no library re-read while the theme is in use".

### Fix: the test environment's one-game genre

- **What:** the fixture's one-game genre (Action) now comes from ES-DE's
  snes gamelist (A Link to the Past) instead of a second `genre:` line on
  Metroid Prime in the Pegasus metadata file.
- **Why:** build 2239's test run read that second line together with the
  first, as one genre "Shoot'em Up, Action", so the list had other rows than
  the steps expected and the steps that followed changed the wrong genre
  (fixture data only: the four game checks said FAILED). The app's own
  checks in that run passed (the old hidden= entry gone, search, filter
  and sort as logged).
- **Not changed:** the app.
- **Files:** `tests/testenv/fixture.sh`.
- **Commit:** "Fix: the test environment's one-game genre".

### Genres: search, one-game filter and sort instead of hiding

- **What:** Library > Genres no longer hides genres. "Hide genres...", its
  page with the Shown/Hidden switches, the "N hidden" text and the setting
  behind it (`hiddenGenres`/`setHiddenGenres`, `[genres] hidden=` in
  pegasusx.ini) are gone; a `hidden=` entry an earlier build saved is
  removed at the next start (logged), and nothing reads it any more. In
  their place, three rows above the list (only the view: no metadata is
  written, and they start fresh each time Genres is opened):
  - **Search genres...:** Pegasus' keyboard; the list narrows as you type
    (part of a name; letter case, apostrophes and spacing don't matter, and
    any of a genre's spellings counts). Start or Done keeps it, B puts the
    previous search back; an empty search shows the whole list. The row
    shows the search in quotes.
  - **Only genres with 1 game:** On/Off.
  - **Sort:** A to Z (the default, as before) → Most games first → Fewest
    games first → A to Z; the same count stays A to Z.
  The header still counts the whole library ("N genres · M with only one
  game") and adds " · K shown" while a search or the filter narrows it;
  "No genre matches." when nothing is left. A to Z stays the default
  because it's what the list did and what a search reads best with.
- **Why:** hiding wasn't what was wanted; filtering and sorting the list
  was.
- **Not changed:** the counting, a genre's page (spellings, Change this
  genre..., its games), the pick and confirm pages, the keyboard for
  "Type a genre...", Back, the keys (LB/RB top or bottom, LT/RT 10 rows).
  The rows A/tap opens or switches, like the other rows.
- **Tests:** `test_GenreKey` `view_search`, `view_only_ones`, `view_sort`.
  The test environment puts an old `hidden=platform` in pegasusx.ini before
  the first start and checks it's gone; the fixture's Metroid Prime also
  has Action (a one-game genre); new steps search ("shoot", as typed and
  kept), clear it, the 1-game filter and both sorts (screenshots, and a
  log line per view); the Hide genres steps are gone.
- **Files:** `src/frontend/menu/settings/GenresScreen.qml`,
  `src/frontend/menu/settings/GenreKey.js` (`view`),
  `src/backend/model/internal/settings/Settings.h/.cpp`,
  `tests/frontend/genrekey/test_GenreKey.cpp`, `tests/testenv/fixture.sh`,
  `tests/testenv/run.sh`.
- **Commit:** "Genres: search, one-game filter and sort instead of hiding".

### Android's earlier memory warnings are handled

- **What:** Pegasus X now listens to Android's onTrimMemory warnings
  (Android 13 sends them well before the last-ditch onLowMemory, which was
  the only one handled). What it does never unloads the theme:
  - in front, memory getting low (RUNNING_LOW): the QML engine's garbage is
    collected and unused components let go;
  - in front, critical (RUNNING_CRITICAL): the same, plus the window's
    unused graphics (`releaseMemory`, as onLowMemory and going to the
    background already do);
  - in the background list (BACKGROUND, MODERATE, COMPLETE): garbage
    collected and `releaseMemory`, but only while Pegasus X is still away
    when Qt gets to it. Qt doesn't run while Android has Pegasus X in the
    background, so a warning sent then is handled on the return; it's
    skipped then, because letting go at that moment would only slow the
    return (going to the background already released what it could).
  - RUNNING_MODERATE and UI_HIDDEN: nothing more.
  Each level is handled once while Pegasus X is away or until it's in
  front again; every warning is logged with its level.
- **Why:** with only onLowMemory, nothing was let go on Android's earlier
  warnings, and the theme's garbage stayed until Android was out of
  options.
- **Not changed:** onLowMemory, the release when going to the background,
  the theme kept loaded during a game (no rebuild, no splash).
- **Files:** `src/app/platform/android/src/org/pegasus_frontend/android/SystemStatus.java`
  (ComponentCallbacks2, `nativeTrimMemory`), `src/backend/FrontendLayer.h/.cpp`
  (`trimMemory`).
- **Commit:** "Android's earlier memory warnings are handled".

### Device listeners pause while Pegasus X is away

- **What:** while Pegasus X isn't in front (a game running, the screen off,
  the notification shade down), Android's frequent broadcasts aren't
  listened to: battery changes, Wi-Fi on/off and signal, airplane mode,
  volume and headphones, and the once-a-minute tick that read the
  controllers, the clock format and the Bluetooth devices' batteries. The
  30-second battery read stops too. Back in front, they're listened to
  again and everything is read at once (battery, Wi-Fi, sound,
  controllers, clock, Bluetooth batteries), so `api.device` is current
  within half a second, as the status check already restarts then. The
  6-hour update check no longer runs while Pegasus X is away: one that
  falls due then is made when it's back in front.
- **Why:** those broadcasts are delivered to Pegasus X's Java side even
  while a game runs, and each minute's tick read every controller and
  Bluetooth device (reflection, JSON). Qt's own timers already wait while
  Android has Pegasus X in the background (the app doesn't run Qt in the
  background), so the gain there is for the in-between states.
- **Not changed:** what `api.device` reports; Bluetooth connect/disconnect,
  the network, sound devices, controllers being plugged and the thermal
  status are still told as they happen (they're rare); the status check,
  the clock and free space were already paused; the start's update check.
- **Files:** `src/app/platform/android/src/org/pegasus_frontend/android/SystemStatus.java`
  (`pause`, `resume`), `src/backend/model/device/DeviceInfo.h/.cpp`,
  `src/frontend/main.qml`.
- **Commit:** "Device listeners pause while Pegasus X is away".

### Watched ROM folders are checked in the background, after the library is up

- **What:** the check of the watched ROM folders for added or removed games
  no longer runs at start before the library is read (the start waited for
  it, including the subfolder dates of the previous build); it runs in the
  background once the first library read is done. When it made lists
  again, the library is read again (as when leaving Library), but only
  while the theme is in front and Pegasus X active: not under the menu or a
  dialog, and not on a return from a game (no extra splash then). Else it
  waits for the menu to be closed; at the latest, the next start shows
  them (the lists are already written).
- **Safety:** one refresh or Rescan at a time (a lock: the second waits for
  the first, they write the same lists); Rescan and Reload all games ask a
  background refresh to stop after the folder it's on, and so does quitting.
  It starts once per run, and not while another library read is about to
  start. The lists are still written whole (a temporary file, then
  renamed), so a read never sees half a file.
- **Not changed:** what's looked at and written (build 2234's subfolder
  dates included), Rescan, Reload all games (still reads the folders before
  its reload), the test environment's imports.
- **Tests:** the test environment's summary shows each start's "Background
  refresh: N lists made again in M ms" line; the psx/Extra/ check (build
  2234) now relies on it.
- **Files:** `src/backend/providers/esde/EsdeProvider.h/.cpp` (lock,
  `cancel_rom_folder_refresh`), `src/backend/model/internal/settings/Settings.h/.cpp`
  (`startRomFolderRefresh`, `romFoldersRefreshed`), `src/backend/Backend.cpp`,
  `src/frontend/main.qml`, `tests/testenv/run.sh`.
- **Commit:** "Watched ROM folders are checked in the background, after the library is up".

### Game discovery skips the art folders

- **What:** when Pegasus X looks for game files in a system folder (ROM
  folder import, watched-folder refresh, ES-DE import, the game counts on
  the Add systems/Folders pages), the folder's own media/, .media/ and
  skraper/ (any letter case) are no longer walked. Pegasus' own scan of a
  metadata file's folder (a collection with `extensions:`) already left out
  media/; it now also leaves out Media/ and skraper/.
- **Why:** those folders hold art (often thousands of files); walking them
  cost time, and a file in them with one of the system's extensions (a
  .zip, a .png for PICO-8) would have been listed as a game.
- **Only the system folder's own art folders:** a folder called media
  deeper down (switch/Zelda/media) is still read, as before, and so is
  every other folder, also a folder that is one game.
- **Not changed:** art is still found in those folders (that's a separate
  read: the gamelist's paths, ES-DE's media, the media/ kinds); nothing is
  deleted or moved; metadata files that name a file in them still work.
- **Tests:** the fixture puts a .zip in psx/media/ and in psx/skraper/box2d/;
  the summary checks that neither is listed as a game and that Crash
  Bandicoot still has its psx/media/crash.png.
- **Files:** `src/backend/providers/esde/EsdeProvider.cpp` (`is_art_folder`,
  `find_game_groups`, `quick_game_count`),
  `src/backend/providers/pegasus_metadata/PegasusFilter.cpp`,
  `tests/testenv/fixture.sh`, `tests/testenv/run.sh`.
- **Commit:** "Game discovery skips the art folders".

### Watched ROM folders: games added in a subfolder are found

- **What:** when Pegasus X checks whether a watched ROM folder changed
  (at start, and on Reload all games), it now also reads the dates of the
  folder's subfolders, up to 3 levels down (switch/A/B/C), at most 1000
  folders per watched folder; hidden folders and media/, .media/, skraper/
  are left out of that walk (their art dates count as before). Only folder
  dates are read, never the files. A folder changed since its list was made
  is read again, as before.
- **Why:** a game copied into an existing subfolder (switch/Zelda/) changes
  only that subfolder's date, not the watched folder's, so it stayed out
  until a manual Rescan.
- **Limits:** a game more than 3 levels down, or in a tree of more than
  1000 folders (the log says so), still needs a Rescan if its folder is
  past what's read. A Rescan reads everything, as before.
- **Not changed:** what a refresh reads and writes, the forced Rescan, the
  art-folder dates, the watched list's file.
- **Tests:** the test environment's fixture has an empty psx/Extra/; after
  the first start a game is put in it, and the summary checks that the next
  start's refresh lists it (Ape Escape) without a Rescan.
- **Files:** `src/backend/providers/esde/EsdeProvider.cpp` (`folder_changed`),
  `tests/testenv/fixture.sh`, `tests/testenv/run.sh`.
- **Commit:** "Watched ROM folders: games added in a subfolder are found".

### Fix: Genres' result line and the test environment's genre check

- **What:** the line after "Change N games" no longer passes an extra
  argument for one game (Qt logged `QString::arg: Argument missing`), and
  a change to a spelling of the same genre now reads ""Shoot'em Up" is now
  spelled "Shoot'em Up" in 1 more game." (was "...is now "Shoot'em Up"...",
  which read as if nothing changed). The test environment keeps a copy of
  the game directory right after its Library steps (`after-genres/`) and
  checks the genres there.
- **Why:** build 2232's test run: the change was saved (`1 games saved in
  .../snes/metadata.pegasus.txt`, an "edit" backup before it), but the
  check read the files at the end of the run, after the scrape steps had
  written Super Mario World's genre again ("Platform" from LaunchBox,
  overwrite on), so it reported FAILED for that game.
- **Not changed:** what is saved and how; the pages; the other checks.
- **Files:** `src/frontend/menu/settings/GenresScreen.qml`,
  `tests/testenv/run.sh`.
- **Commit:** "Fix: Genres' result line and the test environment's genre check".

### Fix: test_GenreKey didn't compile in build 2231

- **What:** the `replace` and `same` tests held the JS function in a
  `const QJSValue`; `QJSValue::call` isn't const in Qt 5, so the test
  didn't compile and the test environment (which builds the tests too) and
  the compile check stopped at it. The two handles are no longer const.
- **Why:** build 2231's test environment and compile check failed on it
  (Android built: the app itself was fine).
- **Not changed:** the app; the tests' cases.
- **Files:** `tests/frontend/genrekey/test_GenreKey.cpp`.
- **Commit:** "Fix: test_GenreKey didn't compile in build 2231".

### Genres: change a genre in all its games

- **What:** a genre's page in Library > Genres starts with "Change this
  genre in all N games..." (one game: "...in its game..."). It opens a pick
  list: "Type a genre..." (Pegasus' own keyboard, your genres as
  suggestions; Start or Done takes it, B goes back) or any other genre you
  have, with its game count. A on one of the genre's spellings (build 2229)
  goes the same way with that spelling, to use it for the whole genre.
  Then a page shows what will happen before anything is written: "Replace
  "Platform" with "Platformer"" (or "Use the spelling ..."), "2 games
  change · 1 already as it would be · their other genres stay", "Keep as
  is" (selected first), "Change N games", and the games that change with
  their collection. Change writes them and returns to the genre list on the
  new genre, with a line saying what was done ("..." is now "..." in N
  games, or what couldn't be saved). Back on the confirm page returns to
  the pick list (or the genre's page, from a spelling).
- **How it changes a game:** every spelling of the chosen genre (its key)
  is replaced by the new one; the game's other genres stay as they are and
  in their order (Application and Emulator too); the new genre ends up
  once, where it first was (if the game had it already in another
  spelling, that one is kept, unless the change is to a spelling of the
  same genre). Games already as they'd be are left alone (not written).
- **How it's saved:** as Library saves a game's genre: into the
  collection's file in the game directory (the game's block added if it
  has none), never into a folder's own metadata or a gamelist. One write
  per collection, with one backup of the file first (reason "edit", as a
  hand edit; the last 3 are kept) instead of one per game. The loaded
  games show it at once (themes too), as after a game saved in Library; no
  read of the library is added. `save_games_metadata` (used by
  RetroAchievements) takes the backup's name as a new argument, "scrape"
  as before by default.
- **Not changed:** the counting, Hide genres... (build 2230), the metadata
  editor (its save, keyboard, suggestions), the RetroAchievements save
  (same backup name), artwork, search, launch commands, themes.
- **Tests:** `test_GenreKey` `replace` (12 cases: other genres kept in
  order, any spelling, two spellings once, the new one already there before
  or after, one spelling for all, unrelated duplicates and Application
  untouched, trimmed, a game without it, a "/" genre kept whole) and
  `same`. The test environment: `03-genre-pick`, `03-genre-type` ("Platformer"
  typed), `03-genre-confirm`, `03-genre-changed`, then Shoot'em Up's first
  spelling for the genre (`03-genre-spelling-confirm`, `-used`); the summary
  checks each game's genre in the game directory, that psx's own
  gamelist.xml and the Pegasus metadata file are as they were, and counts
  the "edit" backups. The step that opens a game moves down one row.
- **Files:** `src/backend/model/internal/settings/Settings.h/.cpp`
  (`saveGamesGenres`), `src/backend/providers/esde/EsdeProvider.h/.cpp`
  (`save_games_metadata`'s backup name), `src/frontend/menu/settings/GenreKey.js`
  (`replace`, `same`), `src/frontend/menu/settings/GenresScreen.qml`,
  `tests/frontend/genrekey/test_GenreKey.cpp`, `tests/testenv/run.sh`.
- **Commit:** "Genres: change a genre in all its games".

### Genres: hide genres from the list

- **What:** Library > Genres has a "Hide genres..." row under its header
  (its value: "none hidden" or "N hidden"). It opens a page listing every
  genre, each "Shown" or "Hidden" (amber); A or a tap switches it, saved at
  once. A hidden genre (all its spellings: it's kept by its key, as
  counted since build 2228) is left out of the Genres list; the header
  then adds " · N hidden". Back returns to the Hide genres... row.
- **Stored:** `pegasusx.ini` (the Pegasus X folder), `[genres]`, `hidden=`,
  the keys (lower case, apostrophes and spaces as the count makes them).
  Shown again, its key is removed; with none hidden the entry is gone.
- **Affects:** only the Genres list (and its header count). The games keep
  their genres: no metadata file is written. Themes, the metadata editor's
  genre field and its suggestions, the Scraper and anything else that
  reads genres see every genre as before.
- **Not changed:** the counting, the spelling rows (build 2229), opening a
  genre and a game, Back, the keys.
- **Tests:** the test environment, `03-genres-hide...`: Hide genres...,
  Platform hidden (`03-genres-hidden`: the list without it, "1 hidden"),
  then shown again; the summary checks `genres/hidden=platform` after
  hiding and none after showing again (`files/pegasusx-after-hide.ini`).
  The steps that open a genre move down one row (Hide genres... is first).
- **Files:** `src/backend/model/internal/settings/Settings.h/.cpp`
  (`hiddenGenres`, `setHiddenGenres`),
  `src/frontend/menu/settings/GenresScreen.qml`, `tests/testenv/run.sh`.
- **Commit:** "Genres: hide genres from the list".

### Genres: a genre's spellings side by side

- **What:** in Library > Genres, a genre counted from more than one spelling
  ("51 games · 2 spellings") lists its spellings at the top of its page,
  above its games: "2 spellings, counted as one genre here:", then one row
  each, the most used first. A row shows the spelling exactly as written,
  between ‹ ›, with its game count (one game in amber). In every spelling
  after the first, the characters that differ from the first are amber and
  underlined (a different apostrophe, letter case, an extra space shown
  as ·); a space that isn't a plain one (non-breaking, tab, wide) is shown
  as ⍽ or ⇥ in any spelling. Under it, in words: "extra ’ U+2019 · missing '
  U+0027", "extra · U+0020 · missing · U+0020 ×2 · letter case" (the
  first: "the most used"). Each game row then says which spelling it has
  (" · spelling 2"). The spelling rows can be moved to with the d-pad (so
  a long list scrolls through them) and do nothing on A.
- **Why:** "2 spellings" said that the files differ, not how: the only way
  to see it was to open the games one by one.
- **Not changed:** still view-only: no file is written. How genres are
  counted (build 2228's key), the genre list, the log line, opening a game
  and Back. The metadata editor and its keyboard.
- **Tests:** `test_GenreKey`: the character-by-character comparison
  (apostrophe, letter case), the marks (apostrophe, a doubled space, a
  non-breaking space, letter case; plain spaces kept), the text escaped
  (a genre can't make markup), the note in words. The test environment's
  fixture now has two genres of two spellings each (Platform / platform,
  Shoot'em Up / Shoot’em Up, see `fixture.sh`); `03-genre-games` and the
  new `03-genre-spellings` show their pages, and `03-genre-game` opens the
  first game below the spellings.
- **Files:** `src/frontend/menu/settings/GenreKey.js` (`diff`, `markup`,
  `note`), `src/frontend/menu/settings/GenresScreen.qml`,
  `tests/frontend/genrekey/test_GenreKey.cpp`, `tests/testenv/fixture.sh`,
  `tests/testenv/run.sh`.
- **Commit:** "Genres: a genre's spellings side by side".

## 2026-11-21

### Genres: spellings that only look different count as one

- **What:** Library > Genres counts a genre under a matching key: letter
  case ignored, every apostrophe (' ’ ‘ ‛ ʼ ` ´ ′) as ', every run of spaces
  (non-breaking and other wide or thin spaces too) as one space, the ends
  trimmed, and the same spacing around "/". A genre with "/" stays one genre
  ("Beat'em Up / Fantasy" isn't split). A row shows the spelling most of its
  games have (ties: A to Z), and its games are every game with any of its
  spellings. When a row covers more than one spelling, its value says so
  ("51 games · 2 spellings"), since the files still differ. The one-off
  amber and the header use the merged counts. Each merge is logged once per
  read, with every spelling, its game count and its character codes
  (`Genres: "..." counts 2 spellings as one: "..." (50): U+0042 ... | ...`).
- **Why:** a game moved from "Beat'em / Fantasy" (1 game) to "Beat'em Up /
  Fantasy" (50 games) still showed two rows that looked alike (1 and 50
  games). The save reaches the game (`apply_scraped` sets its genre list)
  and Back reads the genres again, so the two rows were two different
  texts: Genres keyed them exactly as written (only trimmed), and the 50
  games' genre and the typed one differ in a character that looks the same
  (the Pegasus X keyboard types a straight '; the log line shows the real
  difference on the device).
- **Not changed:** nothing is rewritten: Genres stays view-only and the files
  keep their spellings. The metadata editor (its save, keyboard and
  suggestions), Back from a game, the LB/RB/LT/RT keys, the folder work,
  themes, the Scraper, the ES-DE import and the collection merge.
- **Tests:** `test_GenreKey` (new, runs `GenreKey.js` in a JS engine): the
  reported case (1 + 50 games: two texts, one row of 51 with 2 spellings),
  each apostrophe, space, "/" spacing and case variant, "/" not split,
  other genres apart, the spelling shown (most games, ties A to Z), the
  spellings count, a game with two spellings counted once, the log's codes.
- **Files:** `src/frontend/menu/settings/GenreKey.js` (new),
  `src/frontend/menu/settings/GenresScreen.qml`, `src/frontend/frontend.qrc`,
  `tests/frontend/` (new), `tests/tests.pro`, `tests/CMakeLists.txt`.
- **Commit:** "Genres: spellings that only look different count as one".

### Genres moves into Library

- **What:** Genres is a row in Library's "Your library · N games" section,
  under Needs your check (Complete my library, Needs your check, Genres),
  and no longer in Settings > Gaming > Scraper. The page is the same: every
  genre with its game count (one-offs in amber), a genre lists its games, a
  game opens on its page in Library, Back returns to the genre's games with
  the counts read again, and Back again to Library's first page on the
  Genres row. Same keys (LB/RB top or bottom, LT/RT 10 rows). Its title
  reads "Library > Genres" (was "Scraper > Genres"). The test environment
  walks through it in `03-library` (`03-genres...`), no longer in
  `04b-scraper-section`.
- **Why:** genres are part of the library, not the scraper.
- **Not changed:** the rest of the Scraper (its section is as in build 2222)
  and of Library, the build 2219 menu scrolling and the build 2224-2226
  folder work. A game opened from Genres is now Library's own game page
  (before, the Scraper opened a second Library on top).
- **Files:** `src/frontend/menu/settings/MetadataEditor.qml`,
  `GenresScreen.qml`, `ScraperScreen.qml`, `ScraperSection.qml`,
  `tests/testenv/run.sh`.
- **Commit:** "Library: Genres moves here from the Scraper".

### Test environment: the Folders steps, fixed

- **What:** `08b-folders` takes the remove screenshots on the SD card's
  folder (one key press too many reopened the picker), and `08c-folder-checks`
  starts from a clean SNES system (the SD card's folders taken out first if a
  step before left them in).
- **Why:** in build 2224's run the folder stayed in after `08b`, so three
  checks failed for that reason only (the add refused as "already listed",
  and the "as it was" comparison counted the SD games).
- **Not changed:** Pegasus X itself; only the test environment's steps (the
  checks run in its build only).
- **Tests:** the test environment's "ROM folders per system".
- **Files:** `tests/testenv/run.sh`, `src/backend/model/internal/settings/Settings.cpp`
  (the test environment's checks).
- **Commit:** "Test environment: Folders steps start clean".

### Test environment: the Folders picker step, fixed

- **What:** `08b-folders` presses LB in the picker again (it opens on the
  drives; LB goes to the last folder browsed, the SD card's ROMs).
- **Why:** without it the picker stayed on the drives, so the add and remove
  screenshots of build 2225's run show the picker, not the Folders view.
- **Not changed:** Pegasus X itself and the checks (`08c-folder-checks`).
- **Tests:** the test environment's `08b-folders` screenshots.
- **Files:** `tests/testenv/run.sh`.
- **Commit:** "Test environment: Folders picker step uses LB".

### Game directory: a system's ROM folders, one at a time

- **What:** a system's menu in Settings > Game directory has "Folders": each of
  its ROM folders with where it is (internal storage, SD card), whether it's
  there ("not found" in amber when not), and how many of the system's games
  come from it (counted from its file, so a missing SD card still shows them).
  "Add a folder..." picks another one with the folder picker (internal or SD
  card), also for systems that have folders already: its games are added to
  the system, and everything there stays (your details, art, emulators,
  launch commands, hidden games and favorites; your own metadata and ES-DE's
  entries aren't rewritten). A folder with other systems' folders in it
  (snes, gba...) adds only this system's one. A folder is refused, with a short
  reason, when it's listed already (any spelling: a trailing slash, /sdcard
  or /storage/self/primary for /storage/emulated/0, letter case on Android),
  inside or around a listed one, another system's (named), or has only other
  systems' folders. A on a folder: "Stop watching it, keep its games" or
  "Remove it and its games"; either way that folder only, that system only,
  and its "# folder: " (and "# own metadata: ") line goes. The main page's
  "ROM folders watched for new games" has one row per folder now (system,
  path), and removing one is that folder only.
- **Why:** the watched folders were grouped by their parent folder, so
  removing one row stopped watching every system's folder under it, and
  "remove games too" took the games under that parent out of every system,
  leaving the systems' "# folder: " lines behind. A system could only get a
  folder picked when it had none.
- **Not changed:** how folders are stored (`pegasusx-rom-folders.txt`, one
  "folder<TAB>system" line per system folder, and the system files' "# folder: "
  lines); game cache schema 3. Rescans and startup never delete games or
  forget a folder that isn't there (an SD card out); they skip it, as before.
  The same file name in two folders is two games (the duplicate log notes
  it); the same path is one game. Untouched libraries load the same.
  game_dirs.txt, migration, the game directory layout, ES-DE import, themes,
  launching and metadata precedence are unchanged.
- **Tests:** `test_GameDirectoryFolders` (new): taking one folder out leaves
  the folder next to it (same parent, same start of the name), a listed
  folder inside it and the other system alone, with no line left, your
  details and launch commands kept; keeping games keeps every entry; an
  unlisted folder changes no file; a missing folder keeps its games counted;
  listed, re-spelled, inside and around folders are refused; the same file
  name in two folders is two games and one path from two files is one game.
  Test environment: `08b-folders` (screenshots: system menu, Folders view,
  picker, added, remove, removed) and `08c-folder-checks` (the add, the
  refusals, a folder with two systems' folders, the SD card out with a rescan,
  stop watching, remove; the summary's "ROM folders per system").
- **Files:** `src/backend/providers/GameDirectory.h/.cpp`,
  `src/backend/providers/esde/EsdeProvider.h/.cpp`,
  `src/backend/model/internal/settings/Settings.h/.cpp`,
  `src/backend/platform/AndroidHelpers_testenv.cpp` (a second test storage),
  `src/frontend/menu/settings/GameDirectory.qml`,
  `tests/backend/providers/gamedirectory/` (new), `tests/backend/providers/providers.pro`,
  `tests/CMakeLists.txt`, `tests/testenv/fixture.sh`, `tests/testenv/run.sh`.
- **Commit:** "Game directory: a system's ROM folders, one at a time".

## 2026-11-20

### Scraper > Genres: every genre and its games

- **What:** the Scraper (Settings > Gaming > Scraper) has a "Genres" row
  after Log. It lists every genre in the library, A to Z, with how many
  games have it; one-offs show "1 game" in amber, and the top line says how
  many genres and how many with only one game. A genre lists its games
  (title, collection); a game opens in Library on that game's page, to fix
  its genre there. Back from the game returns to the genre's games, with
  the counts read again (a game whose genre was changed drops out of the
  list; a genre with no games left goes back to the genre list). Same keys
  as the Scraper's lists: LB/RB top or bottom, LT/RT 10 rows. The genres
  Android uses to sort apps ("Application", "Emulator") aren't listed, as
  in the keyboard's suggestions. The Scraper's title is now "Scraper"
  (was "Library > Scraper"). The test environment walks through Genres
  (`04b-genres...`).
- **Why:** one-off genres (typos, near duplicates) are easy to spot and fix
  one game at a time.
- **Not changed:** nothing is merged or rewritten automatically; genres
  change only in a game's Library page, as before. Library opened from
  Genres is the same Library (its "Scraper options..." brings the Scraper
  to the front; Back returns to the game).
- **Files:** `src/frontend/menu/settings/GenresScreen.qml` (new),
  `ScraperSection.qml`, `ScraperScreen.qml`, `MetadataEditor.qml`
  (`openGameDirect`), `src/frontend/frontend.qrc`, `tests/testenv/run.sh`.
- **Commit:** "Scraper: Genres, every genre with its game count".

### Fix: Library and Scraper open again (build 2221)

- **What:** in build 2221, Settings > Gaming > Library and > Scraper didn't
  open. Their "only the window in front answers" check for the interactive
  pick window used `Connections.enabled`, which QtQuick 2.6 (what these
  files import) doesn't have, so the whole screen failed to load ("Connections.enabled
  is not available in QtQuick 2.6"). The check is now made inside the
  handler instead, with the same result. The test environment now opens
  Settings > Gaming > Scraper too (`04b-scraper-section`), so a screen that
  doesn't load shows there.
- **Why:** the build and the test environment passed, but the test only
  showed it through a warning and missing Library lines.
- **Not changed:** what the Library and the Scraper do.
- **Files:** `src/frontend/menu/settings/MetadataEditor.qml`,
  `src/frontend/menu/settings/ScraperSection.qml`, `tests/testenv/run.sh`.
- **Commit:** "Fix: Library and Scraper load again (QtQuick 2.6)".

### Scraper gets its own row in Settings > Gaming

- **What:** Settings > Gaming now reads Game directory, Library, Scraper,
  RetroAchievements. "Scraper..." opens the scraper's pages (sources,
  content, pictures, accounts, the running scrape) as they were, in a small
  host screen (`ScraperSection.qml`) that also has its own window to pick
  each game's match in interactive mode. The Scraper row inside Library is
  gone. A game's "Scrape this game > Scraper options..." opens this same
  Scraper on top of the game; Back returns to the game.
- **Why:** the scraper is used for the whole library, not one collection,
  and lived three levels down inside Library.
- **Not changed:** the scraper's pages and settings, "Scrape this game" and
  "Scrape this collection..." in Library (with Library's own pick window).
  Only the window in front answers an interactive pick (the Scraper's or
  Library's), so two never open at once. No other settings, themes or the
  build 2219 menu scrolling.
- **Files:** `src/frontend/menu/settings/ScraperSection.qml` (new),
  `SettingsMain.qml`, `SettingsScreen.qml`, `MetadataEditor.qml`,
  `src/frontend/frontend.qrc`.
- **Commit:** "Settings: Scraper gets its own row in Gaming".

### Keyboard: a picked suggestion no longer adds a comma

- **What:** in Developer, Publisher and Genres (comma-separated lists),
  picking a suggestion from the row above the keys puts in just the name;
  the keyboard no longer adds ", " after it. Type a comma (on the letter
  page) and a space yourself when you want another item.
- **Why:** the automatic ", " looked like Space adding a comma: Space itself
  always typed a plain space (the space bar, Y, or a real keyboard), and
  nothing else in the menus changes text while typing. The comma came from
  `sugBar.apply` in `OnScreenKeyboard.qml`, which added ", " after a picked
  name in a comma list to make room for the next one.
- **Not changed:** suggestions themselves, word suggestions in other fields
  (they still add a space after the word), lists of lines (a new line after
  the item), and how lists are saved (split at commas).
- **Files:** `src/frontend/menu/settings/common/OnScreenKeyboard.qml`.
- **Commit:** "Keyboard: a picked suggestion adds no comma".

## 2026-11-19

### Built-in menus keep up with a held D-pad

- **What:** every list in Pegasus X's own menus moves focus at once
  (`highlightMoveDuration: 0`): Settings, Game directory, the Library /
  metadata editor (its rows, art strip, emulator and value chooser, dialog
  buttons), the Scraper pages and their chooser, RetroAchievements, the key
  and gamepad editors, the small value pop-ups (MultivalueBox), the folder
  picker's shortcuts and first-start setup. Lists that kept the current row
  in a band (ApplyRange) still do, now without a slide. On the Scraper's
  running page, the rows that change while scraping (progress, counts, the
  last game's picture, the last games) are read live by the rows themselves
  (`liveRow`), so a progress update no longer rebuilds the whole list; it's
  rebuilt only when Stop turns into Done, the first picture arrives, or a
  game is added to the last games (at most 8).
- **Why:** on Android the D-pad repeat comes from Android itself (Qt's
  gamepad module turns each key-down, repeats included, into a new Up/Down
  press, about 20 a second once it repeats). A 150 ms slide (300 ms in the
  gamepad editor; Qt's default speed where nothing was set) restarted on
  every press, so the list trailed behind focus and kept moving after the
  D-pad was let go. Rebuilding the Scraper's list on each progress update
  made that page jump and slowed every press.
- **Not changed:** the D-pad repeat (Android's delay and rate), touch
  flicking (Qt's own speeds), the option pop-ups (PegasusOptionsDialog), the
  other pages' rows, and anything in themes.
- **Files:** `src/frontend/menu/settings/` `SettingsMain.qml`,
  `GameDirectory.qml`, `MetadataEditor.qml`, `ScraperScreen.qml`,
  `RetroAchievementsScreen.qml`, `KeyEditor.qml`, `GamepadEditor.qml`,
  `FirstRunWizard.qml`, `common/MultivalueBox.qml`,
  `keyeditor/KeyEditorEntry.qml`, `gamedireditor/FilePicker.qml`.
- **Commit:** "Menus: focus moves at once, Scraper progress keeps its list".

## 2026-11-17

### Duplicate game files are noted in the log

- **What:** each time the library is read (a full scan or the game cache),
  game files with the same file name and extension under different paths
  are written to `lastrun.log` as warnings, across all collections and
  sources (Pegasus metadata files, ES-DE imports, ROM folder scans). For each
  name: "Library: duplicate game file `<name>`, <n> copies (only noted,
  nothing was changed):", then one line per copy with its path, its game's
  title, its collections, and where it came from ("a metadata file", "an ES-DE
  import", or "a ROM folder scan or another provider (no metadata entry)"),
  and at the end how many names have copies. Names are compared exactly,
  case included.
- **Why:** the same ROM in two places (eg. an imported copy and a folder
  copy) can show twice or launch the wrong copy; the log shows it before it
  causes trouble.
- **Not changed:** nothing is removed, merged, hidden or moved. The same
  path in two collections is one game (since build 2216), so not a
  duplicate. Apps and other URI entries aren't checked. Imports, migration,
  `gamedirectory/`, launching and the theme are untouched.
- **Tests:** `test_PegasusProvider::duplicate_files` (fixture
  `tests/backend/providers/pegasus/data/dupfiles`): one name under two paths
  (a metadata file and a ROM folder scan) is the only duplicate; the same
  path in two collections, the same name with another extension and two
  URIs aren't; the games and collections are the same after the check.
- **Files:** `src/backend/providers/LibraryRules.h`,
  `src/backend/providers/LibraryRules.cpp`,
  `tests/backend/providers/pegasus/test_PegasusProvider.cpp`,
  `tests/backend/providers/pegasus/data/data.qrc`,
  `tests/backend/providers/pegasus/data/dupfiles/`.
- **Commit:** "Library: note duplicate game files in the log".

### Event scripts run on Android

- **What:** port of original Pegasus' commit 3702598c ("Executes .sh for
  Android, like other platforms", #1195). On Android, the files in a settings
  folder's `scripts/<event>/` folders (`game-start`, `game-end`, `quit`,
  `config-changed`, `settings-changed`, `controls-changed`, ...) are run by
  `/system/bin/sh <file> <args>` through `MainActivity.runScript` (Java
  `ProcessBuilder`, the script's output goes to logcat as `Pegasus/script`).
  Any readable file counts there, since files on Android storage can't be
  marked executable. `lastrun.log` shows "Running `<event>` scripts..." and
  each script, as on desktop.
- **Why:** on Android only executable files were looked for, and shared
  storage has none, so no script ever ran.
- **Not changed:** desktop still runs executable files only, with
  `QProcess::execute`. Where scripts are looked for and when each event fires
  are unchanged. As in original Pegasus, on Android `game-end` only fires
  when a launch fails (a successful launch hands over to the emulator and
  isn't waited for), and the scripts run one after another, waited for.
- **Tests:** `test_ScriptRunner` (new, desktop): an executable `game-start`
  script runs with the game's path, a file that isn't executable doesn't,
  and an event with no folder runs nothing.
- **Files:** `src/backend/ScriptRunner.cpp`,
  `src/backend/platform/AndroidHelpers.h`,
  `src/backend/platform/AndroidHelpers.cpp`,
  `src/app/platform/android/src/org/pegasus_frontend/android/MainActivity.java`,
  `tests/backend/scriptrunner/`, `tests/backend/backend.pro`,
  `tests/CMakeLists.txt`.
- **Commit:** "Android: run event scripts (port of original Pegasus 3702598c)".

## 2026-11-16

### A game listed in two metadata files stays in both collections

- **What:** when a metadata file lists a game file (a ROM) that a block read
  earlier already has (eg. your own file, then a system's file), the game is
  now added to that file's collections too (`add_to_file_collections` in
  `Metadata::apply_game_entry`, file branch only). With no launch command of
  its own, it gets that collection's, as any game in it does. The rest of the
  block works as before: it only fills the game's gaps, or notes an import
  conflict. The game cache's schema goes to 3.
- **Why:** the second block only filled the first game's gaps, so the game
  was left out of the second file's collections. Eg. a ROM in a collection of
  yours (no launch line) and in the SNES file showed only in yours, and a game
  directory written from that library didn't list it in the SNES file.
- **Not changed:** your details and your own launch command still win (the
  second block only fills gaps). Android apps and other URIs are untouched
  (the URI branch stays as it was). Games are still matched by file, never by
  title: the SNES and DS Chrono Trigger stay two games. A library where no ROM
  is listed twice loads as before; with the cache schema at 3, the first start
  after the update does one full scan. The game directory, its migration and
  the same-title dedupe in LibraryRules are unchanged. One edge: a single
  file with two `collection:` headers that lists the same ROM under both now
  puts it in both.
- **Tests:** `test_PegasusProvider::game_in_two_files` (fixture
  `tests/backend/providers/pegasus/data/dupcoll`): one ROM in your file and
  in the SNES file is in both collections with SNES's launch command; your
  own launch command and details stay; the DS Chrono Trigger is a game of its
  own; an Android app in your file and in the import stays only in yours.
- **Files:** `src/backend/providers/pegasus_metadata/PegasusMetadata.cpp`,
  `src/backend/providers/GameDataCache.cpp`,
  `tests/backend/providers/pegasus/test_PegasusProvider.cpp`,
  `tests/backend/providers/pegasus/data/data.qrc`,
  `tests/backend/providers/pegasus/data/dupcoll/`.
- **Commit:** "Metafiles: a game listed in two files stays in both collections".

## 2026-11-15

### "Icon" in Library game info for Android apps

- **What:** in Settings > Library game info (the metadata editor), an
  imported Android app (first file `android:<package>`) has its logo slot
  labelled "Icon" instead of "Logo", also in "Add or replace art...". With no
  logo of yours, the slot shows the app's launcher icon
  (`image://androidicons/<package>`, the same image as `assets.tile`), in the
  row and in the preview. A picture you pick there replaces it and is saved
  as the logo, as logos are saved now. Removing it brings the icon back in
  the slot (X on the row then undoes the removal, as before).
- **Why:** an app's icon is what stands for its logo, so the slot shows it
  rather than nothing.
- **Not changed:** the icon is only shown: it's never written to the
  metadata file or `assets.logo`, so `pegasusx-user-art` lists `logo` only
  for a logo you picked. Every other game keeps "Logo" and its behaviour.
  Asset order, `keep_one_per_kind`, `assets.tile`, the Play Store lookup and
  launching are untouched.
- **Files:** `src/frontend/menu/settings/MetadataEditor.qml` only.
- **Commit:** "Library: show an Android app's icon as its Icon".

### Tell themes which art of an Android app is yours

- **What:** an imported Android app (first file `android:<package>`) gets the
  extra field `pegasusx-user-art`: the kinds of art whose first picture is a
  local file (a `file:` URL), named as in `pegasusx-hidden-art` (`box_front`,
  `logo`, `background`, `screenshot`, ...). Those are the pictures you picked
  in Settings > Library. No field when there's none; other games never get
  it. It's set in `apply_library_rules` (after `keep_one_per_kind` and the
  `box3d` step), which runs after both a GameDataCache restore and a full
  scan. When you save art in Settings > Library (or scrape the app), it's
  set again on the loaded game, also after art you removed is taken off, and
  themes are told (`extraChanged`) without a restart.
- **Why:** the Android import adds the launcher icon
  (`image://androidicons/<package>`) and Play Store web links after your art,
  so a theme could only guess from the URL which picture was yours. Play
  Store images are web links, so they're never listed.
- **Not changed:** asset order, `keep_one_per_kind`, the launcher icon in
  `assets.tile`, the Play Store lookup, launching. The kind names now come
  from one list shared with `remove_listed` (same names, same matching).
- **Files:** `src/backend/model/gaming/Assets.h`,
  `src/backend/model/gaming/Assets.cpp`, `src/backend/providers/LibraryRules.h`,
  `src/backend/providers/LibraryRules.cpp`,
  `src/backend/model/internal/settings/Settings.cpp`.
- **Commit:** "Android apps: mark the art you picked for themes".

### Free memory while a game runs

- **What:** when Pegasus X goes into the background (`applicationStateChanged`
  to `ApplicationHidden` or `ApplicationSuspended`, e.g. a game launched), the
  theme stays loaded as before, but its caches are let go:
  `QQuickWindow::releaseResources()` on the theme's window (the scene graph's
  unused graphics) and `trimComponentCache()` on the QML engine (components
  nothing uses). Nothing extra happens when Pegasus X is back
  (`ApplicationActive`); what's needed is made again as it's drawn. Android's
  low-memory signal (`SystemStatus.java`, `onLowMemory()`) triggers the same
  release. Each release is logged ("Frontend: released cached graphics and
  unused QML components (...)").
- **Why:** with the theme kept loaded during games (instant return), its
  cached graphics stayed in memory too, which leaves less for the emulator and
  makes it likelier that Android stops Pegasus X in the background.
- **Not changed:** the theme isn't torn down or reloaded, and session
  tracking (play time, `Backend::onProcessLaunched`) is untouched.
- **Files:** `src/backend/FrontendLayer.h`, `src/backend/FrontendLayer.cpp`,
  `src/app/platform/android/src/org/pegasus_frontend/android/SystemStatus.java`.
- **Commit:** "Free the theme's caches while a game runs".

### Clear stale settings locks at startup

- **What:** at startup, before the backend is created, any leftover
  `*.ini.lock` and `*.ini.lock.rmlock` files in the Pegasus X settings folder
  (`paths::writableConfigDir()`) are deleted, and each one is logged
  ("Startup: removed a stale settings lock: ..." in `lastrun.log`, and in
  logcat).
- **Why:** on Android, `pegasusx.ini` lives on external storage, where
  `flock()` isn't available (ENOSYS: "setNativeLocks failed: Function not
  implemented"). Qt 5.15 only treats a lock as stale when `flock()` works, and
  `QSettings::sync()` waits for the lock with no time limit. A lock file left
  behind by a crash or a kill could therefore block every later settings save.
  Pegasus X runs as a single instance, so a lock found at startup is always a
  leftover.
- **Files:** `src/app/main.cpp` only. Where settings are stored is unchanged.
- **Commit:** "Startup: clear stale settings locks".
