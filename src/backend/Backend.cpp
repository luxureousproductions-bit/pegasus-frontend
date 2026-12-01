// Pegasus Frontend
// Copyright (C) 2018  Mátyás Mustoha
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


#include "Backend.h"

#include "AppSettings.h"
#include "AudioSpectrum.h"
#include "SafeFile.h"
#include "Log.h"
#include "FrontendLayer.h"
#include "ProcessLauncher.h"
#include "ScriptRunner.h"
#include "Paths.h"
#include "providers/GameDirectory.h"
#include "platform/PowerCommands.h"
#include "types/AppCloseType.h"

// For type registration
#include "model/Api.h"
#include "model/keys/Key.h"
#include "model/gaming/Assets.h"
#include "model/gaming/GameFile.h"
#include "model/internal/Internal.h"
#include "utils/FolderListModel.h"

#ifdef Q_OS_ANDROID
#include "platform/AndroidHelpers.h"
#endif
#include "SortFilterProxyModel/qqmlsortfilterproxymodel.h"
#include "SortFilterProxyModel/filters/filtersqmltypes.h"
#include "SortFilterProxyModel/proxyroles/proxyrolesqmltypes.h"
#include "SortFilterProxyModel/sorters/sortersqmltypes.h"

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QGuiApplication>
#include <QJsonDocument>
#include <QJsonObject>
#include <QQmlEngine>
#include <QFileInfo>
#include <QRegularExpression>
#include <QTimer>
#include "providers/pegasus_playtime/PlaytimeStats.h"
#include "utils/PathTools.h"

#if defined(WITH_SDL_GAMEPAD) || defined(WITH_SDL_POWER)
#include <SDL.h>
#endif

namespace model { class Key; }
namespace model { class Keys; }
class FolderListModel;


namespace {
void print_metainfo()
{
    // Pegasus X: the first line, so a tester's log says which build it came from
    Log::info(model::ApiObject::frontendTitle());
    Log::info(LOGMSG("Running on %1 (%2, %3)").arg(
        QSysInfo::prettyProductName(),
        QSysInfo::currentCpuArchitecture(),
        QGuiApplication::platformName()));
    Log::info(LOGMSG("Qt version %1").arg(qVersion()));
#ifdef Q_OS_ANDROID
    Log::info(LOGMSG("Removable storage wait: %1").arg(android::last_storage_wait()));
    Log::info(LOGMSG("Storage roots: %1").arg(android::storage_paths().join(QStringLiteral(", "))));
    Log::info(LOGMSG("Config dirs: %1").arg(paths::configDirs().join(QStringLiteral(", "))));
#endif
}

void create_config_dirs()
{
    QDir configDir(paths::writableConfigDir());
    if (!configDir.mkpath(QStringLiteral("themes/")))
        Log::warning(LOGMSG("Failed to automatically create the `themes` directory"));
}

void register_api_classes()
{
    // register API classes:
    //   this should come before the ApiObject constructor,
    //   as that may produce language change signals

    constexpr auto API_URI = "Pegasus.Model";
    const QString error_msg = LOGMSG("Sorry, you cannot create this type in QML.");

    qmlRegisterUncreatableType<model::Collection>(API_URI, 0, 7, "Collection", error_msg);
    qmlRegisterUncreatableType<model::Game>(API_URI, 0, 2, "Game", error_msg);
    qmlRegisterUncreatableType<model::Assets>(API_URI, 0, 2, "GameAssets", error_msg);
    qmlRegisterUncreatableType<model::Locales>(API_URI, 0, 11, "Locales", error_msg);
    qmlRegisterUncreatableType<model::Themes>(API_URI, 0, 11, "Themes", error_msg);
    qmlRegisterUncreatableType<model::Providers>(API_URI, 0, 11, "Providers", error_msg);
    qmlRegisterUncreatableType<model::Key>(API_URI, 0, 10, "Key", error_msg);
    qmlRegisterUncreatableType<model::Keys>(API_URI, 0, 10, "Keys", error_msg);
    qmlRegisterUncreatableType<model::GamepadManager>(API_URI, 0, 12, "GamepadManager", error_msg);
    qmlRegisterUncreatableType<model::DeviceInfo>(API_URI, 0, 13, "Device", error_msg);

    // QML utilities
    qmlRegisterType<FolderListModel>("Pegasus.FolderListModel", 1, 0, "FolderListModel");
    // Pegasus X: a music visualizer for themes
    qmlRegisterType<AudioSpectrum>("Pegasus.Audio", 1, 0, "AudioSpectrum");

    // third-party
    qqsfpm::registerSorterTypes();
    qqsfpm::registerFiltersTypes();
    qqsfpm::registerProxyRoleTypes();
    qqsfpm::registerQQmlSortFilterProxyModelTypes();
}

void on_app_close(AppCloseType type)
{
    if (type == AppCloseType::SUSPEND) {
        return platform::power::suspend();
    }
    ScriptRunner::run(ScriptEvent::QUIT);
    switch (type) {
        case AppCloseType::REBOOT:
            ScriptRunner::run(ScriptEvent::REBOOT);
            break;
        case AppCloseType::SHUTDOWN:
            ScriptRunner::run(ScriptEvent::SHUTDOWN);
            break;
        default: break;
    }

    Log::info(LOGMSG("Closing Pegasus, goodbye!"));
    // Pegasus X: the log stays open through the teardown (see main.cpp)

    QCoreApplication::quit();
    switch (type) {
        case AppCloseType::REBOOT:
            platform::power::reboot();
            break;
        case AppCloseType::SHUTDOWN:
            platform::power::shutdown();
            break;
        default: break;
    }
}
} // namespace


namespace backend {

Backend::Backend()
    : Backend(CliArgs {})
{}

Backend::~Backend()
{
    // Pegasus X: each step named in the log, so a hang on the way out shows
    // where (the watchdog in main.cpp ends the process after a few seconds)
    Log::info(LOGMSG("Shutdown: launcher"));
    delete m_launcher;
    Log::info(LOGMSG("Shutdown: frontend"));
    delete m_frontend;
    Log::info(LOGMSG("Shutdown: providers"));
    delete m_providerman;
    Log::info(LOGMSG("Shutdown: settings, scraper, achievements"));
    delete m_api_private;
    Log::info(LOGMSG("Shutdown: library"));
    delete m_api_public;

#if defined(WITH_SDL_GAMEPAD) || defined(WITH_SDL_POWER)
    SDL_Quit();
#endif
}

Backend::Backend(const CliArgs& args)
    : m_args(args)
{
    // Make sure this comes before any file related operations
    AppSettings::general.portable = args.portable;

    Log::init(args.silent);
    print_metainfo();
    create_config_dirs();
    register_api_classes();

    AppSettings::load_providers();
    AppSettings::load_config();

    m_api_public = new model::ApiObject(args);
    m_api_private = new model::Internal(args);
    m_frontend = new FrontendLayer(m_api_public, m_api_private);
    m_launcher = new ProcessLauncher();
    m_providerman = new ProviderManager();

    // the following communication is required because process handling
    // and destroying/rebuilding the frontend stack are asynchronous tasks;
    // see the relevant classes

    // the Api asks the Launcher to start the game
    QObject::connect(m_api_public, &model::ApiObject::launchGameFile,
                     m_launcher, &ProcessLauncher::onLaunchRequested);

    // the Launcher tries to start the game, ask the Frontend
    // to tear down the UI, then report back to the Api
    QObject::connect(m_launcher, &ProcessLauncher::processLaunchOk,
                     m_api_public, &model::ApiObject::onGameLaunchOk);

    QObject::connect(m_api_public, &model::ApiObject::gameFileLaunched,
                     m_providerman, &ProviderManager::onGameLaunched);

    QObject::connect(m_launcher, &ProcessLauncher::processLaunchError,
                     m_api_public, &model::ApiObject::onGameLaunchError);

    QObject::connect(m_launcher, &ProcessLauncher::processLaunchOk,
                     [this](){ onProcessLaunched(); });

    QObject::connect(m_frontend, &FrontendLayer::teardownComplete,
                     m_launcher, &ProcessLauncher::onTeardownComplete);

    // when the game ends, the Launcher wakes up the Api and the Frontend
    QObject::connect(m_launcher, &ProcessLauncher::processFinished,
                     m_api_public, &model::ApiObject::onGameProcessFinished);
    QObject::connect(m_api_public, &model::ApiObject::gameFileFinished,
                     m_providerman, &ProviderManager::onGameFinished);
    // Pegasus X: the game's RetroAchievements progress again, when set so
    QObject::connect(m_api_public, &model::ApiObject::gameFileFinished,
                     [this](model::GameFile* const file){
                         m_api_private->settingsPtr()->raAfterGame(file ? file->parentGame() : nullptr);
                     });

    QObject::connect(m_launcher, &ProcessLauncher::processFinished,
                     [this](){ onProcessFinished(); });
#ifdef Q_OS_ANDROID
    // Pegasus X: back in front after a game: the session ends
    QObject::connect(qApp, &QGuiApplication::applicationStateChanged, [this](Qt::ApplicationState state){
        if (!m_session.open)
            return;
        if (state != Qt::ApplicationActive)
            m_session.left = true;
        else if (m_session.left && QDateTime::currentMSecsSinceEpoch() - m_session.start_ms > 1500)
            sessionEnd(QStringLiteral("Pegasus X in front again"));
    });
    // a game launched while the last one's session is still open (its app
    // never came to the front, or you came back another way): that one ends
    QObject::connect(m_api_public, &model::ApiObject::launchWhileRunning, [this](){
        if (m_session.open)
            sessionEnd(QStringLiteral("another game launched"));
    });
#endif

    // Setting changes
    QObject::connect(m_api_private->settings().localesPtr(), &model::Locales::localeChanged,
                     m_api_public, &model::ApiObject::onLocaleChanged);
    QObject::connect(m_api_private->settings().themesPtr(), &model::Themes::themeChanged,
                     m_api_public, &model::ApiObject::onThemeChanged);
    QObject::connect(m_api_private->settings().keyEditorPtr(), &model::KeyEditor::keysChanged,
                     m_api_public->keysPtr(), &model::Keys::refresh_keys);
    QObject::connect(m_api_private->settingsPtr(), &model::Settings::providerReloadingRequested,
                     [this](){ onScanRequested(true); });
    // Pegasus X: hidden games and the like only need the cached list read again
    QObject::connect(m_api_private->settingsPtr(), &model::Settings::libraryReloadRequested,
                     [this](){ onScanRequested(false); });
    // Pegasus X: Start over deleted the theme settings: the ones held in
    // memory go too, so nothing writes them back before Pegasus X starts again
    QObject::connect(m_api_private->settingsPtr(), &model::Settings::dataWiped,
                     [this](){ m_api_public->memory().forget(); });

    QObject::connect(m_api_public, &model::ApiObject::favoritesChanged,
                     [this](){ onFavoritesChanged(); });

    // Loading progress
    QObject::connect(m_providerman, &ProviderManager::scanStarted,
                     m_api_private->scannerPtr(), &model::ScannerState::onScanStarted);
    QObject::connect(m_providerman, &ProviderManager::scanFinished,
                     m_api_private->scannerPtr(), &model::ScannerState::onScanFinished);
    QObject::connect(m_providerman, &ProviderManager::scanProgressChanged,
                     m_api_private->scannerPtr(), &model::ScannerState::onScanProgressChanged);
    QObject::connect(m_providerman, &ProviderManager::scanFinished,
                     [this](){ onScanFinished(); });
    QObject::connect(m_api_public, &model::ApiObject::gamedataReady,
                     m_api_private->scannerPtr(), &model::ScannerState::onUiReady);

    // partial QML reload
    QObject::connect(&m_api_private->meta(), &model::Meta::qmlClearCacheRequested,
                     m_frontend, &FrontendLayer::clearCache);

    // quit/reboot/shutdown request
    QObject::connect(&m_api_private->system(), &model::System::appCloseRequested, on_app_close);
}

void Backend::start()
{
    m_api_private->settings().postInit();
    sessionRecover();
    onProcessFinished();
    // Pegasus X: while first-start setup is open, the library is read when it
    // asks (its last step, or when it's finished), not now
    if (m_api_private->settings().setupActive()) {
        Log::info(LOGMSG("Setup: open: the library is read when setup asks for it"));
        return;
    }
    onScanRequested(AppSettings::general.scan_on_launch);
}

void Backend::onScanRequested(const bool force_refresh)
{
    // Two scans at once would both work on the same game list, which could
    // freeze or crash (eg. a reload from the settings during the first scan),
    // so the new one waits for the current one to finish
    if (m_providerman->isRunning()) {
        Log::info(LOGMSG("A game scan is already running, the new one will start after it"));
        m_scan_pending = true;
        m_scan_pending_force = m_scan_pending_force || force_refresh;
        return;
    }

    m_api_public->clearGameData();
    m_providerman->run(force_refresh);
}

void Backend::onScanFinished()
{
    std::vector<model::Collection*> colls;
    std::swap(m_providerman->foundCollections(), colls);

    std::vector<model::Game*> games;
    std::swap(m_providerman->foundGames(), games);

    m_api_public->setGameData(std::move(colls), std::move(games));

    // Pegasus X: the game directory was just made from the old layers: read it
    if (providers::gamedir::take_reload_wanted() && !m_scan_pending) {
        m_scan_pending = true;
        m_scan_pending_force = true;
    }
    // Pegasus X: the library is up: the watched ROM folders are checked in
    // the background now, not before the library is read (once; not while
    // another read is about to start, which would read the lists it writes)
    if (!m_scan_pending)
        m_api_private->settings().startRomFolderRefresh();
    if (m_scan_pending) {
        const bool force_refresh = m_scan_pending_force;
        m_scan_pending = false;
        m_scan_pending_force = false;
        m_providerman->waitForFinished();  // the scan thread is just returning
        onScanRequested(force_refresh);
    }
}

void Backend::onFavoritesChanged()
{
    m_providerman->onFavoritesChanged(m_api_public->allGames()->entries());
}

void Backend::onProcessLaunched()
{
#ifdef Q_OS_ANDROID
    // Keep the UI alive while the game runs. Destroying the QML engine
    // frees some memory, but rebuilding it means a full theme reload
    // (loading screen, lost theme state) every time the user comes back.
    // If Android needs the memory it can still stop Pegasus, which then
    // starts fresh as before.
    m_api_private->gamepad().stop();
    // the game counts as finished when Pegasus X is in front again
    // (sessionEnd), not now
    sessionStart();
#else
    m_frontend->teardown();
    m_api_private->gamepad().stop();
#endif
}

void Backend::onProcessFinished()
{
    if (!m_frontend->isLoaded())
        m_frontend->rebuild();
    m_api_private->gamepad().start(m_args);
}

// -- Pegasus X: play sessions on Android ---------------------------------------------
//
// An Android launch returns at once (the emulator is another app), so the
// session runs until Pegasus X's window is in front again. Its length is
// the emulator's time in front according to Android's usage history (with
// Usage access), else the time until the return. The session is kept in a
// file meanwhile: if Android stops Pegasus X while the game runs, the next
// start still records it.

namespace {
QString session_file()
{
    return paths::writableConfigDir() + QStringLiteral("/metadata/playing.json");
}
// the emulator's package from an "am start" command (-n pkg/cls, -p pkg,
// or the first pkg/ cls)
QString package_of(const QString& command)
{
    static const QRegularExpression rx_n(QStringLiteral("(?:^|\\s)-(?:n|p)\\s+\"?([A-Za-z0-9_.]+)"));
    const QRegularExpressionMatch m = rx_n.match(command);
    if (m.hasMatch())
        return m.captured(1);
    static const QRegularExpression rx_any(QStringLiteral("([A-Za-z][A-Za-z0-9_]*(?:\\.[A-Za-z][A-Za-z0-9_]*)+)/"));
    const QRegularExpressionMatch m2 = rx_any.match(command);
    return m2.hasMatch() ? m2.captured(1) : QString();
}
providers::playtime::PlaytimeStats* playtime_provider()
{
    for (const auto& provider : AppSettings::providers()) {
        if (auto* const p = dynamic_cast<providers::playtime::PlaytimeStats*>(provider.get()))
            return p;
    }
    return nullptr;
}
} // namespace

void Backend::sessionStart()
{
#ifdef Q_OS_ANDROID
    const model::GameFile* const file = m_api_public->launchingFile();
    if (!file)
        return;
    m_session.open = true;
    m_session.left = false;
    m_session.start_ms = QDateTime::currentMSecsSinceEpoch();
    m_session.path = file->path();
    m_session.package = file->parentGame() ? package_of(file->parentGame()->launchCmd()) : QString();
    QDir().mkpath(QFileInfo(session_file()).absolutePath());
    // (the safe way, SafeFile.h: a cut save keeps the old file)
    safefile::write(session_file(), QJsonDocument(QJsonObject {
        { QStringLiteral("path"), m_session.path },
        { QStringLiteral("package"), m_session.package },
        { QStringLiteral("start"), static_cast<double>(m_session.start_ms) },
        { QStringLiteral("statsPath"), file->hasUri() ? file->uri() : ::clean_abs_path(file->fileinfo()) },
    }).toJson(QJsonDocument::Compact));
    Log::info(LOGMSG("Play session: `%1` (%2) started").arg(m_session.path, m_session.package.isEmpty() ? QStringLiteral("?") : m_session.package));
    // Quit game (api.device): not while the session is open
    m_api_public->device().setLastGame(m_session.package, m_session.path, true);
    // the game's app never took over (a launch that failed quietly): the
    // session ends, so the controls come back
    const qint64 started = m_session.start_ms;
    QTimer::singleShot(6000, [this, started]{
        if (m_session.open && m_session.start_ms == started && !m_session.left)
            sessionEnd(QStringLiteral("the game didn't come to the front"));
    });
#endif
}

void Backend::sessionEnd(const QString& why)
{
#ifdef Q_OS_ANDROID
    if (!m_session.open)
        return;
    m_session.open = false;
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    qint64 seconds = (now - m_session.start_ms) / 1000;
    QString how = QStringLiteral("until the return");
    if (!m_session.package.isEmpty()) {
        const qint64 in_front = android::foreground_millis(m_session.package, m_session.start_ms, now);
        if (in_front >= 0) {
            seconds = in_front / 1000;
            how = QStringLiteral("in front (usage history)");
        }
    }
    QFile::remove(session_file());
    Log::info(LOGMSG("Play session: `%1` ended (%2): %3 s %4").arg(m_session.path, why).arg(seconds).arg(how));
    providers::playtime::PlaytimeStats::setNextDuration(seconds);
    m_launcher->onTeardownComplete();  // processFinished: the game is finished for everyone
    // Quit game (api.device): offered now, for this session's app (the time
    // is recorded above, once: quitting doesn't touch the session)
    m_api_public->device().setLastGame(m_session.package, m_session.path, false);
#else
    Q_UNUSED(why);
#endif
}

// a session left by a Pegasus X that was stopped while the game ran
void Backend::sessionRecover()
{
#ifdef Q_OS_ANDROID
    QFile f(session_file());
    if (!f.open(QIODevice::ReadOnly))
        return;
    const QJsonObject s = QJsonDocument::fromJson(f.readAll()).object();
    f.close();
    QFile::remove(session_file());
    const qint64 start = static_cast<qint64>(s.value(QStringLiteral("start")).toDouble());
    const QString package = s.value(QStringLiteral("package")).toString();
    const QString stats_path = s.value(QStringLiteral("statsPath")).toString();
    if (start <= 0 || stats_path.isEmpty())
        return;
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    // its time in front, when Android can say; else only the launch counts
    qint64 seconds = 0;
    if (!package.isEmpty()) {
        const qint64 in_front = android::foreground_millis(package, start, now);
        if (in_front >= 0)
            seconds = in_front / 1000;
    }
    Log::info(LOGMSG("Play session: `%1` ended while Pegasus X wasn't running: %2 s recorded").arg(stats_path).arg(seconds));
    if (auto* const playtime = playtime_provider())
        playtime->recordSession(stats_path, QDateTime::fromMSecsSinceEpoch(start, Qt::UTC), seconds);
#endif
}

} // namespace backend
