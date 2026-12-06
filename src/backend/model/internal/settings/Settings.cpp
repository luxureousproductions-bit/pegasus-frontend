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


#include "Settings.h"

#include "AppSettings.h"
#include "BackupReset.h"
#include "SafeFile.h"
#include "Log.h"
#include "Paths.h"
#include "PegasusAssets.h"
#include "model/gaming/Collection.h"
#include "model/gaming/CollectionListModel.h"
#include "model/gaming/Game.h"
#include "model/gaming/GameFile.h"
#include "model/gaming/GameFileListModel.h"
#include "model/gaming/GameListModel.h"
#include "utils/PathTools.h"

#ifdef Q_OS_ANDROID
#include "platform/AndroidHelpers.h"
#endif

// built on every platform
#include "providers/LibraryRules.h"
#include "providers/Overrides.h"
#include "ScraperKeys.h"
#include "LaunchBoxDb.h"
#include "RetroAchievements.h"
#include "Recovery.h"
#include "SetupState.h"
#include "MetadataAliases.h"
#include "providers/GameDirectory.h"
#include "providers/SearchContext.h"
#include "providers/pegasus_metadata/PegasusFilter.h"
#include "providers/pegasus_metadata/PegasusMetadata.h"
#include "Scraper.h"
#include "FolderCopy.h"
#include "SolidArt.h"
#include "EsrbDescriptors.h"
#include "ThemeStore.h"
#include "Updater.h"
#include "CustomRules.h"
#include "model/gaming/Assets.h"
// Android only (ES-DE import, emulators, metadata editing)
#ifdef WITH_COMPAT_ESDE
#include "providers/esde/EsdeProvider.h"
#endif

#include <QCoreApplication>
#include <QCursor>
#include <QElapsedTimer>
#include <numeric>
#include <algorithm>
#include <QLocale>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QUrlQuery>
#include <QDateTime>
#include <QPointer>
#include <QSettings>
#include <QSaveFile>
#include <QFile>
#include <QRegularExpression>
#include <QDir>
#include <QDirIterator>
#include <QThreadPool>
#include <QtConcurrent/QtConcurrent>
#include <QFileInfo>
#include <QGuiApplication>
#include <QSet>
#include <QTextStream>
#include <QProcess>
#include <QTimer>

#ifdef Q_OS_ANDROID
#include <QtAndroid>
#include <QtAndroidExtras/QAndroidIntent>
#include <QtAndroidExtras/QAndroidJniObject>
#endif


namespace {
// Pegasus X: settings of its own features, kept apart from Pegasus' own
QString pegasusx_settings_path()
{
    return paths::writableConfigDir() + QStringLiteral("/pegasusx.ini");
}

void rewrite_gamedircfg(const std::function<void(QTextStream&)>& callback)
{
    const QString config_file_path = paths::writableConfigDir() + QStringLiteral("/game_dirs.txt");

    // Pegasus X: saved the safe way (SafeFile.h): a cut save keeps the old list
    QByteArray bytes;
    {
        QTextStream stream(&bytes, QIODevice::WriteOnly);
        stream.setCodec("UTF-8");
        callback(stream);
        stream.flush();
    }
    if (!safefile::write(config_file_path, bytes, true)) {
        Log::warning(LOGMSG("Failed to save game directory settings to `%1`").arg(config_file_path));
        return;
    }
    Log::info(LOGMSG("Game directory list saved"));
}

// Pegasus X: older builds listed <Pegasus X folder>/metadata/imports as a game
// folder; they're read by themselves now (always, and after your own files)
void drop_imports_game_dirs()
{
    QStringList kept;
    bool dropped = false;
    AppSettings::parse_gamedirs([&](const QString& line){
        if (QDir::cleanPath(line).endsWith(QLatin1String("/metadata/imports")))
            dropped = true;
        else
            kept.append(line);
    });
    if (!dropped)
        return;
    rewrite_gamedircfg([&kept](QTextStream& stream){
        for (const QString& line : kept)
            stream << line << '\n';
    });
    Log::info(LOGMSG("The ES-DE imports are no longer listed as a game folder (they're read by themselves)"));
}

void change_mouse_support(bool enabled)
{
    if (enabled)
        QGuiApplication::restoreOverrideCursor();
    else
        QGuiApplication::setOverrideCursor(QCursor(Qt::BlankCursor));
}

} // namespace


namespace model {
namespace {
// The Emulators screen's background work: one thread, so changes are written
// in the order they were made and a read sees the changes before it
QThreadPool* emulator_pool()
{
    static QThreadPool* pool = [] {
        QThreadPool* p = new QThreadPool;
        p->setMaxThreadCount(1);
        p->setExpiryTimeout(-1);
        return p;
    }();
    return pool;
}
} // namespace

Settings::Settings(QObject* parent)
    : QObject(parent)
    // (a screen opened for testing, or a test scrape: never setup)
    , m_setup_active(!setupstate::session().done && startupScreen().isEmpty() && testScrapeTitle().isEmpty())
{}

QVariantList Settings::recoveryReport() const
{
    QVariantList out;
    for (const recovery::Fixed& f : recovery::last().fixed) {
        out.append(QVariantMap {
            { QStringLiteral("name"), f.name },
            { QStringLiteral("label"), f.label },
            { QStringLiteral("path"), f.path },
            { QStringLiteral("how"), f.how },
            { QStringLiteral("reason"), f.reason },
            { QStringLiteral("moved"), f.moved },
        });
    }
    return out;
}

QString Settings::startupScreen() const
{
    return qApp ? qApp->property("pegasusxOpen").toString() : QString();
}

void Settings::testDump(const QString& text) const
{
    const QString path = qEnvironmentVariable("PEGASUSX_TEST_DUMP");
    if (path.isEmpty())
        return;
    QFile file(path);
    if (file.open(QIODevice::WriteOnly | QIODevice::Truncate | QIODevice::Text))
        file.write(text.toUtf8());
}

// the test environment: edits saved at the start as the metadata editor
// saves them (PEGASUSX_TEST_EDITS: a JSON list of { title, coll, changes }),
// and each game's details written down (PEGASUSX_TEST_DETAILS)
QVariantList Settings::testEdits() const
{
    const QString path = qEnvironmentVariable("PEGASUSX_TEST_EDITS");
    if (path.isEmpty())
        return {};
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return {};
    return QJsonDocument::fromJson(file.readAll()).array().toVariantList();
}

void Settings::testDetails(const QString& suffix, const QString& text) const
{
    const QString path = qEnvironmentVariable("PEGASUSX_TEST_DETAILS");
    if (path.isEmpty())
        return;
    QFile file(path + suffix);
    if (file.open(QIODevice::WriteOnly | QIODevice::Truncate | QIODevice::Text))
        file.write(text.toUtf8());
}

QString Settings::testScrapeTitle() const
{
    return qEnvironmentVariable("PEGASUSX_TEST_SCRAPE");
}

QString Settings::rootDir() const
{
    return paths::writableConfigDir();
}

QString Settings::defaultRootDir() const
{
    return paths::privateConfigDir();
}

bool Settings::rootChosen() const
{
    return !paths::pegasusxRootSetting().isEmpty();
}

QString Settings::rootMissing() const
{
    return paths::pegasusxRootMissing();
}

bool Settings::rootSetupNeeded() const
{
    // (setup's state is one marker now: SetupState.h)
    return !setupstate::session().done;
}

void Settings::setRootSetupAsked()
{
    QFile file(paths::privateConfigDir() + QStringLiteral("/pegasusx-root-asked"));
    if (file.open(QIODevice::WriteOnly))
        file.write("asked\n");
    emit pegasusxSettingsChanged();
}

int Settings::wizardStep() const
{
    return setupstate::step(setupstate::dirs());
}

void Settings::setWizardStep(int step)
{
    if (step <= 0)
        return finishSetup(false);
    setupstate::set_step(setupstate::dirs(), step);
    setupstate::session().step = step;
}

bool Settings::setupActive() const
{
    return m_setup_active;
}

void Settings::finishSetup(bool skipped)
{
    const int at = setupstate::step(setupstate::dirs());
    if (!setupstate::finish(setupstate::dirs()))
        Log::warning(LOGMSG("Setup: couldn't write `%1`").arg(setupstate::done_path(setupstate::dirs())));
    setupstate::session().done = true;
    setupstate::session().found.clear();
    Log::info(LOGMSG("Setup: %1 at step %2: the theme loads").arg(skipped ? QStringLiteral("skipped") : QStringLiteral("finished")).arg(at));
    if (m_setup_active) {
        m_setup_active = false;
        emit setupActiveChanged();
    }
    emit pegasusxSettingsChanged();
}

QString Settings::setupFoundData() const
{
    return setupstate::session().found;
}

void Settings::restartApp()
{
    if (m_restarting)
        return;
    m_restarting = true;
    Log::info(LOGMSG("Pegasus X: closing to start again"));
#if defined(Q_OS_ANDROID)
    // (as it quits, after the theme's settings are written: RestartActivity)
    connect(qApp, &QCoreApplication::aboutToQuit, []{
        QAndroidJniObject::callStaticMethod<void>("org/pegasus_frontend/android/MainActivity", "restartApp", "()V");
    });
#elif defined(PEGASUSX_TESTENV)
    // the test environment starts it again itself
    Log::info(LOGMSG("Pegasus X: (test environment) not started again here"));
#else
    connect(qApp, &QCoreApplication::aboutToQuit, []{
        // the same options, without the screen opened for testing
        QStringList args = QCoreApplication::arguments().mid(1);
        for (int i = args.size() - 1; i >= 0; i--) {
            if (args[i].startsWith(QLatin1String("--pegasusx-open"))) {
                const bool with_value = !args[i].contains(QLatin1Char('=')) && i + 1 < args.size();
                if (with_value)
                    args.removeAt(i + 1);
                args.removeAt(i);
            }
        }
        QProcess::startDetached(QCoreApplication::applicationFilePath(), args);
    });
#endif
    QCoreApplication::quit();
}

namespace {
// a text file with the old folder's paths in it: the new folder's
void rewrite_paths_in(const QString& file_path, const QString& from, const QString& to)
{
    QFile file(file_path);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text))
        return;
    QString text = QString::fromUtf8(file.readAll());
    file.close();
    const QString before = text;
    text.replace(from + QLatin1Char('/'), to + QLatin1Char('/'));
    // the folder itself on a line of its own (game_dirs.txt)
    const QRegularExpression rx_line_end(QStringLiteral("(^|\\n)") + QRegularExpression::escape(from) + QStringLiteral("(\\r?\\n|$)"));
    text.replace(rx_line_end, QStringLiteral("\\1") + to + QStringLiteral("\\2"));
    if (text == before)
        return;
    QSaveFile out(file_path);
    if (out.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        out.write(text.toUtf8());
        out.commit();
    }
}

// after the copy: what in the new folder still points at the old one
void fix_moved_root(const QString& now, const QString& dir, const QString& old_media)
{
    // the game directories (the imports folder is one)
    rewrite_paths_in(dir + QStringLiteral("/game_dirs.txt"), now, dir);
    // the art folder setting
    {
        QSettings ini(dir + QStringLiteral("/pegasusx.ini"), QSettings::IniFormat);
        const QString media = QDir::cleanPath(ini.value(QStringLiteral("data/dir")).toString());
        if (media == now + QStringLiteral("/media") || media == now + QStringLiteral("/downloaded_media")
                || old_media == now + QStringLiteral("/media") || old_media == now + QStringLiteral("/downloaded_media"))
            ini.remove(QStringLiteral("data/dir"));
        else if (media.startsWith(now + QLatin1Char('/')))
            ini.setValue(QStringLiteral("data/dir"), dir + media.mid(now.length()));
    }
#ifdef WITH_COMPAT_ESDE
    // the metadata files' relative paths were written for the old place
    for (const QString& sub : { QStringLiteral("/metadata/overrides"), QStringLiteral("/metadata/imports"), QStringLiteral("/metadata/imports-fill") }) {
        const QDir folder(dir + sub);
        for (const QFileInfo& finfo : folder.entryInfoList({ QStringLiteral("*.metadata.pegasus.txt") }, QDir::Files))
            providers::esde::rebase_override_file(finfo.absoluteFilePath(), now + sub);
    }
#endif
}

// the art folder is no place for the gallery app
void hide_from_gallery(const QString& dir)
{
    QDir().mkpath(dir);
    QFile marker(dir + QStringLiteral("/.nomedia"));
    if (!marker.exists() && marker.open(QIODevice::WriteOnly))
        marker.close();
}
} // namespace

namespace {
// a picked data folder -> where the art goes: its downloaded_media (ES-DE's
// layout), or the folder itself when it is a downloaded_media folder
QString art_dir_of(const QString& picked)
{
    const QString clean = QDir::cleanPath(picked);
    if (QFileInfo(clean).fileName().compare(QLatin1String("downloaded_media"), Qt::CaseInsensitive) == 0)
        return clean;
    return clean + QStringLiteral("/downloaded_media");
}

// a folder of art for one system: it has kind folders in it
bool is_system_art_dir(const QString& dir)
{
    static const QStringList kinds {
        QStringLiteral("covers"), QStringLiteral("3dboxes"), QStringLiteral("backcovers"), QStringLiteral("fanart"),
        QStringLiteral("screenshots"), QStringLiteral("titlescreens"), QStringLiteral("marquees"),
        QStringLiteral("miximages"), QStringLiteral("physicalmedia"), QStringLiteral("videos"), QStringLiteral("manuals"),
    };
    for (const QString& sub : QDir(dir).entryList(QDir::Dirs | QDir::NoDotAndDotDot)) {
        if (kinds.contains(sub.toLower()))
            return true;
    }
    return false;
}

// everything of `from` into `to` (what's there already is kept)
bool move_tree(const QString& from, const QString& to)
{
    if (!QFileInfo::exists(to))
        return QDir().mkpath(QFileInfo(to).absolutePath()) && QDir().rename(from, to);
    QDirIterator it(from, QDir::Files | QDir::Hidden, QDirIterator::Subdirectories);
    while (it.hasNext()) {
        const QString path = it.next();
        const QString target = to + path.mid(from.length());
        QDir().mkpath(QFileInfo(target).absolutePath());
        if (!QFileInfo::exists(target))
            QFile::rename(path, target);
    }
    QDir(from).removeRecursively();
    return true;
}
} // namespace

void Settings::move_media_folder()
{
    // scraped art kept by older builds outside downloaded_media: the Pegasus
    // X folder's media/, or <data folder>/<system>/<kind>
    const QString root = QDir::cleanPath(paths::writableConfigDir());
    QSettings ini(pegasusx_settings_path(), QSettings::IniFormat);
    const QString saved = QDir::cleanPath(ini.value(QStringLiteral("data/dir")).toString());
    const bool picked = !saved.isEmpty() && saved != QLatin1String(".") && saved != root + QStringLiteral("/media");
    if (!picked && !saved.isEmpty())
        ini.remove(QStringLiteral("data/dir"));
    const QString base = picked ? saved : root;
    const QString art = art_dir_of(base);
    if (art == base)
        return;  // a downloaded_media folder was picked: nothing to move

    std::vector<std::pair<QString, QString>> moves;  // from, to
    if (!picked && QFileInfo(root + QStringLiteral("/media")).isDir())
        moves.emplace_back(root + QStringLiteral("/media"), art);
    for (const QFileInfo& finfo : QDir(base).entryInfoList(QDir::Dirs | QDir::NoDotAndDotDot)) {
        const QString name = finfo.fileName().toLower();
        if (name == QLatin1String("downloaded_media") || name == QLatin1String("media") || name == QLatin1String("themes")
                || name == QLatin1String("metadata") || name == QLatin1String("metafiles"))
            continue;
        if (is_system_art_dir(finfo.absoluteFilePath()))
            moves.emplace_back(finfo.absoluteFilePath(), art + QLatin1Char('/') + finfo.fileName());
    }
    if (moves.empty())
        return;
    for (const auto& move : moves) {
        if (!move_tree(move.first, move.second)) {
            Log::warning(LOGMSG("Couldn't move `%1` to `%2`").arg(move.first, move.second));
            continue;
        }
        // the metadata files Pegasus X wrote point at the new place
        for (const QString& sub : { QStringLiteral("/metadata/overrides"), QStringLiteral("/metadata/imports"),
                                    QStringLiteral("/metadata/imports-fill"), QStringLiteral("/metafiles") }) {
            for (const QFileInfo& finfo : QDir(root + sub).entryInfoList({ QStringLiteral("*.metadata.pegasus.txt") }, QDir::Files))
                rewrite_paths_in(finfo.absoluteFilePath(), move.first, move.second);
        }
        Log::info(LOGMSG("Scraped art moved from `%1` to `%2`").arg(move.first, move.second));
    }
    hide_from_gallery(art);
}

QVariantMap Settings::rootDirContents() const
{
    qint64 files = 0, bytes = 0;
    QDirIterator it(paths::writableConfigDir(), QDir::Files | QDir::Hidden, QDirIterator::Subdirectories);
    while (it.hasNext()) {
        it.next();
        files++;
        bytes += it.fileInfo().size();
    }
    return QVariantMap {
        { QStringLiteral("files"), files },
        { QStringLiteral("mb"), static_cast<double>(bytes) / 1048576.0 },
        { QStringLiteral("dir"), paths::writableConfigDir() },
    };
}

QString Settings::setRootDir(const QString& dir_in, bool move_data)
{
    const QString dir = QDir::cleanPath(dir_in);
    const QString now = QDir::cleanPath(paths::writableConfigDir());
    if (dir.isEmpty())
        return tr("Pick a folder first.");
    if (!QFileInfo(dir).isDir() && !QDir().mkpath(dir))
        return tr("Couldn't make the folder %1.").arg(dir);
    if (dir == now) {
        setRootSetupAsked();
        return {};
    }
    if (dir.startsWith(now + QLatin1Char('/')))
        return tr("The folder can't be inside the one used now.");
    {
        QFile probe(dir + QStringLiteral("/.pegasusx-write-test"));
        if (!probe.open(QIODevice::WriteOnly))
            return tr("Pegasus X can't write in %1. Pick a folder on this device's storage.").arg(dir);
        probe.close();
        probe.remove();
    }
    if (move_data) {
        // never over another Pegasus setup's files (upstream Pegasus's folder, say)
        const QDir target(dir);
        if (target.exists(QStringLiteral("settings.txt")) || target.exists(QStringLiteral("game_dirs.txt"))
                || target.exists(QStringLiteral("metadata")) || target.exists(QStringLiteral("pegasusx.ini")))
            return tr("%1 already holds Pegasus data. \"Use it, start fresh\" uses what's there; or pick another folder.").arg(dir);
    }
    const QString old_media = QDir::cleanPath(dataDir());
    // the copy can take a while (the art): off the UI thread
    QtConcurrent::run([this, now, dir, move_data, old_media]{
        QString error;
        if (move_data) {
            // the Pegasus X folder setting itself and the caches stay out
            // (nor setup's step and the private folder's own: they belong there)
            const QStringList skip { QStringLiteral("pegasusx-root.txt"), QStringLiteral("pegasusx-root-asked"),
                                     QStringLiteral(".pegasusx-write-test"), QStringLiteral("pegasusx-wizard"),
                                     QStringLiteral("pegasusx-root.txt.pxgood"),
                                     QStringLiteral("pegasusx-root.txt.pxsave"),
                                     QStringLiteral("pegasusx-root.txt.pxold") };
            // Pegasus X: the progress (what there is first, then as it's copied;
            // to the screen 5 times a second at most, and at the end)
            const folder_copy::Size total = folder_copy::size_of(now, skip);
            const auto tell = [this, total](qint64 bytes, int files, const QString& file, const QString& stage) {
                const QVariantMap p {
                    { QStringLiteral("bytes"), bytes }, { QStringLiteral("totalBytes"), total.bytes },
                    { QStringLiteral("files"), files }, { QStringLiteral("totalFiles"), total.files },
                    { QStringLiteral("file"), file }, { QStringLiteral("stage"), stage },
                };
                QMetaObject::invokeMethod(this, [this, p]{ emit rootDirProgress(p); }, Qt::QueuedConnection);
            };
            tell(0, 0, QString(), QStringLiteral("copying"));
            QElapsedTimer since;
            since.start();
            const int copied = folder_copy::copy(now, dir, skip, error, [&](qint64 bytes, int files, const QString& file) {
                if (since.elapsed() < 200 && files < total.files)
                    return;
                since.restart();
                tell(bytes, files, file, QStringLiteral("copying"));
            });
            if (copied >= 0) {
                tell(total.bytes, copied, QString(), QStringLiteral("paths"));
                Log::info(LOGMSG("Pegasus X folder: %1 files copied from `%2` to `%3`").arg(copied).arg(now, dir));
                fix_moved_root(now, dir, old_media);
            }
        }
        if (error.isEmpty()) {
            hide_from_gallery(dir + QStringLiteral("/downloaded_media"));
            if (!paths::setPegasusxRootSetting(dir))
                error = tr("Couldn't save the folder setting.");
        }
        QMetaObject::invokeMethod(this, [this, error]{
            if (error.isEmpty()) {
                setRootSetupAsked();
                emit pegasusxSettingsChanged();
            }
            emit rootDirChanged(error);
        }, Qt::QueuedConnection);
    });
    return {};
}

void Settings::quitApp()
{
    QCoreApplication::quit();
}

// -- Pegasus X: Backup & reset ------------------------------------------------------

QVariantMap Settings::backupStatus() const
{
    return QVariantMap {
        { QStringLiteral("folder"), backup::default_folder() },
        { QStringLiteral("data"), paths::writableConfigDir() },
        { QStringLiteral("file"), backup::file_name(PEGASUSX_BUILD) },
        { QStringLiteral("busy"), m_backup_busy },
    };
}

void Settings::requestBackupArtSize()
{
    const backup::Places places = backup::Places::current();
    QtConcurrent::run([this, places]{
        const double mb = static_cast<double>(backup::art_bytes(places)) / 1048576.0;
        QMetaObject::invokeMethod(this, [this, mb]{ emit backupArtSize(mb); }, Qt::QueuedConnection);
    });
}

void Settings::startBackup(const QString& folder, bool art)
{
    if (m_backup_busy)
        return;
    m_backup_busy = true;
    m_backup_cancel = false;
    const backup::Places places = backup::Places::current();
    const QString path = QDir::cleanPath(folder) + QLatin1Char('/') + backup::file_name(PEGASUSX_BUILD);
    QtConcurrent::run([this, places, path, art]{
        backup::Progress progress;
        progress.cancel = &m_backup_cancel;
        progress.percent = [this](int percent) {
            QMetaObject::invokeMethod(this, [this, percent]{ emit backupProgress(percent); }, Qt::QueuedConnection);
        };
        const QString error = backup::make(places, path, art, PEGASUSX_BUILD, progress);
        QMetaObject::invokeMethod(this, [this, path, error]{
            m_backup_busy = false;
            emit backupFinished(path, error);
        }, Qt::QueuedConnection);
    });
}

void Settings::cancelBackup()
{
    m_backup_cancel = true;
}

QVariantMap Settings::backupFileInfo(const QString& path) const
{
    const backup::Info info = backup::read_info(path);
    return QVariantMap {
        { QStringLiteral("error"), info.error },
        { QStringLiteral("date"), info.date },
        { QStringLiteral("build"), info.build },
        { QStringLiteral("art"), info.art },
        { QStringLiteral("files"), info.files },
        { QStringLiteral("mb"), static_cast<double>(info.bytes) / 1048576.0 },
    };
}

void Settings::startRestore(const QString& path)
{
    if (m_backup_busy)
        return;
    m_backup_busy = true;
    m_backup_cancel = false;
    const backup::Places places = backup::Places::current();
    QtConcurrent::run([this, places, path]{
        backup::Progress progress;
        progress.cancel = &m_backup_cancel;
        progress.percent = [this](int percent) {
            QMetaObject::invokeMethod(this, [this, percent]{ emit backupProgress(percent); }, Qt::QueuedConnection);
        };
        const backup::RestoreResult result = backup::restore(places, path, PEGASUSX_BUILD, progress);
        QMetaObject::invokeMethod(this, [this, result]{
            m_backup_busy = false;
            if (!result.saved_first.isEmpty()) {
                // the restored settings.txt (theme, language, controls) read in
                AppSettings::load_config();
                // Library > Metadata's merged names as the backup has them (the
                // next library read shows them)
                aliases::reload();
                emit pegasusxSettingsChanged();
                emit libraryRulesChanged();
            }
            emit restoreFinished(QVariantMap {
                { QStringLiteral("error"), result.error },
                { QStringLiteral("savedFirst"), result.saved_first },
                { QStringLiteral("signIn"), result.sign_in },
                { QStringLiteral("changed"), !result.saved_first.isEmpty() },
            });
        }, Qt::QueuedConnection);
    });
}

QVariantMap Settings::startOverPlan() const
{
    const backup::WipePlan plan = backup::wipe_plan(backup::Places::current());
    QVariantList remove;
    qint64 total = 0;
    for (const backup::WipeItem& item : plan.remove) {
        remove.append(QVariantMap {
            { QStringLiteral("path"), item.path },
            { QStringLiteral("what"), item.what },
            { QStringLiteral("mb"), static_cast<double>(item.bytes) / 1048576.0 },
        });
        total += item.bytes;
    }
    return QVariantMap {
        { QStringLiteral("remove"), remove },
        { QStringLiteral("keep"), plan.keep },
        { QStringLiteral("mb"), static_cast<double>(total) / 1048576.0 },
    };
}

void Settings::startOver()
{
    if (m_backup_busy)
        return;
    m_backup_busy = true;
    const backup::Places places = backup::Places::current();
    QtConcurrent::run([this, places]{
        const QString error = backup::wipe(places);
        QMetaObject::invokeMethod(this, [this, error]{
            m_backup_busy = false;
            // a new install from here: setup from step 1, no Android app picked
            setupstate::reopen(setupstate::dirs(), 1);
            setupstate::session().done = false;
            providers::library::start_app_selection_empty();
            // what's still held in memory (the theme's settings, Pegasus X's
            // settings) would be written back: Pegasus X starts again instead
            emit dataWiped();
            Log::info(LOGMSG("Setup: Start over: setup from step 1 at the next start"));
            emit startOverFinished(error);
            QTimer::singleShot(1500, this, [this]{ restartApp(); });
        }, Qt::QueuedConnection);
    });
}

void Settings::runSetupAgain()
{
    // nothing deleted; the theme is closed until setup is finished or skipped
    setupstate::reopen(setupstate::dirs(), 1);
    setupstate::session().done = false;
    Log::info(LOGMSG("Setup: run again from step 1"));
    if (!m_setup_active) {
        m_setup_active = true;
        emit setupActiveChanged();
    }
    emit setupRequested(false);
}

bool Settings::checkUpdatesOnStart() const
{
    const QSettings file(pegasusx_settings_path(), QSettings::IniFormat);
    return file.value(QStringLiteral("updater/checkOnStart"), true).toBool();
}

void Settings::setCheckUpdatesOnStart(bool value)
{
    QSettings file(pegasusx_settings_path(), QSettings::IniFormat);
    file.setValue(QStringLiteral("updater/checkOnStart"), value);
    emit pegasusxSettingsChanged();
}

QObject* Settings::updater()
{
    if (!m_updater)
        m_updater = new Updater(this);
    return m_updater;
}

QObject* Settings::themeStore()
{
    if (!m_theme_store) {
        m_theme_store = new ThemeStore(this);
        m_theme_store->setCurrentDirGetter([this]{ return m_themes.currentQmlDir(); });
        // a theme added, updated or removed: Pegasus' list read again; the
        // one in use updated: built again
        connect(m_theme_store, &ThemeStore::themesChanged, this, [this](const QString& dir, const QString& old_dir){
            const QString now = QDir(m_themes.currentQmlDir()).absolutePath();
            const bool current = QDir(dir).absolutePath() == now;
            // the theme in use was updated into a folder of a new name: it follows
            const bool moved = !old_dir.isEmpty() && QDir(old_dir).absolutePath() == now;
            m_themes.rescan();
            if (moved) {
                const int index = m_themes.indexOfDir(dir);
                if (index >= 0)
                    m_themes.setCurrentIndex(index);
            }
            if (current || moved)
                emit currentThemeUpdated();
        });
    }
    return m_theme_store;
}


#if defined(PEGASUSX_TESTENV) && defined(WITH_COMPAT_ESDE)
namespace { void run_folder_tests(Settings& s); void run_ownmeta_tests(Settings& s); }
#endif

void Settings::postInit()
{
#ifdef WITH_COMPAT_ESDE
    // apps may have been installed or removed while Pegasus X was away
    connect(qGuiApp, &QGuiApplication::applicationStateChanged, this, [](Qt::ApplicationState state){
        if (state == Qt::ApplicationActive)
            providers::esde::invalidate_emulator_setup();
    });
#endif
    // scraped art kept in <Pegasus X folder>/media by older builds: in
    // downloaded_media now (ES-DE's name), the paths to it with it
    move_media_folder();
    // the ES-DE imports are read by themselves now: no longer a game folder
    drop_imports_game_dirs();
#ifdef WITH_COMPAT_ESDE
    // before the library is read: no game in a collection that isn't its own
    providers::esde::split_legacy_edits_file();
    providers::esde::move_edits_to_overrides();
#endif
    change_mouse_support(AppSettings::general.mouse_support);
#if defined(Q_OS_ANDROID) || defined(PEGASUSX_TESTENV)
    // Pegasus X: a new install (first-time setup still to do, before the
    // first scan): Android apps to import starts with no app picked. A
    // library from an older build has no setup to do: its apps are kept as
    // picked when the library is read (LibraryRules, merge_android)
    if (!setupstate::session().done)
        providers::library::start_app_selection_empty();
#endif
    // builds 2230-2238 could leave genres hidden from Library > Genres
    // (pegasusx.ini, genres/hidden): nothing reads it any more; it goes
    {
        QSettings file(pegasusx_settings_path(), QSettings::IniFormat);
        if (file.contains(QStringLiteral("genres/hidden"))) {
            file.remove(QStringLiteral("genres/hidden"));
            Log::info(LOGMSG("Genres: the hidden genres of an older build were removed (no genre is hidden now)"));
        }
    }
#ifdef WITH_COMPAT_ESDE
    // (games added to a ROM folder while Pegasus X was away: looked for in
    // the background once the library is up, startRomFolderRefresh; a
    // background refresh still going stops when Pegasus X quits)
    connect(qApp, &QCoreApplication::aboutToQuit, this, []{ providers::esde::cancel_rom_folder_refresh(); });
#endif
#if defined(PEGASUSX_TESTENV) && defined(WITH_COMPAT_ESDE)
    // the test environment: the imports it asks for, before the library is
    // read (PEGASUSX_TEST_ESDE_IMPORT=1, PEGASUSX_TEST_ROM_FOLDERS=a;b)
    {
        QStringList written;
        if (qEnvironmentVariable("PEGASUSX_TEST_ESDE_IMPORT") == QLatin1String("1")) {
            const auto result = providers::esde::esde_import(providers::esde::esde_default_dir(), {},
                                                             { QStringLiteral("androidapps") }, {});
            Log::info(LOGMSG("Test: ES-DE import: %1 systems, %2 games, error `%3`")
                .arg(result.systems).arg(result.games).arg(result.error));
            written += result.folders;
        }
        for (const QString& folder : qEnvironmentVariable("PEGASUSX_TEST_ROM_FOLDERS").split(QLatin1Char(';'), Qt::SkipEmptyParts)) {
            const auto found = providers::esde::rom_folder_systems(folder);
            QStringList names;
            for (const auto& sys : found)
                names.append(sys.name + QLatin1Char('=') + QString::number(sys.games));
            Log::info(LOGMSG("Test: ROM folder `%1`: systems %2").arg(folder, names.join(QStringLiteral(", "))));
            const auto result = providers::esde::rom_folder_import(folder, {});
            Log::info(LOGMSG("Test: ROM folder import: %1 systems, %2 games, error `%3`")
                .arg(result.systems).arg(result.games).arg(result.error));
            written += result.folders;
        }
        // Settings > Game directory > a system > Folders (PEGASUSX_TEST_FOLDERS)
        run_folder_tests(*this);
        // a ROM folder's own metadata file (PEGASUSX_TEST_OWNMETA)
        run_ownmeta_tests(*this);
    }
#endif

    m_themes.postInit();
}

void Settings::startRomFolderRefresh()
{
#ifdef WITH_COMPAT_ESDE
    if (m_rom_refresh_started)
        return;
    // not while setup is open (the library read when it's done starts it)
    if (m_setup_active)
        return;
    m_rom_refresh_started = true;
    QtConcurrent::run([this]{
        QElapsedTimer timer;
        timer.start();
        const int n = providers::esde::refresh_rom_folders(false, true);
        Log::info(QStringLiteral("ROM folders"), LOGMSG("Background refresh: %1 lists made again in %2 ms").arg(n).arg(timer.elapsed()));
        QMetaObject::invokeMethod(this, [this, n]{ emit romFoldersRefreshed(n); }, Qt::QueuedConnection);
    });
#endif
}

void Settings::setFullscreen(bool new_val)
{
    if (new_val == AppSettings::general.fullscreen)
        return;

    AppSettings::general.fullscreen = new_val;
    AppSettings::save_config();

    emit fullscreenChanged();
}

void Settings::setMouseSupport(bool new_val)
{
    if (new_val == AppSettings::general.mouse_support)
        return;

    AppSettings::general.mouse_support = new_val;
    AppSettings::save_config();

    change_mouse_support(AppSettings::general.mouse_support);

    emit mouseSupportChanged();
}

void Settings::setVerifyFiles(bool new_val)
{
    if (new_val == AppSettings::general.verify_files)
        return;

    AppSettings::general.verify_files = new_val;
    AppSettings::save_config();

    emit verifyFilesChanged();
}

void Settings::setScanOnLaunch(bool new_val)
{
    if (new_val == AppSettings::general.scan_on_launch)
        return;

    AppSettings::general.scan_on_launch = new_val;
    AppSettings::save_config();

    emit scanOnLaunchChanged();
}

void Settings::setShowMissingGames(bool new_val)
{
    if (new_val == AppSettings::general.show_missing_games)
        return;

    AppSettings::general.show_missing_games = new_val;
    AppSettings::save_config();

    emit showMissingGamesChanged();
}

QStringList Settings::gameDirs() const
{
    QSet<QString> dirset;
    AppSettings::parse_gamedirs([&dirset](const QString& line){
        dirset.insert(::pretty_path(line));
    });

    QStringList dirlist;
    for (const QString& dir : qAsConst(dirset))
        dirlist.append(dir);

    dirlist.sort();
    return dirlist;
}


bool Settings::esdeImportSupported() const
{
#ifdef WITH_COMPAT_ESDE
    return true;
#else
    return false;
#endif
}

QString Settings::esdeImportDir() const
{
    const QSettings file(pegasusx_settings_path(), QSettings::IniFormat);
    const QString saved = file.value(QStringLiteral("esdeImport/dir")).toString();
#ifdef WITH_COMPAT_ESDE
    if (saved.isEmpty() || !QFileInfo(saved).isDir())
        return providers::esde::esde_default_dir();
#endif
    return saved;
}

void Settings::setEsdeImportDir(const QString& dir)
{
    QSettings file(pegasusx_settings_path(), QSettings::IniFormat);
    file.setValue(QStringLiteral("esdeImport/dir"), dir.isEmpty() ? QString() : ::pretty_path(dir));
    emit esdeImportDirChanged();
}

QVariantList Settings::esdeImportSystems() const
{
    QVariantList out;
#ifdef WITH_COMPAT_ESDE
    for (const auto& sys : providers::esde::esde_import_systems(esdeImportDir())) {
        out.append(QVariantMap {
            { QStringLiteral("name"), sys.name },
            { QStringLiteral("fullname"), sys.fullname },
            { QStringLiteral("shortName"), sys.short_name },
            { QStringLiteral("games"), sys.games },
            { QStringLiteral("hasGamelist"), sys.has_gamelist },
            { QStringLiteral("hasMedia"), sys.has_media },
            { QStringLiteral("folders"), sys.folders },
            { QStringLiteral("importedFiles"), sys.imported_files },
        });
    }
#endif
    return out;
}

QString Settings::esdeImportUse() const
{
    return providers::overrides::import_fill_mode();
}

void Settings::setEsdeImportUse(const QString& mode)
{
    providers::overrides::set_import_fill_mode(mode);
    emit esdeImportDirChanged();
}

bool Settings::esdeAppsAsAndroid() const
{
    const QSettings file(pegasusx_settings_path(), QSettings::IniFormat);
    return file.value(QStringLiteral("esdeImport/appsAsAndroid"), true).toBool();
}

void Settings::setEsdeAppsAsAndroid(bool value)
{
    QSettings file(pegasusx_settings_path(), QSettings::IniFormat);
    file.setValue(QStringLiteral("esdeImport/appsAsAndroid"), value);
    emit esdeImportDirChanged();
}

bool Settings::esdeGamesAsAndroid() const
{
    const QSettings file(pegasusx_settings_path(), QSettings::IniFormat);
    return file.value(QStringLiteral("esdeImport/gamesAsAndroid"), true).toBool();
}

void Settings::setEsdeGamesAsAndroid(bool value)
{
    QSettings file(pegasusx_settings_path(), QSettings::IniFormat);
    file.setValue(QStringLiteral("esdeImport/gamesAsAndroid"), value);
    emit esdeImportDirChanged();
}

QVariantList Settings::emulatorCollections() const
{
    QVariantList out;
#ifdef WITH_COMPAT_ESDE
    for (const auto& coll : providers::esde::emulator_collections()) {
        // Android entries open their own apps: they're set in Settings > Library
        if (coll.is_android)
            continue;
        QVariantList options;
        for (const auto& option : coll.options) {
            options.append(QVariantMap {
                { QStringLiteral("label"), option.label },
                { QStringLiteral("command"), option.command },
                { QStringLiteral("installed"), option.installed },
                { QStringLiteral("retroarch"), option.retroarch },
                { QStringLiteral("recommended"), option.recommended },
            });
        }
        out.append(QVariantMap {
            { QStringLiteral("name"), coll.name },
            { QStringLiteral("shortName"), coll.short_name },
            { QStringLiteral("system"), coll.system },
            { QStringLiteral("systemName"), coll.system_fullname },
            { QStringLiteral("command"), coll.command },
            { QStringLiteral("currentLabel"), coll.current_label },
            { QStringLiteral("currentInstalled"), coll.current_installed },
            { QStringLiteral("missingApp"), coll.missing_app },
            { QStringLiteral("files"), coll.files },
            { QStringLiteral("gameOverrides"), coll.game_overrides },
            { QStringLiteral("isAndroid"), coll.is_android },
            { QStringLiteral("options"), options },
        });
    }
#endif
    return out;
}

void Settings::requestEmulatorCollections()
{
    QtConcurrent::run(emulator_pool(), [this]{
        const QVariantList list = emulatorCollections();
        QMetaObject::invokeMethod(this, [this, list]{
            m_emu_cache = list;
            emit emulatorCollectionsReady(list);
        }, Qt::QueuedConnection);
    });
}

namespace {
// the Game / Application / Emulator tag Settings > Library gave an Android entry
QString android_kind_tag(const model::Game& game)
{
    for (const QString& tag : game.tagListConst()) {
        if (tag == QLatin1String("Game") || tag == QLatin1String("Application") || tag == QLatin1String("Emulator"))
            return tag;
    }
    return {};
}
} // namespace

QVariantList Settings::collectionGames(QObject* collections, const QString& collection_name) const
{
    QVariantList out;
    // CollectionListModel has no Q_OBJECT of its own: use the generic list
    const auto* const list = qobject_cast<model::ObjectListModel*>(collections);
    if (!list)
        return out;
    for (int i = 0; i < list->count(); i++) {
        auto* const coll = qobject_cast<model::Collection*>(list->get(i));
        if (!coll || coll->name() != collection_name)
            continue;
        const std::vector<model::Game*>& games = coll->gameList()->entries();
        out.reserve(out.size() + static_cast<int>(games.size()));
        for (model::Game* const game : games) {
            const std::vector<model::GameFile*>& files = game->filesModel()->entries();
            if (files.empty())
                continue;
            out.append(QVariantMap {
                { QStringLiteral("title"), game->title() },
                { QStringLiteral("path"), files.front()->path() },
                { QStringLiteral("key"), providers::library::game_key(*game) },
                { QStringLiteral("source"), providers::library::source_of(*game) },
                { QStringLiteral("kind"), android_kind_tag(*game) },
                { QStringLiteral("package"), providers::library::game_key(*game).startsWith(QLatin1String("android:"))
                    ? providers::library::game_key(*game).mid(8) : QString() },
                { QStringLiteral("obj"), QVariant::fromValue(static_cast<QObject*>(game)) },
            });
        }
    }
    return out;
}

void Settings::requestCollectionDetails(const QString& collection_name, bool android)
{
    const QVariantList cached_apps = m_android_apps_cache;
    QtConcurrent::run(emulator_pool(), [this, collection_name, android, cached_apps]{
        QVariantMap details;
        details.insert(QStringLiteral("gameCommands"), gameEmulators(collection_name));
        if (android) {
            details.insert(QStringLiteral("gameApps"), androidGameApps(collection_name));
            details.insert(QStringLiteral("apps"), cached_apps.isEmpty() ? androidApps() : cached_apps);
        }
        QVariantMap original { { QStringLiteral("known"), false }, { QStringLiteral("command"), QString() } };
        QVariantMap game_originals;
#ifdef WITH_COMPAT_ESDE
        const providers::esde::OriginalLaunches originals = providers::esde::original_launches(collection_name);
        original.insert(QStringLiteral("known"), originals.collection_known);
        original.insert(QStringLiteral("command"), originals.collection_command);
        for (const auto& game : originals.games)
            game_originals.insert(game.path, game.command);
#endif
        details.insert(QStringLiteral("original"), original);
        details.insert(QStringLiteral("gameOriginals"), game_originals);

        QMetaObject::invokeMethod(this, [this, collection_name, details]{
            if (details.contains(QStringLiteral("apps")))
                m_android_apps_cache = details.value(QStringLiteral("apps")).toList();
            emit collectionDetailsReady(collection_name, details);
        }, Qt::QueuedConnection);
    });
}

void Settings::saveEmulator(const QString& collection_name, const QString& game_path,
                            const QString& game_title, const QString& command)
{
    QtConcurrent::run(emulator_pool(), [this, collection_name, game_path, game_title, command]{
        const QString error = game_path.isEmpty()
            ? setCollectionEmulator(collection_name, command)
            : setGameEmulator(collection_name, game_path, game_title, command);
        QMetaObject::invokeMethod(this, [this, collection_name, game_path, error]{
            emit emulatorSaved(collection_name, game_path, error);
        }, Qt::QueuedConnection);
    });
}

void Settings::requestAndroidGames(const QString& action, const QString& collection_name)
{
    QtConcurrent::run(emulator_pool(), [this, action, collection_name]{
        const int count = action == QLatin1String("add")
            ? addAndroidGames(collection_name)
            : matchAndroidGames(collection_name);
        QMetaObject::invokeMethod(this, [this, action, collection_name, count]{
#ifdef WITH_COMPAT_ESDE
            // the added games are in Pegasus X's imports folder, a game directory
#endif
            emit androidGamesDone(action, collection_name, count);
        }, Qt::QueuedConnection);
    });
}

void Settings::setLiveLaunchCommands(const QVariantList& games, const QString& command)
{
    for (const QVariant& game : games)
        setLiveLaunchCommand(game.value<QObject*>(), command);
}

void Settings::requestEsdeImportSystems()
{
    QtConcurrent::run([this]{
        const QVariantList list = esdeImportSystems();
        emit esdeImportSystemsReady(list);
    });
}

void Settings::setLiveLaunchCommand(QObject* game, const QString& command)
{
    auto* const game_ptr = qobject_cast<model::Game*>(game);
    if (game_ptr)
        game_ptr->setLaunchCmd(command);
}

namespace {
// ES-DE's Android configuration, from its repository
const QString ESDE_LISTS_URL = QStringLiteral(
    "https://gitlab.com/es-de/emulationstation-de/-/raw/master/resources/systems/android/");

QString esde_lists_dir()
{
    return paths::writableConfigDir() + QStringLiteral("/esde-lists");
}
} // namespace

QVariantList Settings::androidApps() const
{
    QVariantList out;
#ifdef WITH_COMPAT_ESDE
    for (const auto& app : providers::esde::android_apps()) {
        out.append(QVariantMap {
            { QStringLiteral("label"), app.label },
            { QStringLiteral("package"), app.package },
            { QStringLiteral("component"), app.component },
            { QStringLiteral("game"), app.game },
        });
    }
#endif
    return out;
}

QVariantMap Settings::androidGameApps(const QString& collection_name) const
{
    QVariantMap out;
#ifdef WITH_COMPAT_ESDE
    for (const auto& entry : providers::esde::android_game_apps(collection_name))
        out.insert(entry.first, entry.second);
#else
    Q_UNUSED(collection_name);
#endif
    return out;
}

QVariantMap Settings::gameLaunchInfo(QObject* game_obj) const
{
    const auto* const game = qobject_cast<model::Game*>(game_obj);
    if (!game)
        return {};
    const QString command = game->launchCmd();
    // the app it opens: "-n <package>/<activity>", else the entry is the app
    static const QRegularExpression rx_component(QStringLiteral("-n\\s+([\\w.]+)/"));
    QString package;
    const QRegularExpressionMatch match = rx_component.match(command);
    if (match.hasMatch())
        package = match.captured(1);
    else {
        const QString key = providers::library::game_key(*game);
        if (key.startsWith(QLatin1String("android:")))
            package = key.mid(8);
    }
    return QVariantMap {
        { QStringLiteral("command"), command },
        { QStringLiteral("package"), package },
    };
}

QString Settings::androidAppCommand(const QString& component) const
{
#ifdef WITH_COMPAT_ESDE
    return providers::esde::android_app_command(component);
#else
    Q_UNUSED(component);
    return {};
#endif
}

int Settings::matchAndroidGames(const QString& collection_name)
{
#ifdef WITH_COMPAT_ESDE
    return providers::esde::match_android_games(collection_name);
#else
    Q_UNUSED(collection_name);
    return 0;
#endif
}

int Settings::addAndroidGames(const QString& collection_name)
{
#ifdef WITH_COMPAT_ESDE
    return providers::esde::add_android_games(collection_name);
#else
    Q_UNUSED(collection_name);
    return 0;
#endif
}

QString Settings::emulatorListInfo() const
{
    const QFileInfo finfo(esde_lists_dir() + QStringLiteral("/es_systems.xml"));
    if (!finfo.exists())
        return tr("Built into this version of Pegasus X");
    return tr("Downloaded %1").arg(QLocale().toString(finfo.lastModified().date(), QLocale::ShortFormat));
}

void Settings::updateEmulatorList()
{
    if (!m_netman)
        m_netman = new QNetworkAccessManager(this);

    // both files are checked before either is kept, so a failed or partial
    // download never replaces a working list
    auto* const results = new QHash<QString, QByteArray>();
    auto* const pending = new int(2);
    const QStringList names { QStringLiteral("es_systems.xml"), QStringLiteral("es_find_rules.xml") };
    for (const QString& name : names) {
        QNetworkRequest request(QUrl(ESDE_LISTS_URL + name));
        request.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::NoLessSafeRedirectPolicy);
        QNetworkReply* const reply = m_netman->get(request);
        connect(reply, &QNetworkReply::finished, this, [this, reply, name, results, pending]{
            if (reply->error() == QNetworkReply::NoError)
                results->insert(name, reply->readAll());
            else
                Log::warning(LOGMSG("Emulator list: could not download %1: %2").arg(name, reply->errorString()));
            reply->deleteLater();

            if (--(*pending) > 0)
                return;

            const QByteArray systems = results->value(QStringLiteral("es_systems.xml"));
            const QByteArray rules = results->value(QStringLiteral("es_find_rules.xml"));
            delete results;
            delete pending;

            if (systems.isEmpty() || rules.isEmpty()) {
                emit emulatorListUpdated(false, tr("Couldn't download the list. Check the internet connection."));
                return;
            }
            if (!systems.contains("<systemList") || systems.count("<system>") < 100 || !rules.contains("<ruleList")) {
                emit emulatorListUpdated(false, tr("The downloaded list doesn't look right, kept the current one."));
                return;
            }

            QDir().mkpath(esde_lists_dir());
            for (const auto& entry : { qMakePair(QStringLiteral("es_systems.xml"), systems),
                                       qMakePair(QStringLiteral("es_find_rules.xml"), rules) }) {
                // (the safe way, SafeFile.h: a cut save keeps the list there was)
                if (!safefile::write(esde_lists_dir() + QLatin1Char('/') + entry.first, entry.second)) {
                    emit emulatorListUpdated(false, tr("Couldn't save the list."));
                    return;
                }
            }
            Log::info(LOGMSG("Emulator list updated from ES-DE (%1 systems)").arg(systems.count("<system>")));
#ifdef WITH_COMPAT_ESDE
            providers::esde::invalidate_emulator_setup();
#endif
            emit emulatorListUpdated(true, tr("Updated: %1 systems.").arg(systems.count("<system>")));
        });
    }
}

namespace {
/// ES-DE/custom_systems of the ES-DE folder Pegasus X reads custom systems
/// from (the first storage's ES-DE with settings/es_settings.xml or
/// gamelists/; EsdeProvider's esde_default_dir), "" when there's none
QString custom_rules_dir()
{
#ifdef WITH_COMPAT_ESDE
    const QString esde = providers::esde::esde_default_dir();
    if (!esde.isEmpty())
        return esde + QStringLiteral("/custom_systems");
#endif
    return {};
}
QString no_esde_folder_text()
{
    return QStringLiteral("No ES-DE folder found: Pegasus X reads custom rules only from ES-DE/custom_systems "
                          "of an ES-DE folder with settings/es_settings.xml or gamelists/. Nothing changed.");
}
} // namespace

QVariantMap Settings::customRulesInfo() const
{
    const QString dir = custom_rules_dir();
    if (dir.isEmpty()) {
        return QVariantMap { { QStringLiteral("text"), tr("no ES-DE folder") },
                             { QStringLiteral("sub"), no_esde_folder_text() },
                             { QStringLiteral("warn"), true } };
    }
    const QJsonObject record = customrules::load_record(customrules::record_path());
    const customrules::Current now = customrules::current(dir, record);
    if (!now.readable) {
        return QVariantMap { { QStringLiteral("text"), tr("folder not readable") },
                             { QStringLiteral("sub"), now.error }, { QStringLiteral("warn"), true } };
    }
    QString text;
    if (now.from_updater)
        text = tr("%1 installed").arg(now.version);
    else if (now.has_files)
        text = tr("your own files");
    else
        text = tr("not installed");
    return QVariantMap { { QStringLiteral("text"), text },
                         { QStringLiteral("sub"), dir },
                         { QStringLiteral("warn"), false } };
}

void Settings::updateCustomRules()
{
    if (m_custom_rules_busy)
        return;
    const QString dir = custom_rules_dir();
    if (dir.isEmpty()) {
        emit customRulesUpdated(false, tr("no ES-DE folder"), no_esde_folder_text());
        return;
    }
    if (!m_netman)
        m_netman = new QNetworkAccessManager(this);
    m_custom_rules_busy = true;

    // the latest published release (GitHub's releases/latest: the tags
    // aren't in an order a name sort gets right, eg. v1.6.2 then v1.63)
    QNetworkRequest request{QUrl(customrules::latest_release_url())};
    request.setRawHeader("Accept", "application/vnd.github+json");
    request.setRawHeader("User-Agent", "PegasusX");
    request.setTransferTimeout(30000);
    QNetworkReply* const reply = m_netman->get(request);
    connect(reply, &QNetworkReply::finished, this, [this, reply, dir]{
        const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        const QByteArray body = reply->readAll();
        const QString error = status == 200 ? QString()
            : customrules::github_error(status, reply->error() == QNetworkReply::NoError ? 0 : int(reply->error()),
                                        reply->rawHeader("X-RateLimit-Remaining"), reply->rawHeader("X-RateLimit-Reset"));
        reply->deleteLater();
        const auto fail = [this](const QString& short_text, const QString& detail) {
            m_custom_rules_busy = false;
            Log::warning(LOGMSG("Custom rules: %1").arg(detail));
            emit customRulesUpdated(false, short_text, detail);
        };
        if (!error.isEmpty())
            return fail(tr("couldn't check"), error);

        const customrules::Release release = customrules::read_release(QJsonDocument::fromJson(body).object());
        if (!release.error.isEmpty())
            return fail(tr("couldn't check"), release.error);

        const QJsonObject record = customrules::load_record(customrules::record_path());
        if (customrules::up_to_date(dir, record, release.tag)) {
            m_custom_rules_busy = false;
            Log::info(LOGMSG("Custom rules: %1 is the latest release, already installed").arg(release.tag));
            emit customRulesUpdated(true, tr("up to date: %1").arg(release.tag), dir);
            return;
        }

        // both files, before either is put in place
        Log::info(LOGMSG("Custom rules: downloading %1 (%2)").arg(release.tag,
            release.from_assets ? QStringLiteral("release files") : QStringLiteral("repository files at the tag")));
        auto* const results = new QHash<QString, QByteArray>();
        auto* const errors = new QStringList();
        auto* const pending = new int(2);
        for (const auto& file : { qMakePair(QString::fromLatin1(customrules::SYSTEMS_FILE), release.systems_url),
                                  qMakePair(QString::fromLatin1(customrules::RULES_FILE), release.rules_url) }) {
            QNetworkRequest get{QUrl(file.second)};
            get.setRawHeader("User-Agent", "PegasusX");
            get.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::NoLessSafeRedirectPolicy);
            get.setTransferTimeout(60000);
            QNetworkReply* const file_reply = m_netman->get(get);
            const QString name = file.first;
            connect(file_reply, &QNetworkReply::finished, this, [this, file_reply, name, results, errors, pending, dir, release, fail]{
                const int file_status = file_reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
                if (file_reply->error() == QNetworkReply::NoError && file_status == 200)
                    results->insert(name, file_reply->readAll());
                else {
                    errors->append(QStringLiteral("%1: %2").arg(name, customrules::github_error(file_status,
                        file_reply->error() == QNetworkReply::NoError ? 0 : int(file_reply->error()),
                        file_reply->rawHeader("X-RateLimit-Remaining"), file_reply->rawHeader("X-RateLimit-Reset"))));
                }
                file_reply->deleteLater();
                if (--(*pending) > 0)
                    return;

                const QByteArray systems = results->value(QString::fromLatin1(customrules::SYSTEMS_FILE));
                const QByteArray rules = results->value(QString::fromLatin1(customrules::RULES_FILE));
                const QStringList download_errors = *errors;
                delete results;
                delete errors;
                delete pending;
                if (!download_errors.isEmpty())
                    return fail(tr("couldn't download"), download_errors.join(QStringLiteral(" ")) + QStringLiteral(" Nothing changed."));

                const QString when = QDateTime::currentDateTime().toString(QStringLiteral("yyyyMMdd-HHmmss"));
                const customrules::Installed done = customrules::install(dir, systems, rules, release.tag,
                                                                         customrules::record_path(), when);
                if (!done.ok)
                    return fail(tr("not updated"), done.error);

#ifdef WITH_COMPAT_ESDE
                // read again: the emulators each collection can pick (the
                // import and the library read the files each time anyway)
                providers::esde::invalidate_emulator_setup();
#endif
                m_custom_rules_busy = false;
                // (the backup folder by its name in custom_systems: the row has two lines)
                const QString backup = QDir(dir).relativeFilePath(done.backup_dir);
                QString detail = tr("%1 systems, %2 emulators. Loaded, no restart needed: new emulators are in each "
                                    "collection's emulator choice; games keep the one they have.")
                    .arg(done.systems).arg(done.emulators);
                if (!done.backup_dir.isEmpty()) {
                    detail += QLatin1Char(' ') + (done.was_edited
                        ? tr("Your own or edited files were there: kept in custom_systems/%1.")
                        : tr("Previous files kept in custom_systems/%1.")).arg(backup);
                }
                Log::info(LOGMSG("Custom rules: %1 installed in %2. %3").arg(release.tag, dir, detail));
                emit customRulesUpdated(true, tr("%1 installed").arg(release.tag), detail);
            });
        }
    });
}

QVariantMap Settings::gameEmulators(const QString& collection_name) const
{
    QVariantMap out;
#ifdef WITH_COMPAT_ESDE
    for (const auto& entry : providers::esde::game_emulators(collection_name))
        out.insert(entry.path, entry.command);
#else
    Q_UNUSED(collection_name);
#endif
    return out;
}

QVariantMap Settings::originalLaunch(const QString& collection_name, const QString& game_path) const
{
#ifdef WITH_COMPAT_ESDE
    const providers::esde::OriginalLaunch original = providers::esde::original_launch(collection_name, game_path);
    return QVariantMap {
        { QStringLiteral("known"), original.known },
        { QStringLiteral("command"), original.command },
    };
#else
    Q_UNUSED(collection_name);
    Q_UNUSED(game_path);
    return QVariantMap { { QStringLiteral("known"), false }, { QStringLiteral("command"), QString() } };
#endif
}

QString Settings::setCollectionEmulator(const QString& collection_name, const QString& command)
{
#ifdef WITH_COMPAT_ESDE
    return providers::esde::set_collection_emulator(collection_name, command);
#else
    Q_UNUSED(collection_name);
    Q_UNUSED(command);
    return QStringLiteral("Not supported on this platform");
#endif
}

QString Settings::setGameEmulator(const QString& collection_name, const QString& game_path,
                                  const QString& game_title, const QString& command)
{
#ifdef WITH_COMPAT_ESDE
    return providers::esde::set_game_emulator(collection_name, game_path, game_title, command);
#else
    Q_UNUSED(collection_name);
    Q_UNUSED(game_path);
    Q_UNUSED(game_title);
    Q_UNUSED(command);
    return QStringLiteral("Not supported on this platform");
#endif
}

QString Settings::testEmulatorCommand(const QString& command, const QString& game_path) const
{
#ifdef WITH_COMPAT_ESDE
    return providers::esde::test_emulator_command(command, game_path);
#else
    Q_UNUSED(command);
    Q_UNUSED(game_path);
    return QStringLiteral("Not supported on this platform");
#endif
}

QVariantList Settings::romFolderSystems(const QString& folder)
{
    QVariantList out;
#ifdef WITH_COMPAT_ESDE
    for (const auto& sys : providers::esde::rom_folder_systems(folder)) {
        out.append(QVariantMap {
            { QStringLiteral("name"), sys.name },
            { QStringLiteral("fullname"), sys.fullname },
            { QStringLiteral("games"), sys.games },
            { QStringLiteral("folders"), sys.folders },
            { QStringLiteral("hasGamelist"), sys.has_gamelist },
            { QStringLiteral("listed"), !sys.imported_files.isEmpty() },
        });
    }
#else
    Q_UNUSED(folder);
#endif
    return out;
}

bool Settings::folderHasMetadata(const QString& folder)
{
    for (const QFileInfo& finfo : QDir(folder).entryInfoList(QDir::Files | QDir::Readable)) {
        const QString name = finfo.fileName();
        if (name == QLatin1String("metadata.pegasus.txt") || name == QLatin1String("metadata.txt")
                || name.endsWith(QLatin1String(".metadata.pegasus.txt")) || name.endsWith(QLatin1String(".metadata.txt")))
            return true;
    }
    return false;
}

void Settings::importRomFolder(const QString& folder)
{
#ifdef WITH_COMPAT_ESDE
    QtConcurrent::run([this, folder]{
        const auto result = providers::esde::rom_folder_import(folder, {});
        // back on the main thread: each system folder is a game directory, so
        // Pegasus reads its list
        QMetaObject::invokeMethod(this, [this, result]{
            emit romFolderImportFinished(QVariantMap {
                { QStringLiteral("systems"), result.systems },
                { QStringLiteral("games"), result.games },
                { QStringLiteral("error"), result.error },
            });
        }, Qt::QueuedConnection);
    });
#else
    emit romFolderImportFinished(QVariantMap { { QStringLiteral("error"), QStringLiteral("Not supported on this platform") }, { QStringLiteral("folder"), folder } });
#endif
}

// -- Settings > Game directory ---------------------------------------------------

QVariantList Settings::gameDirectorySystems() const
{
    QVariantList out;
    for (const QString& path : providers::gamedir::metafiles()) {
        QFile file(path);
        if (!file.open(QIODevice::ReadOnly | QIODevice::Text))
            continue;
        QVariantMap item;
        item.insert(QStringLiteral("key"), providers::gamedir::system_of(path));
        item.insert(QStringLiteral("file"), path);
        QStringList folders;
        QString source;
        int games = 0;
        QString name, short_name;
        bool own = false;
        while (!file.atEnd()) {
            const QString line = QString::fromUtf8(file.readLine()).trimmed();
            if (line.startsWith(QLatin1String("# folder: ")))
                folders.append(line.mid(10).trimmed());
            else if (line.startsWith(QLatin1String("# Made by Pegasus X from ES-DE")))
                source = QStringLiteral("gamelist");
            else if (line.startsWith(QLatin1String("# own metadata:")))
                own = true;
            else if (line.startsWith(QLatin1String("game:")))
                games++;
            else if (name.isEmpty() && line.startsWith(QLatin1String("collection:")))
                name = line.mid(11).trimmed();
            else if (short_name.isEmpty() && line.startsWith(QLatin1String("shortname:")))
                short_name = line.mid(10).trimmed();
        }
        item.insert(QStringLiteral("name"), name.isEmpty() ? item.value(QStringLiteral("key")).toString() : name);
        item.insert(QStringLiteral("shortName"), short_name);
        item.insert(QStringLiteral("games"), games);
        item.insert(QStringLiteral("folders"), folders);
        item.insert(QStringLiteral("source"), own ? QStringLiteral("own metadata") : source);
        out.append(item);
    }
    return out;
}

QVariantList Settings::knownSystems() const
{
    QVariantList out;
#ifdef WITH_COMPAT_ESDE
    QSet<QString> in_dir;
    for (const QString& path : providers::gamedir::metafiles())
        in_dir.insert(providers::gamedir::system_of(path));
    for (const auto& sys : providers::esde::known_systems()) {
        out.append(QVariantMap {
            { QStringLiteral("name"), sys.name },
            { QStringLiteral("fullName"), sys.fullname },
            { QStringLiteral("shortName"), sys.short_name },
            { QStringLiteral("folder"), sys.folder },
            { QStringLiteral("extensions"), sys.extensions },
            { QStringLiteral("inDirectory"), in_dir.contains(providers::gamedir::key_for(sys.fullname, sys.short_name)) },
        });
    }
#endif
    return out;
}

QVariantList Settings::matchSystems(const QString& folder, const QStringList& picked)
{
    QVariantList out;
#ifdef WITH_COMPAT_ESDE
    QSet<QString> found;
    for (const auto& sys : providers::esde::rom_folder_systems(folder)) {
        if (!picked.isEmpty() && !picked.contains(sys.name))
            continue;
        found.insert(sys.name);
        bool own = false, media = false;
        for (const QString& dir : sys.folders) {
            own = own || folderHasMetadata(dir);
            for (const QString& sub : { QStringLiteral("/media"), QStringLiteral("/.media"), QStringLiteral("/skraper") })
                media = media || QFileInfo(dir + sub).isDir();
        }
        out.append(QVariantMap {
            { QStringLiteral("name"), sys.name },
            { QStringLiteral("fullName"), sys.fullname },
            { QStringLiteral("folders"), sys.folders },
            { QStringLiteral("games"), sys.games },
            { QStringLiteral("ownMetadata"), own },
            { QStringLiteral("mediaFolder"), media },
            { QStringLiteral("gamelist"), sys.has_gamelist },
        });
    }
    for (const auto& sys : providers::esde::known_systems()) {
        if (!picked.contains(sys.name) || found.contains(sys.name))
            continue;
        out.append(QVariantMap {
            { QStringLiteral("name"), sys.name },
            { QStringLiteral("fullName"), sys.fullname },
            { QStringLiteral("folders"), QStringList() },
            { QStringLiteral("games"), 0 },
            { QStringLiteral("folderName"), sys.folder },
        });
    }
#else
    Q_UNUSED(folder); Q_UNUSED(picked);
#endif
    return out;
}

#ifdef WITH_COMPAT_ESDE
namespace {
QVariantMap import_result_map(const providers::esde::EsdeImportResult& result)
{
    return QVariantMap {
        { QStringLiteral("systems"), result.systems },
        { QStringLiteral("games"), result.games },
        { QStringLiteral("error"), result.error },
    };
}
} // namespace
#endif

QVariantList Settings::unmatchedRomFolders(const QString& folder) const
{
    QVariantList out;
#ifdef WITH_COMPAT_ESDE
    for (const auto& entry : providers::esde::rom_folder_unmatched(folder)) {
        out.append(QVariantMap {
            { QStringLiteral("folder"), entry.first },
            { QStringLiteral("system"), entry.second == QLatin1String("name") ? QString() : entry.second },
        });
    }
#else
    Q_UNUSED(folder);
#endif
    return out;
}

void Settings::importSystems(const QString& folder, const QStringList& systems)
{
#ifdef WITH_COMPAT_ESDE
    QtConcurrent::run([this, folder, systems]{
        const auto result = providers::esde::rom_folder_import_only(folder, systems);
        QMetaObject::invokeMethod(this, [this, result]{ emit romFolderImportFinished(import_result_map(result)); }, Qt::QueuedConnection);
    });
#else
    Q_UNUSED(folder); Q_UNUSED(systems);
#endif
}

void Settings::importFolderAs(const QString& folder, const QString& system)
{
#ifdef WITH_COMPAT_ESDE
    QtConcurrent::run([this, folder, system]{
        const auto result = providers::esde::import_folder_as(folder, system);
        QMetaObject::invokeMethod(this, [this, result]{ emit romFolderImportFinished(import_result_map(result)); }, Qt::QueuedConnection);
    });
#else
    Q_UNUSED(folder); Q_UNUSED(system);
#endif
}

void Settings::requestOriginalGame(const QString& collection_name, const QString& game_path)
{
#ifdef WITH_COMPAT_ESDE
    QtConcurrent::run([this, collection_name, game_path]{
        const providers::esde::OriginalGame og = providers::esde::original_game(collection_name, game_path);
        QVariantMap out {
            { QStringLiteral("found"), og.found },
            { QStringLiteral("folder"), og.folder },
            { QStringLiteral("ownMetadata"), og.own_metadata },
            { QStringLiteral("gamelist"), og.gamelist },
            { QStringLiteral("details"), og.details },
            { QStringLiteral("assets"), og.assets },
            { QStringLiteral("error"), og.error },
        };
        QMetaObject::invokeMethod(this, [this, game_path, out]{ emit originalGameReady(game_path, out); }, Qt::QueuedConnection);
    });
#else
    QVariantMap out { { QStringLiteral("found"), false }, { QStringLiteral("error"), tr("Not in this build") } };
    emit originalGameReady(game_path, out);
#endif
}

void Settings::reimportSystem(const QString& key)
{
#ifdef WITH_COMPAT_ESDE
    const QString file = providers::gamedir::system_file(key);
    QtConcurrent::run([this, file]{
        const auto result = providers::esde::reimport_system(file);
        QMetaObject::invokeMethod(this, [this, result]{ emit romFolderImportFinished(import_result_map(result)); }, Qt::QueuedConnection);
    });
#else
    Q_UNUSED(key);
#endif
}

QString Settings::removeSystem(const QString& key)
{
    const QString file = providers::gamedir::system_file(key);
    if (!QFileInfo::exists(file))
        return tr("No such system in the game directory.");
    // its folders are forgotten (no longer watched), the file set aside
    QStringList folders;
    {
        QFile f(file);
        if (f.open(QIODevice::ReadOnly | QIODevice::Text)) {
            while (!f.atEnd()) {
                const QString line = QString::fromUtf8(f.readLine()).trimmed();
                if (!line.startsWith(QLatin1Char('#')) && !line.isEmpty())
                    break;
                if (line.startsWith(QLatin1String("# folder: ")))
                    folders.append(line.mid(10).trimmed());
            }
        }
    }
#ifdef WITH_COMPAT_ESDE
    providers::esde::forget_rom_folders(folders);
#endif
    const QString aside = providers::gamedir::backup_dir(key) + QStringLiteral("/removed-")
        + QDateTime::currentDateTime().toString(QStringLiteral("yyyyMMdd-HHmmss"));
    QDir().mkpath(aside);
    if (!QFile::rename(file, aside + QStringLiteral("/metadata.pegasus.txt")))
        return tr("Couldn't move %1").arg(file);
    QDir(QFileInfo(file).absolutePath()).rmdir(QStringLiteral("."));
    Log::info(LOGMSG("Game directory: `%1` set aside in `%2`").arg(file, aside));
    // the library is read again when Game directory is left (more systems
    // may be removed first), not here
    return {};
}

QVariantList Settings::watchedRomFolders() const
{
    QVariantList out;
#ifdef WITH_COMPAT_ESDE
    for (const auto& entry : providers::esde::watched_rom_folders())
        out.append(QVariantMap { { QStringLiteral("folder"), entry.first }, { QStringLiteral("system"), entry.second } });
#endif
    return out;
}

namespace {
// Pegasus X: the watched entries that are this folder (written the way they were)
QStringList watched_entries_of(const QString& folder)
{
    QStringList out;
#ifdef WITH_COMPAT_ESDE
    const bool nocase = providers::gamedir::storage_ignores_case();
    const QString id = providers::gamedir::folder_identity(folder, nocase);
    for (const auto& entry : providers::esde::watched_rom_folders()) {
        if (providers::gamedir::folder_identity(entry.first, nocase) == id)
            out.append(entry.first);
    }
#else
    Q_UNUSED(folder);
#endif
    return out;
}
// the system files that list this folder among theirs
QStringList system_files_listing(const QString& folder)
{
    const bool nocase = providers::gamedir::storage_ignores_case();
    const QString id = providers::gamedir::folder_identity(folder, nocase);
    QStringList out;
    for (const QString& path : providers::gamedir::metafiles()) {
        for (const QString& f : providers::gamedir::system_folders(path)) {
            if (providers::gamedir::folder_identity(f, nocase) == id) {
                out.append(path);
                break;
            }
        }
    }
    return out;
}
} // namespace

int Settings::removeRomFolder(const QString& folder, bool remove_games)
{
    // that folder only: the folders next to it (the same parent) and the
    // other systems stay as they are
    int removed = 0;
    for (const QString& path : system_files_listing(folder))
        removed += qMax(0, providers::gamedir::remove_system_folder(path, folder, remove_games));
#ifdef WITH_COMPAT_ESDE
    providers::esde::forget_rom_folders(watched_entries_of(folder));
#endif
    // (the library is read again when Game directory is left)
    return removed;
}

namespace {
// Pegasus X: a metadata file of your own in a folder (not Pegasus X's old
// import file there)
bool has_own_metafile(const QString& folder)
{
    for (const QFileInfo& finfo : QDir(folder).entryInfoList(QDir::Files | QDir::Readable)) {
        const QString name = finfo.fileName();
        if (name == QLatin1String("esde-import.metadata.pegasus.txt"))
            continue;
        if (name == QLatin1String("metadata.pegasus.txt") || name == QLatin1String("metadata.txt")
                || name.endsWith(QLatin1String(".metadata.pegasus.txt")) || name.endsWith(QLatin1String(".metadata.txt")))
            return true;
    }
    return false;
}
} // namespace

QVariantList Settings::systemFolders(const QString& key) const
{
    QVariantList out;
    const QString file = providers::gamedir::system_file(key);
    const QStringList watched = [](){
        QStringList list;
#ifdef WITH_COMPAT_ESDE
        const bool nocase = providers::gamedir::storage_ignores_case();
        for (const auto& entry : providers::esde::watched_rom_folders())
            list.append(providers::gamedir::folder_identity(entry.first, nocase));
#endif
        return list;
    }();
    for (const QString& folder : providers::gamedir::system_folders(file)) {
        QString storage;
#ifdef WITH_COMPAT_ESDE
        storage = providers::esde::folder_storage(folder);
#endif
        out.append(QVariantMap {
            { QStringLiteral("folder"), folder },
            { QStringLiteral("storage"), storage },
            { QStringLiteral("present"), QFileInfo(folder).isDir() },
            { QStringLiteral("games"), providers::gamedir::folder_game_count(file, folder) },
            { QStringLiteral("watched"), watched.contains(providers::gamedir::folder_identity(folder, providers::gamedir::storage_ignores_case())) },
            { QStringLiteral("ownMetadata"), has_own_metafile(folder) },
        });
    }
    return out;
}

#ifdef WITH_COMPAT_ESDE
namespace {
// Pegasus X: adding `folder` to the system `key`: the folders to read and the
// system's name (ES-DE's), or a short reason why it can't be (`systems`:
// gameDirectorySystems()). The screen and the test environment use this.
QString prepare_folder_add(const QVariantList& systems, const QString& key, const QString& folder,
                           QStringList& todo, QString& system)
{
    const QString file = providers::gamedir::system_file(key);
    if (!QFileInfo(folder).isDir())
        return Settings::tr("That folder isn't there.");
    system = providers::esde::system_name_of(file);
    if (system.isEmpty())
        return Settings::tr("Pegasus X doesn't know which system this is, so it can't read a folder for it.");
    QString this_name;
    // every listed folder, and whose it is
    std::vector<std::pair<QString, QString>> listed;
    for (const QVariant& v : systems) {
        const QVariantMap sys = v.toMap();
        const QString name = sys.value(QStringLiteral("name")).toString();
        if (sys.value(QStringLiteral("key")).toString() == key)
            this_name = name;
        for (const QString& f : sys.value(QStringLiteral("folders")).toStringList())
            listed.emplace_back(f, name);
    }
    for (const auto& entry : providers::esde::watched_rom_folders())
        listed.emplace_back(entry.first, entry.second);
    // the folder, or this system's folders in it
    const providers::esde::FolderTargets targets = providers::esde::folder_targets(system, folder);
    if (targets.error.startsWith(QLatin1String("other:")))
        return Settings::tr("That's the %1 folder. Pick %2's own folder.").arg(targets.error.mid(6), this_name);
    if (targets.error.startsWith(QLatin1String("others:")))
        return Settings::tr("That folder has other systems' folders in it (%1), none for %2. Pick %2's own folder.").arg(targets.error.mid(7), this_name);
    if (!targets.error.isEmpty() || targets.folders.isEmpty())
        return Settings::tr("Pegasus X doesn't know which system this is, so it can't read a folder for it.");
    const bool nocase = providers::gamedir::storage_ignores_case();
    for (const QString& target : targets.folders) {
        const providers::gamedir::FolderClash clash = providers::gamedir::folder_clash(target, listed, nocase);
        if (clash.kind.isEmpty())
            continue;
        const bool mine = clash.system == this_name || clash.system == system;
        if (clash.kind == QLatin1String("same"))
            return mine ? Settings::tr("%1 is already one of %2's folders.").arg(clash.folder, this_name)
                        : Settings::tr("%1 is already a folder of %2, and stays there. Pick another folder.").arg(clash.folder, clash.system);
        if (clash.kind == QLatin1String("inside"))
            return Settings::tr("That folder is inside %1 (a folder of %2), which is read already.").arg(clash.folder, clash.system);
        return Settings::tr("That folder has %1 (a folder of %2) inside it. Pick the folder next to it, not around it.").arg(clash.folder, clash.system);
    }
    todo = targets.folders;
    return {};
}

// the folders read as the system, merged into its file
providers::esde::EsdeImportResult add_folders(const QStringList& todo, const QString& system)
{
    providers::esde::EsdeImportResult all;
    for (const QString& target : todo) {
        const auto one = providers::esde::import_folder_as(target, system);
        all.systems = qMax(all.systems, one.systems);
        all.games += one.games;
        all.folders += one.folders;
        if (!one.error.isEmpty())
            all.error = one.error;
    }
    if (all.error.isEmpty() && all.folders.isEmpty())
        all.error = Settings::tr("No games of this system in that folder.");
    return all;
}
} // namespace
#endif

#if defined(PEGASUSX_TESTENV) && defined(WITH_COMPAT_ESDE)
namespace {
// the test environment: Settings > Game directory > a system > Folders, step
// by step through the same functions (PEGASUSX_TEST_FOLDERS=<an SD card>), each
// result a "Test: Folders: OK:/FAILED:" line
void run_folder_tests(Settings& s)
{
    const QString sd = qEnvironmentVariable("PEGASUSX_TEST_FOLDERS");
    if (sd.isEmpty())
        return;
    const QString storage = qEnvironmentVariable("PEGASUSX_TEST_STORAGE");
    const QString key = QStringLiteral("snes");
    const QString snes_file = providers::gamedir::system_file(key);
    const QString gba_file = providers::gamedir::system_file(QStringLiteral("gba"));
    const auto read = [](const QString& path) {
        QFile f(path);
        return f.open(QIODevice::ReadOnly | QIODevice::Text) ? QString::fromUtf8(f.readAll()) : QString();
    };
    const auto say = [](bool ok, const QString& what) {
        Log::info(LOGMSG("Test: Folders: %1 %2").arg(ok ? QStringLiteral("OK:") : QStringLiteral("FAILED:"), what));
    };
    // the lines of `before` past its header, in the same order in `after`
    const auto kept_in_order = [](const QString& before, const QString& after) {
        const QStringList b = before.split(QLatin1Char('\n'));
        const QStringList a = after.split(QLatin1Char('\n'));
        int at = 0;
        bool body = false;
        for (const QString& line : b) {
            body = body || line.startsWith(QLatin1String("collection:"));
            if (!body || line.trimmed().isEmpty())
                continue;
            while (at < a.size() && a.at(at) != line)
                at++;
            if (at >= a.size())
                return false;
            at++;
        }
        return true;
    };
    const auto refusal = [&s, &key](const QString& folder) {
        QStringList todo;
        QString system;
        return prepare_folder_add(s.gameDirectorySystems(), key, folder, todo, system);
    };

    // from a clean start (the SD card's folders out, if a step before left them in)
    const QString sd_snes = sd + QStringLiteral("/ROMs/snes");
    const QString mixed = sd + QStringLiteral("/Mixed/snes");
    for (const QString& f : { sd_snes, mixed }) {
        if (s.removeSystemFolder(key, f, true) > 0)
            Log::info(LOGMSG("Test: Folders: (left from before, taken out first: %1)").arg(f));
    }
    const QString snes_before = read(snes_file);
    const QString gba_before = read(gba_file);
    say(!snes_before.isEmpty(), QStringLiteral("the SNES system (made from ES-DE) is there"));

    // already listed, inside, around, another system's: refused, nothing written
    const QString internal = storage + QStringLiteral("/ROMs/snes");
    for (const auto& c : std::vector<std::pair<QString, QString>> {
            { internal + QStringLiteral("/"), QStringLiteral("the same folder with a trailing slash") },
            { storage + QStringLiteral("/ROMs/./snes"), QStringLiteral("the same folder written another way") },
            { internal + QStringLiteral("/extras"), QStringLiteral("a folder inside a listed one") },
            { storage, QStringLiteral("a folder with a listed one inside") },
            { storage + QStringLiteral("/ROMs/gba"), QStringLiteral("another system's folder") },
            { sd + QStringLiteral("/Others"), QStringLiteral("a folder with only other systems' folders") } }) {
        const QString why = refusal(c.first);
        say(!why.isEmpty(), QStringLiteral("refused %1: \"%2\"").arg(c.second, why));
    }
    say(read(snes_file) == snes_before, QStringLiteral("nothing written by the refusals"));

    // a second folder, on the SD card
    {
        QStringList todo;
        QString system;
        const QString why = prepare_folder_add(s.gameDirectorySystems(), key, sd_snes, todo, system);
        say(why.isEmpty(), QStringLiteral("the SD card's folder can be added as %1").arg(system));
        const auto result = add_folders(todo, system);
        say(result.error.isEmpty() && result.games > 0, QStringLiteral("added: %1 games read, error `%2`").arg(result.games).arg(result.error));
    }
    QString now = read(snes_file);
    say(now.contains(QStringLiteral("# folder: ") + sd_snes + QLatin1Char('\n')), QStringLiteral("the SD card's folder is listed"));
    say(now.contains(sd_snes + QStringLiteral("/Super Metroid (USA).sfc")) || now.contains(QStringLiteral("Super Metroid (USA).sfc")),
        QStringLiteral("its game is in"));
    say(kept_in_order(snes_before, now), QStringLiteral("every entry there before is as it was (details, art, emulators, launch)"));
    say(now.count(QStringLiteral("Super Mario World (USA).sfc")) >= 2, QStringLiteral("the same file name in both folders: two entries"));
    QString folders_text;
    for (const QVariant& v : s.systemFolders(key)) {
        const QVariantMap f = v.toMap();
        folders_text += QStringLiteral(" [%1 %2 %3 games%4]").arg(f.value(QStringLiteral("folder")).toString().mid(storage.size() - 7),
            f.value(QStringLiteral("storage")).toString()).arg(f.value(QStringLiteral("games")).toInt())
            .arg(f.value(QStringLiteral("present")).toBool() ? QString() : QStringLiteral(" not found"));
    }
    say(s.systemFolders(key).size() == 2, QStringLiteral("Folders view:%1").arg(folders_text));

    // a folder with other systems' folders in it: only this system's
    {
        QStringList todo;
        QString system;
        const QString why = prepare_folder_add(s.gameDirectorySystems(), key, sd + QStringLiteral("/Mixed"), todo, system);
        say(why.isEmpty() && todo.size() == 1 && todo.first().endsWith(QLatin1String("/Mixed/snes")),
            QStringLiteral("a folder with snes and gba folders in it: reads %1").arg(todo.join(QStringLiteral(", "))));
        add_folders(todo, system);
    }
    now = read(snes_file);
    say(now.contains(QStringLiteral("Donkey Kong Country")) && !now.contains(QStringLiteral("Golden Sun")),
        QStringLiteral("only its SNES games came in"));
    say(read(gba_file) == gba_before, QStringLiteral("the GBA system is as it was"));

    // the SD card out: rescans keep its games and the folder
    QDir().rename(sd, sd + QStringLiteral(".out"));
    providers::esde::rescan_rom_folders();
    now = read(snes_file);
    bool watched = false;
    for (const auto& entry : providers::esde::watched_rom_folders())
        watched = watched || entry.first == sd_snes;
    bool shown_missing = false;
    for (const QVariant& v : s.systemFolders(key)) {
        const QVariantMap f = v.toMap();
        if (f.value(QStringLiteral("folder")).toString() == sd_snes)
            shown_missing = !f.value(QStringLiteral("present")).toBool() && f.value(QStringLiteral("games")).toInt() > 0;
    }
    say(now.contains(QStringLiteral("Super Metroid")) && now.contains(QStringLiteral("# folder: ") + sd_snes) && watched,
        QStringLiteral("SD card out, rescan: its games and folder kept, still watched"));
    say(shown_missing, QStringLiteral("SD card out: the Folders view says not found, with its games counted"));
    QDir().rename(sd + QStringLiteral(".out"), sd);

    // stop watching one (games stay), then remove one with its games
    s.removeSystemFolder(key, mixed, false);
    now = read(snes_file);
    say(!now.contains(QStringLiteral("# folder: ") + mixed) && now.contains(QStringLiteral("Donkey Kong Country")),
        QStringLiteral("stop watching a folder: no line left, its games stay"));
    s.removeSystemFolder(key, mixed, true);
    const int removed = s.removeSystemFolder(key, sd_snes, true);
    now = read(snes_file);
    say(removed > 0 && !now.contains(QStringLiteral("# folder: ") + sd_snes) && !now.contains(QStringLiteral("Super Metroid"))
        && !now.contains(QStringLiteral("Donkey Kong Country")),
        QStringLiteral("remove a folder and its games: %1 games out, no line left").arg(removed));
    say(now.contains(QStringLiteral("# folder: ") + internal) && kept_in_order(snes_before, now),
        QStringLiteral("the first folder and its games are as they were"));
    bool still_watched = false;
    for (const auto& entry : providers::esde::watched_rom_folders())
        still_watched = still_watched || entry.first == sd_snes || entry.first == mixed;
    say(!still_watched, QStringLiteral("removed folders are no longer watched"));
    say(read(gba_file) == gba_before, QStringLiteral("the GBA system is as it was"));
    Log::info(LOGMSG("Test: Folders: done"));
}

// the test environment: a ROM folder with a metadata file of its own
// (PEGASUSX_TEST_OWNMETA=<the folder>, a SNES folder), added as Settings >
// Game directory > a system > Folders adds one: what its file says is in the
// copy in the game directory, Pegasus reads it from there as from your file
// (titles, fields, art, each game's launch and workdir), and Restore makes
// its games again from your file. Each result a "Test: Own metadata:
// OK:/FAILED:" line
void run_ownmeta_tests(Settings& s)
{
    const QString folder = qEnvironmentVariable("PEGASUSX_TEST_OWNMETA");
    if (folder.isEmpty())
        return;
    const QString key = QStringLiteral("snes");
    const QString file = providers::gamedir::system_file(key);
    const auto read = [](const QString& path) {
        QFile f(path);
        return f.open(QIODevice::ReadOnly | QIODevice::Text) ? QString::fromUtf8(f.readAll()) : QString();
    };
    const auto say = [](bool ok, const QString& what) {
        Log::info(LOGMSG("Test: Own metadata: %1 %2").arg(ok ? QStringLiteral("OK:") : QStringLiteral("FAILED:"), what));
    };
    // the body lines of `before`, in the same order in `after`
    const auto kept_in_order = [](const QString& before, const QString& after) {
        const QStringList b = before.split(QLatin1Char('\n'));
        const QStringList a = after.split(QLatin1Char('\n'));
        int at = 0;
        bool body = false;
        for (const QString& line : b) {
            body = body || line.startsWith(QLatin1String("collection:"));
            if (!body || line.trimmed().isEmpty())
                continue;
            while (at < a.size() && a.at(at) != line)
                at++;
            if (at >= a.size())
                return false;
            at++;
        }
        return true;
    };
    const QString alpha = folder + QStringLiteral("/Alpha Quest (USA).sfc");
    const QString beta = folder + QStringLiteral("/Beta Racer (USA).sfc");

    // from a clean start
    if (s.removeSystemFolder(key, folder, true) > 0)
        Log::info(LOGMSG("Test: Own metadata: (left from before, taken out first)"));
    const QString before = read(file);
    say(!before.isEmpty(), QStringLiteral("the SNES system is there"));

    // 1. the folder added, as Game directory adds one
    {
        QStringList todo;
        QString system;
        const QString why = prepare_folder_add(s.gameDirectorySystems(), key, folder, todo, system);
        say(why.isEmpty(), QStringLiteral("the folder can be added `%1`").arg(why));
        const auto result = add_folders(todo, system);
        say(result.error.isEmpty() && result.games > 0, QStringLiteral("added: error `%1`").arg(result.error));
    }
    QString now = read(file);
    say(now.contains(QStringLiteral("game: Alpha Quest Deluxe")) && now.contains(QStringLiteral("game: Beta Racer")),
        QStringLiteral("the games, with the titles from your file"));
    say(now.contains(QStringLiteral("developer: Test Dev")) && now.contains(QStringLiteral("publisher: Test Pub"))
        && now.contains(QStringLiteral("genre: RPG")) && now.contains(QStringLiteral("summary: A short one."))
        && now.contains(QStringLiteral("x-test-field: kept")),
        QStringLiteral("its fields (developer, publisher, genre, summary, an x- field)"));
    say(now.contains(QStringLiteral("assets.box_front: ") + folder + QStringLiteral("/art/alpha-box.png")),
        QStringLiteral("its box art, as a full path"));
    say(now.contains(QStringLiteral("launch: ") + folder + QStringLiteral("/run-alpha.sh \"{file.path}\"")),
        QStringLiteral("a game's relative launch command, made a full path"));
    say(now.contains(QStringLiteral("workdir: ") + folder + QStringLiteral("/tools")),
        QStringLiteral("a game's relative workdir, made a full path"));
    say(now.contains(QStringLiteral("launch: /opt/emu/beta {file.path}")) && now.contains(QStringLiteral("workdir: /tmp/beta")),
        QStringLiteral("a game's own launch and workdir, as they are"));
    say(kept_in_order(before, now), QStringLiteral("the system's other games are as they were"));

    // 2. the copy, read as Pegasus reads the game directory
    {
        providers::SearchContext sctx { QStringList {} };
        const providers::pegasus::Metadata reader(QStringLiteral("Test"));
        reader.apply_metafile(file, sctx);
        const model::Game* const a = sctx.game_by_filepath(alpha);
        const model::Game* const b = sctx.game_by_filepath(beta);
        say(a && a->title() == QLatin1String("Alpha Quest Deluxe") && a->developerListConst() == QStringList { QStringLiteral("Test Dev") }
            && a->playerCount() == 2 && a->releaseDate() == QDate(1994, 5, 1),
            QStringLiteral("read: title, developer, players, release"));
        bool art = false;
        if (a) {
            for (const QString& f : a->assets().get(AssetType::BOX_FRONT))
                art = art || f.endsWith(QLatin1String("/art/alpha-box.png"));
        }
        say(art, QStringLiteral("read: box art"));
        say(a && a->extraMap().value(QStringLiteral("test-field")).toStringList() == QStringList { QStringLiteral("kept") },
            QStringLiteral("read: x-test-field"));
        say(a && a->launchCmd() == folder + QStringLiteral("/run-alpha.sh \"{file.path}\"")
            && a->launchWorkdir() == folder + QStringLiteral("/tools"),
            QStringLiteral("read: Alpha's launch `%1`, workdir `%2`").arg(a ? a->launchCmd() : QString(), a ? a->launchWorkdir() : QString()));
        say(b && b->launchCmd() == QLatin1String("/opt/emu/beta {file.path}") && b->launchWorkdir() == QLatin1String("/tmp/beta"),
            QStringLiteral("read: Beta's launch `%1`, workdir `%2`").arg(b ? b->launchCmd() : QString(), b ? b->launchWorkdir() : QString()));
        sctx.discard_all();
    }

    // 3. Restore: an edit to the copy undone from your file, other games kept
    {
        QString edited = now;
        edited.replace(QStringLiteral("developer: Test Dev"), QStringLiteral("developer: Edited"));
        QFile out(file);
        if (out.open(QIODevice::WriteOnly | QIODevice::Truncate | QIODevice::Text))
            out.write(edited.toUtf8());
    }
    say(read(file).contains(QStringLiteral("developer: Edited")), QStringLiteral("the copy edited"));
    int restored = 0;
    const auto result = providers::esde::restore_own_metadata(file, folder, &restored);
    now = read(file);
    say(result.error.isEmpty() && restored == 2, QStringLiteral("restored %1 games, error `%2`").arg(restored).arg(result.error));
    say(now.contains(QStringLiteral("developer: Test Dev")) && !now.contains(QStringLiteral("developer: Edited")),
        QStringLiteral("the edit is replaced by your file's developer"));
    say(now.count(QStringLiteral("game: Alpha Quest Deluxe")) == 1 && now.count(QStringLiteral("game: Beta Racer")) == 1,
        QStringLiteral("each game once"));
    say(now.contains(QStringLiteral("launch: ") + folder + QStringLiteral("/run-alpha.sh")) && now.contains(QStringLiteral("workdir: /tmp/beta")),
        QStringLiteral("launch and workdir again"));
    say(kept_in_order(before, now), QStringLiteral("the system's other games are still as they were"));
    say(!QDir(providers::gamedir::backup_dir(key)).entryList({ QStringLiteral("metadata.pegasus.txt.restore.*") }, QDir::Files).isEmpty(),
        QStringLiteral("a copy of the file in backup/snes/ first"));
    {
        int none = 0;
        const auto refused = providers::esde::restore_own_metadata(file, folder + QStringLiteral("/nope"), &none);
        say(!refused.error.isEmpty() && none == 0 && read(file) == now,
            QStringLiteral("a folder that isn't the system's: refused `%1`, nothing written").arg(refused.error));
    }

    // out again, for the steps after
    s.removeSystemFolder(key, folder, true);
    now = read(file);
    say(!now.contains(QStringLiteral("Alpha Quest")) && kept_in_order(before, now), QStringLiteral("taken out again"));
    Log::info(LOGMSG("Test: Own metadata: done"));
}
} // namespace
#endif

QString Settings::addSystemFolder(const QString& key, const QString& folder)
{
#ifdef WITH_COMPAT_ESDE
    QStringList todo;
    QString system;
    const QString refused = prepare_folder_add(gameDirectorySystems(), key, folder, todo, system);
    if (!refused.isEmpty())
        return refused;
    QtConcurrent::run([this, todo, system]{
        const auto result = add_folders(todo, system);
        QMetaObject::invokeMethod(this, [this, result]{ emit romFolderImportFinished(import_result_map(result)); }, Qt::QueuedConnection);
    });
    return {};
#else
    Q_UNUSED(key); Q_UNUSED(folder);
    return tr("Not in this build");
#endif
}

void Settings::restoreOwnMetadata(const QString& key, const QString& folder)
{
#ifdef WITH_COMPAT_ESDE
    const QString file = providers::gamedir::system_file(key);
    QtConcurrent::run([this, file, folder]{
        int restored = 0;
        const auto result = providers::esde::restore_own_metadata(file, folder, &restored);
        QMetaObject::invokeMethod(this, [this, result, restored]{
            QVariantMap map = import_result_map(result);
            map.insert(QStringLiteral("restored"), restored);
            emit romFolderImportFinished(map);
        }, Qt::QueuedConnection);
    });
#else
    Q_UNUSED(key); Q_UNUSED(folder);
#endif
}

int Settings::removeSystemFolder(const QString& key, const QString& folder, bool remove_games)
{
    const QString file = providers::gamedir::system_file(key);
    const int removed = providers::gamedir::remove_system_folder(file, folder, remove_games);
    // no longer watched, unless another system still lists it
    if (removed >= 0 && system_files_listing(folder).isEmpty()) {
#ifdef WITH_COMPAT_ESDE
        providers::esde::forget_rom_folders(watched_entries_of(folder));
#endif
    }
    // (the library is read again when Game directory is left)
    return removed;
}

void Settings::rescanRomFolders()
{
#ifdef WITH_COMPAT_ESDE
    QtConcurrent::run([this]{
        const int n = providers::esde::rescan_rom_folders();
        QMetaObject::invokeMethod(this, [this, n]{
            emit romFolderImportFinished(QVariantMap { { QStringLiteral("systems"), n }, { QStringLiteral("games"), 0 }, { QStringLiteral("error"), QString() } });
        }, Qt::QueuedConnection);
    });
#endif
}

void Settings::startEsdeImport(const QStringList& system_names)
{
#ifdef WITH_COMPAT_ESDE
    if (m_esde_import_running)
        return;
    m_esde_import_running = true;
    emit esdeImportRunningChanged();

    const QString esde_dir = esdeImportDir();
    // Android apps always go into "Android"; Android Games keeps its own
    // collection, which Settings > Library merges into Android (or not)
    const QStringList android_systems { QStringLiteral("androidapps") };

    // the work runs in the background, so the screen can show its progress
    QtConcurrent::run([this, esde_dir, system_names, android_systems]{
        const auto result = providers::esde::esde_import(esde_dir, system_names, android_systems,
            [this](int done, int total, const QString& system) {
                emit esdeImportProgress(done, total, system);  // queued to the screen
            });

        // back on the main thread: the folders written to have to be game
        // directories, or Pegasus won't read the new metadata files
        QMetaObject::invokeMethod(this, [this, result]{

            m_esde_import_running = false;
            emit esdeImportRunningChanged();
            emit esdeImportFinished(QVariantMap {
                { QStringLiteral("systems"), result.systems },
                { QStringLiteral("games"), result.games },
                { QStringLiteral("files"), result.written_files },
                { QStringLiteral("error"), result.error },
            });
        }, Qt::QueuedConnection);
    });
#else
    Q_UNUSED(system_names);
    emit esdeImportFinished(QVariantMap { { QStringLiteral("error"), QStringLiteral("Not supported on this platform") } });
#endif
}

void Settings::addGameDir(const QString& path)
{
    const QFileInfo finfo(path);
    if (!finfo.exists() || !finfo.isDir()) {
        Log::warning(LOGMSG("Game directory `%1` not found, ignored").arg(path));
        return;
    }

    QSet<QString> dirset;
    AppSettings::parse_gamedirs([&dirset](const QString& line){
        dirset.insert(::pretty_path(line));
    });


    const auto count_before = dirset.count();
    dirset << ::pretty_path(finfo);
    const auto count_after = dirset.count();

    if (count_before == count_after) {
        Log::warning(LOGMSG("Game directory `%1` already known, ignored").arg(path));
        return;
    }


    rewrite_gamedircfg([&dirset](QTextStream& stream){
        for (const QString& dir : qAsConst(dirset)) {
            stream << dir << '\n';
        }
    });

    emit gameDirsChanged();
}

void Settings::removeGameDirs(const QVariantList& idx_var_list)
{
    bool changed = false;

    std::vector<int> idx_list;
    for (const QVariant& idx_var : idx_var_list) {
        bool valid_int = false;
        const int idx = idx_var.toInt(&valid_int);
        if (valid_int)
            idx_list.push_back(idx);
    }

    idx_list.erase(std::unique(idx_list.begin(), idx_list.end()), idx_list.end());
    std::sort(idx_list.rbegin(), idx_list.rend()); // to remove the largest index first


    auto dirlist = gameDirs();
    for (const int idx : idx_list) {
        if (idx < 0 || dirlist.count() <= idx)
            continue;

        dirlist.removeAt(idx);
        changed = true;
    }
    if (!changed)
        return;


    rewrite_gamedircfg([&dirlist](QTextStream& stream){
        for (const QString& dir : qAsConst(dirlist)) {
            stream << dir << '\n';
        }
    });

    emit gameDirsChanged();
}

QStringList Settings::androidGrantedDirs() const
{
#ifdef Q_OS_ANDROID
    return android::granted_paths();
#else
    return {};
#endif
}

void Settings::requestAndroidDir()
{
#ifdef Q_OS_ANDROID
    android::request_saf_permission([this](){
        emit androidDirsChanged();
    });
#endif
}

bool Settings::mergeAndroid() const
{
    return providers::library::merge_android_enabled();
}

void Settings::setMergeAndroid(bool value)
{
    providers::library::set_merge_android_enabled(value);
    emit libraryRulesChanged();
}

QVariantMap Settings::hiddenItems() const
{
    const providers::library::HiddenList list = providers::library::load_hidden();
    QVariantList games;
    for (const auto& entry : list.games) {
        games.append(QVariantMap {
            { QStringLiteral("path"), entry.path },
            { QStringLiteral("title"), entry.title },
            { QStringLiteral("collections"), entry.collections },
            // its Android section (Game / Application / Emulator) when the
            // library was last read: it isn't in the library itself any more
            { QStringLiteral("kind"), providers::library::last_kind(entry.path) },
        });
    }
    return QVariantMap {
        { QStringLiteral("collections"), list.collections },
        { QStringLiteral("games"), games },
    };
}

QString Settings::gameKey(QObject* game) const
{
    const auto* const game_ptr = qobject_cast<model::Game*>(game);
    return game_ptr ? providers::library::game_key(*game_ptr) : QString();
}

void Settings::setCollectionHidden(const QString& name, bool hidden)
{
    providers::library::HiddenList list = providers::library::load_hidden();
    list.collections.removeAll(name);
    if (hidden)
        list.collections.append(name);
    providers::library::save_hidden(list);
    emit libraryRulesChanged();
}

void Settings::setGameHidden(const QString& path, const QString& title,
                             const QStringList& collections, bool hidden)
{
    if (path.isEmpty())
        return;
    providers::library::HiddenList list = providers::library::load_hidden();
    list.games.erase(std::remove_if(list.games.begin(), list.games.end(),
        [&path](const providers::library::HiddenGame& entry) { return entry.path == path; }), list.games.end());
    if (hidden) {
        providers::library::HiddenGame entry;
        entry.path = path;
        entry.title = title;
        entry.collections = collections;
        list.games.push_back(std::move(entry));
    }
    providers::library::save_hidden(list);
    emit libraryRulesChanged();
}

int Settings::deleteEsdeImport(const QStringList& folders)
{
#ifdef WITH_COMPAT_ESDE
    return providers::esde::esde_delete_import(folders);
#else
    Q_UNUSED(folders);
    return 0;
#endif
}

QVariantMap Settings::androidKinds() const
{
    return providers::library::load_kinds();
}

void Settings::setAndroidKind(const QString& key, const QString& kind)
{
    providers::library::set_kind(key, kind);
    emit libraryRulesChanged();
}

QVariantList Settings::androidAppChoices() const
{
    QVariantList out;
    for (const providers::library::AppChoice& app : providers::library::app_choices()) {
        out.append(QVariantMap {
            { QStringLiteral("package"), app.package },
            { QStringLiteral("label"), app.label },
            { QStringLiteral("kind"), app.kind },
            { QStringLiteral("selected"), app.selected },
        });
    }
    return out;
}

QStringList Settings::androidAppSelection() const
{
    return providers::library::app_selection();
}

bool Settings::androidAppSelectionKnown() const
{
    bool known = false;
    providers::library::app_selection(&known);
    return known;
}

void Settings::setAndroidAppChoices(const QStringList& packages, const QVariantMap& kinds)
{
    providers::library::save_app_selection(packages, kinds);
    emit libraryRulesChanged();
}

bool Settings::applyAndroidKind(QObject* collections, QObject* game_obj, const QString& kind)
{
    auto* const game = qobject_cast<model::Game*>(game_obj);
    const auto* const list = qobject_cast<model::ObjectListModel*>(collections);
    if (!game || !list || kind.isEmpty())
        return false;

    model::Collection* android = nullptr;
    model::Collection* android_games = nullptr;
    for (int i = 0; i < list->count(); i++) {
        auto* const coll = qobject_cast<model::Collection*>(list->get(i));
        if (!coll)
            continue;
        const QString name = coll->name().toLower();
        const QString short_name = coll->shortName().toLower();
        if (name == QLatin1String("android games") || short_name == QLatin1String("androidgames"))
            android_games = coll;
        else if (name == QLatin1String("android") || short_name == QLatin1String("android"))
            android = coll;
    }
    const bool is_game = kind == QLatin1String("Game");
    model::Collection* const target = (mergeAndroid() || !is_game) ? android : android_games;
    if (!target)
        return false;

    // the section tags, as the library rules set them
    QStringList& tags = game->tagList();
    QStringList& genres = game->genreList();
    for (const QString& other : { QStringLiteral("Game"), QStringLiteral("Emulator"), QStringLiteral("Application") }) {
        tags.removeAll(other);
        genres.removeAll(other);
    }
    tags.append(kind);
    if (!is_game)
        genres.append(kind);

    // into the target collection, A to Z; out of the other Android one
    model::Collection* const other = (target == android) ? android_games : android;
    if (other && other->gameList()->indexOf(game) >= 0) {
        std::vector<model::Game*> rest;
        for (model::Game* const g : other->gameList()->entries()) {
            if (g != game)
                rest.push_back(g);
        }
        other->gameList()->update(std::move(rest));
    }
    std::vector<model::Game*> games = target->gameList()->entries();
    if (std::find(games.cbegin(), games.cend(), game) == games.cend())
        games.push_back(game);
    std::stable_sort(games.begin(), games.end(), [](model::Game* a, model::Game* b) {
        return a->title().compare(b->title(), Qt::CaseInsensitive) < 0;
    });
    // a new list even when only the tags changed: themes read them again
    target->gameList()->update(std::move(games));

    std::vector<model::Collection*> colls;
    for (model::Collection* const coll : game->collectionsModel()->entries()) {
        if (coll != other && coll != target)
            colls.push_back(coll);
    }
    colls.push_back(target);
    std::sort(colls.begin(), colls.end(), model::sort_collections);
    game->collectionsModel()->update(std::move(colls));
    return true;
}

QVariantMap Settings::metadataLocation(const QString& collection_name, const QString& game_path) const
{
#ifdef WITH_COMPAT_ESDE
    const providers::esde::MetadataLocation loc = providers::esde::metadata_location(collection_name, game_path);
    return QVariantMap {
        { QStringLiteral("file"), loc.file },
        { QStringLiteral("isImport"), loc.is_import },
        { QStringLiteral("isNew"), loc.is_new },
    };
#else
    Q_UNUSED(collection_name);
    Q_UNUSED(game_path);
    return {};
#endif
}

namespace {
void apply_scraped(model::Game& game, const QVariantMap& changes);
} // namespace

QString Settings::saveGameMetadata(const QString& collection_name, const QString& game_path,
                                   const QString& game_title, const QVariantMap& changes, QObject* game_obj)
{
#ifdef WITH_COMPAT_ESDE
    const QString error = providers::esde::save_game_metadata(collection_name, game_path, game_title, changes);
    // the loaded game shows it right away, in every theme, without a read
    auto* const game = qobject_cast<model::Game*>(game_obj);
    if (error.isEmpty() && game) {
        apply_scraped(*game, changes);
        // art you removed: off the loaded game too
        const QStringList hidden = changes.value(QStringLiteral("x-pegasusx-hidden-art")).toStringList();
        if (!hidden.isEmpty()) {
            game->assetsMut().remove_listed(hidden);
            // which of an Android app's art is yours, without the removed
            if (providers::library::mark_user_art(*game))
                game->notifyExtraChanged();
        }
    }
    return error;
#else
    Q_UNUSED(game_obj);
    Q_UNUSED(collection_name);
    Q_UNUSED(game_path);
    Q_UNUSED(game_title);
    Q_UNUSED(changes);
    return QStringLiteral("Not supported on this platform");
#endif
}

QVariantMap Settings::saveGamesGenres(const QVariantList& games)
{
    int saved = 0;
    QStringList errors;
#ifdef WITH_COMPAT_ESDE
    // per collection, in the order first met: the edits and their games
    QStringList order;
    QHash<QString, std::vector<providers::esde::GameEdit>> edits;
    QHash<QString, std::vector<std::pair<model::Game*, QStringList>>> loaded;
    for (const QVariant& item : games) {
        const QVariantMap map = item.toMap();
        const QString coll = map.value(QStringLiteral("coll")).toString();
        const QString path = map.value(QStringLiteral("path")).toString();
        if (coll.isEmpty() || path.isEmpty())
            continue;
        const QStringList genres = map.value(QStringLiteral("genre")).toStringList();
        if (!edits.contains(coll))
            order.append(coll);
        edits[coll].push_back({ path, map.value(QStringLiteral("title")).toString(),
                                QVariantMap { { QStringLiteral("genre"), genres } } });
        auto* const game = qobject_cast<model::Game*>(map.value(QStringLiteral("obj")).value<QObject*>());
        if (game)
            loaded[coll].emplace_back(game, genres);
    }
    for (const QString& coll : order) {
        const QString error = providers::esde::save_games_metadata(coll, edits.value(coll), true, QStringLiteral("edit"));
        if (!error.isEmpty()) {
            errors.append(error);
            continue;
        }
        saved += static_cast<int>(edits.value(coll).size());
        // the loaded games show it right away, as a game's own save does
        for (const auto& entry : loaded.value(coll))
            apply_scraped(*entry.first, QVariantMap { { QStringLiteral("genre"), entry.second } });
    }
#else
    Q_UNUSED(games);
    errors.append(QStringLiteral("Not supported on this platform"));
#endif
    return QVariantMap {
        { QStringLiteral("saved"), saved },
        { QStringLiteral("error"), errors.join(QLatin1Char('\n')) },
    };
}

QString Settings::saveCollectionMetadata(const QString& collection_name, const QVariantMap& changes)
{
#ifdef WITH_COMPAT_ESDE
    return providers::esde::save_collection_metadata(collection_name, changes);
#else
    Q_UNUSED(collection_name);
    Q_UNUSED(changes);
    return QStringLiteral("Not supported on this platform");
#endif
}

QVariantMap Settings::collectionDetails(const QString& collection_name) const
{
#ifdef WITH_COMPAT_ESDE
    const providers::esde::CollectionDetails d = providers::esde::collection_details(collection_name);
    return QVariantMap {
        { QStringLiteral("shortname"), d.short_name },
        { QStringLiteral("extensions"), d.extensions },
        { QStringLiteral("launch"), d.launch },
        { QStringLiteral("defaultLabel"), d.default_label },
        { QStringLiteral("defaultCommand"), d.default_command },
        { QStringLiteral("romRoot"), d.rom_root },
    };
#else
    Q_UNUSED(collection_name);
    return {};
#endif
}

QVariantList Settings::emulatorChoices(const QString& collection_name, const QString& short_name,
                                       const QString& rom_root) const
{
    QVariantList out;
#ifdef WITH_COMPAT_ESDE
    for (const auto& c : providers::esde::collection_choices(collection_name, short_name, rom_root)) {
        out.append(QVariantMap {
            { QStringLiteral("label"), c.label },
            { QStringLiteral("command"), c.command },
            { QStringLiteral("installed"), c.installed },
            { QStringLiteral("recommended"), c.recommended },
            { QStringLiteral("retroarch"), c.retroarch },
            { QStringLiteral("custom"), c.custom },
        });
    }
#else
    Q_UNUSED(collection_name);
    Q_UNUSED(short_name);
    Q_UNUSED(rom_root);
#endif
    return out;
}

QString Settings::saveCustomEmulator(const QString& collection_name, const QString& short_name,
                                     const QString& label, const QString& command, bool remove)
{
#ifdef WITH_COMPAT_ESDE
    return providers::esde::save_custom_emulator(collection_name, short_name, label.simplified(), command.simplified(), remove);
#else
    Q_UNUSED(collection_name); Q_UNUSED(short_name); Q_UNUSED(label); Q_UNUSED(command); Q_UNUSED(remove);
    return {};
#endif
}

namespace {
const QString SCRAPER_GROUP = QStringLiteral("scraper/");

QVariantMap scraper_defaults()
{
    return QVariantMap {
        { QStringLiteral("source"), QStringLiteral("screenscraper") },
        { QStringLiteral("games"), QStringLiteral("all") },
        { QStringLiteral("systems"), QStringList() },
        // Pegasus X: the LaunchBox platforms the Android collections are also
        // compared with (saved by Update LaunchboxDB; Scraper > Accounts)
        { QStringLiteral("androidExtra"), QStringList() },
        { QStringLiteral("ssUser"), QString() },
        { QStringLiteral("ssPassword"), QString() },
        { QStringLiteral("ssUse"), true },
        // what to get
        { QStringLiteral("getNames"), true },
        { QStringLiteral("getRatings"), true },
        { QStringLiteral("getDetails"), true },
        { QStringLiteral("getVideos"), true },
        { QStringLiteral("getScreenshots"), true },
        { QStringLiteral("getTitlescreens"), true },
        { QStringLiteral("getCovers"), true },
        { QStringLiteral("getBackcovers"), true },
        { QStringLiteral("getBox3d"), true },
        { QStringLiteral("getPhysical"), true },
        { QStringLiteral("getFanart"), true },
        { QStringLiteral("getLogos"), true },
        { QStringLiteral("getMiximages"), true },
        { QStringLiteral("getManuals"), true },
        // Pegasus X: ESRB content descriptors from IGDB, through the Pegasus X
        // server (no key, no login): off unless turned on
        { QStringLiteral("getEsrbDescriptors"), false },
        { QStringLiteral("esrbServer"), scraper::esrb::default_server() },
        // (games the server had nothing for are remembered and skipped; on: asked again)
        { QStringLiteral("esrbRetryNothing"), false },
        // miximages, made on the device: their options
        { QStringLiteral("mixOverwrite"), true },
        { QStringLiteral("mixResolution"), QStringLiteral("1280x960") },
        { QStringLiteral("mixFormat"), QStringLiteral("png") },
        { QStringLiteral("mixHorizontalFit"), QStringLiteral("crop") },
        { QStringLiteral("mixVerticalFit"), QStringLiteral("contain") },
        { QStringLiteral("mixThreshold"), QStringLiteral("high") },
        { QStringLiteral("mixBlankColor"), QStringLiteral("black") },
        { QStringLiteral("mixScaling"), QStringLiteral("sharp") },
        { QStringLiteral("mixBoxSize"), QStringLiteral("medium") },
        { QStringLiteral("mixPhysicalSize"), QStringLiteral("medium") },
        { QStringLiteral("mixRemoveLetterboxes"), true },
        { QStringLiteral("mixRemovePillarboxes"), true },
        { QStringLiteral("mixRotateBoxes"), true },
        { QStringLiteral("mixIncludeMarquee"), true },
        { QStringLiteral("mixIncludeBox"), true },
        { QStringLiteral("mixCoverFallback"), true },
        { QStringLiteral("mixIncludePhysical"), true },
        // other
        { QStringLiteral("region"), QStringLiteral("us") },
        { QStringLiteral("language"), QStringLiteral("en") },
        { QStringLiteral("retries"), 3 },
        { QStringLiteral("retryDelay"), 3 },
        { QStringLiteral("hashMaxMiB"), 800 },
        { QStringLiteral("overwrite"), false },
        { QStringLiteral("useHashes"), true },
        // keyless sources: who the game is by its checksum (Hasheous), free
        // boxes/screenshots/title screens (libretro), and how sure a match
        // found by name has to be (0-100) to be used without asking
        { QStringLiteral("useHasheous"), true },
        { QStringLiteral("useLibretro"), true },
        { QStringLiteral("useLaunchBox"), true },
        { QStringLiteral("launchboxFill"), true },
        { QStringLiteral("getBanners"), true },
        { QStringLiteral("getSpines"), true },
        { QStringLiteral("minMatch"), 60 },
        { QStringLiteral("useMetadataNames"), true },
        { QStringLiteral("interactive"), false },
        { QStringLiteral("autoAcceptSingle"), true },
        // pictures: biggest size kept (ES-DE: 2560x1440, logos 1000x600), and
        // empty borders trimmed (off, logos, all)
        { QStringLiteral("imageMaxSize"), QStringLiteral("2560") },
        { QStringLiteral("trimBorders"), QStringLiteral("off") },
        // fan art kept 16:9 (as ScreenScraper's): banners onto a blurred background
        { QStringLiteral("fanartFit"), QStringLiteral("original") },
    };
}

QString unmask(const unsigned char* data, int length)
{
    QByteArray out;
    out.reserve(length);
    for (int i = 0; i < length; i++)
        out.append(static_cast<char>(data[i] ^ PEGASUSX_SS_MASK));
    return QString::fromUtf8(out);
}
} // namespace

QVariantMap Settings::scraperSettings() const
{
    const QSettings file(pegasusx_settings_path(), QSettings::IniFormat);
    QVariantMap out = scraper_defaults();
    for (auto it = out.begin(); it != out.end(); ++it) {
        const QVariant saved = file.value(SCRAPER_GROUP + it.key());
        if (!saved.isValid())
            continue;
        // the ini keeps everything as text: back to the default's type
        if (it.value().type() == QVariant::Bool)
            it.value() = saved.toString() == QLatin1String("true") || saved.toString() == QLatin1String("1");
        else if (it.value().type() == QVariant::Int)
            it.value() = saved.toInt();
        else if (it.value().type() == QVariant::StringList)
            it.value() = saved.toStringList();
        else
            it.value() = saved.toString();
    }
    out.insert(QStringLiteral("hasScreenScraper"), scraperHasScreenScraper());
    // the sources on offer: ScreenScraper and LaunchBox (a source from an
    // older build, IGDB or SteamGridDB, becomes LaunchBox); a build without
    // ScreenScraper starts on LaunchBox
    const QString source = out.value(QStringLiteral("source")).toString();
    const bool gone = source != QLatin1String("screenscraper") && source != QLatin1String("launchbox");
    if (gone || (source == QLatin1String("screenscraper") && !scraperHasScreenScraper() && !file.contains(SCRAPER_GROUP + QStringLiteral("source"))))
        out.insert(QStringLiteral("source"), QStringLiteral("launchbox"));
    return out;
}

void Settings::setScraperSetting(const QString& key, const QVariant& value)
{
    QSettings file(pegasusx_settings_path(), QSettings::IniFormat);
    if (value.type() == QVariant::List)
        file.setValue(SCRAPER_GROUP + key, value.toStringList());
    else
        file.setValue(SCRAPER_GROUP + key, value);
}

bool Settings::scraperHasScreenScraper() const
{
    return PEGASUSX_SS_DEVID_LEN > 0 && PEGASUSX_SS_DEVPASSWORD_LEN > 0;
}

void Settings::checkScraperAccounts()
{
    if (!m_netman)
        m_netman = new QNetworkAccessManager(this);
    const QVariantMap settings = scraperSettings();
    auto* const result = new QVariantMap();
    auto* const pending = new int(1);
    const auto finish = [this, result, pending]{
        if (--(*pending) > 0)
            return;
        emit scraperAccountsChecked(*result);
        delete result;
        delete pending;
    };

    // ScreenScraper: what your account allows today
    const QString user = settings.value(QStringLiteral("ssUser")).toString();
    if (!scraperHasScreenScraper()) {
        result->insert(QStringLiteral("ss"), tr("Not in this build yet (the app's developer login is missing)"));
        result->insert(QStringLiteral("ssOk"), false);
        finish();
    }
    else if (user.isEmpty()) {
        result->insert(QStringLiteral("ss"), tr("Without an account: slower, fewer games a day"));
        result->insert(QStringLiteral("ssOk"), true);
        finish();
    }
    else {
        QUrlQuery query;
        query.addQueryItem(QStringLiteral("devid"), unmask(PEGASUSX_SS_DEVID, PEGASUSX_SS_DEVID_LEN));
        query.addQueryItem(QStringLiteral("devpassword"), unmask(PEGASUSX_SS_DEVPASSWORD, PEGASUSX_SS_DEVPASSWORD_LEN));
        query.addQueryItem(QStringLiteral("softname"), QStringLiteral("PegasusX"));
        query.addQueryItem(QStringLiteral("output"), QStringLiteral("json"));
        query.addQueryItem(QStringLiteral("ssid"), user);
        query.addQueryItem(QStringLiteral("sspassword"), settings.value(QStringLiteral("ssPassword")).toString());
        QUrl url(QStringLiteral("https://api.screenscraper.fr/api2/ssuserInfos.php"));
        url.setQuery(query);
        QNetworkReply* const reply = m_netman->get(QNetworkRequest(url));
        connect(reply, &QNetworkReply::finished, this, [reply, result, finish]{
            const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
            const QByteArray body = reply->readAll();
            reply->deleteLater();
            const QJsonObject info = QJsonDocument::fromJson(body).object()
                .value(QStringLiteral("response")).toObject().value(QStringLiteral("ssuser")).toObject();
            if (!info.isEmpty()) {
                const int max = info.value(QStringLiteral("maxrequestsperday")).toString().toInt();
                const int used = info.value(QStringLiteral("requeststoday")).toString().toInt();
                result->insert(QStringLiteral("ss"), max > 0
                    ? tr("%1 · %2 games left today").arg(info.value(QStringLiteral("id")).toString()).arg(qMax(0, max - used))
                    : info.value(QStringLiteral("id")).toString());
                result->insert(QStringLiteral("ssOk"), true);
            }
            else {
                result->insert(QStringLiteral("ss"), (status == 403 || body.contains("Erreur de login"))
                    ? tr("Wrong username or password")
                    : status == 0 ? tr("No connection") : tr("ScreenScraper is busy or offline (%1)").arg(status));
                result->insert(QStringLiteral("ssOk"), false);
            }
            finish();
        });
    }

}

namespace {
// what a scrape saved, onto the game as it's loaded now
void apply_scraped(model::Game& game, const QVariantMap& changes)
{
    static const QHash<QString, AssetType> kinds {
        { QStringLiteral("assets.box_front"), AssetType::BOX_FRONT },
        { QStringLiteral("assets.box_back"), AssetType::BOX_BACK },
        { QStringLiteral("assets.cartridge"), AssetType::CARTRIDGE },
        { QStringLiteral("assets.screenshot"), AssetType::SCREENSHOT },
        { QStringLiteral("assets.titlescreen"), AssetType::TITLESCREEN },
        { QStringLiteral("assets.background"), AssetType::BACKGROUND },
        { QStringLiteral("assets.logo"), AssetType::LOGO },
        { QStringLiteral("assets.video"), AssetType::VIDEO },
        { QStringLiteral("assets.steam"), AssetType::UI_STEAMGRID },
    };
    bool assets = false, details = false, extra = false;
    for (auto it = changes.cbegin(); it != changes.cend(); ++it) {
        const QString& key = it.key();
        if (kinds.contains(key)) {
            game.assetsMut().set_files(kinds.value(key), it.value().toStringList());
            assets = true;
            continue;
        }
        if (key.startsWith(QLatin1String("x-")))
            extra = true;
        else
            details = true;
        if (key == QLatin1String("x-manual"))
            game.extraMapMut().insert(QStringLiteral("manual"), it.value().toStringList());
        else if (key == QLatin1String("x-pegasusx-hidden-art"))
            game.extraMapMut().insert(QStringLiteral("pegasusx-hidden-art"), it.value().toStringList());
        else if (key == QLatin1String("title"))
            game.setTitle(it.value().toString());
        else if (key == QLatin1String("description"))
            game.setDescription(it.value().toString());
        else if (key == QLatin1String("summary"))
            game.setSummary(it.value().toString());
        // (as the file has them now; shown through Library > Metadata's aliases)
        else if (key == QLatin1String("developer"))
            aliases::set_raw(game, aliases::Developer, it.value().toStringList());
        else if (key == QLatin1String("publisher"))
            aliases::set_raw(game, aliases::Publisher, it.value().toStringList());
        else if (key == QLatin1String("genre"))
            aliases::set_raw(game, aliases::Genre, it.value().toStringList());
        else if (key == QLatin1String("release"))
            game.setReleaseDate(QDate::fromString(it.value().toString().left(10), Qt::ISODate));
        else if (key == QLatin1String("players"))
        {
            // (cleared: 1 and not set, as a game with no players line reads;
            // "1" typed is a value: kept, shown, not scraped over)
            const int count = it.value().toString().trimmed().toInt();
            game.setPlayerCount(qMax(1, count)).setPlayersSet(count >= 1);
        }
        else if (key == QLatin1String("rating"))
            game.setRating(it.value().toString().remove(QLatin1Char('%')).toFloat() / 100.f);
        else if (key.startsWith(QLatin1String("x-")))
            game.extraMapMut().insert(key.mid(2), it.value().toStringList().isEmpty() ? QVariant(QStringList { it.value().toString() }) : it.value());
    }
    // themes bound to the game read again only what changed (a details
    // change can re-sort a theme's lists: not for art or extra fields alone)
    if (assets) {
        game.assetsMut().notifyChanged();
        // which of an Android app's art is yours (pegasusx-user-art)
        if (providers::library::mark_user_art(game))
            extra = true;
    }
    if (details)
        game.notifyDataChanged();
    if (extra)
        game.notifyExtraChanged();
}

// one game for the scraper, with what it has now
scraper::Job make_scraper_job(const model::Collection& coll, model::Game* game, const QString& system, const QString& path)
{
    const auto local = [](const QString& url) {
        return url.startsWith(QLatin1String("file:")) ? QUrl(url).toLocalFile() : url;
    };
    const model::Assets& assets = game->assets();
    const model::Collection* const coll_ptr = &coll;
    scraper::Job job;
    job.collection = coll_ptr->name();
    job.media_folder = coll_ptr->shortName().isEmpty() ? coll_ptr->name() : coll_ptr->shortName();
    job.system = system;
    job.title = game->title();
    job.path = path;
    job.has_description = !game->description().isEmpty() || !game->summary().isEmpty();
    job.has_developer = !game->developerListConst().isEmpty();
    job.has_publisher = !game->publisherListConst().isEmpty();
    job.has_genre = !game->genreListConst().isEmpty();
    job.has_release = game->releaseDate().isValid();
    // the year to tell namesakes apart: the file's name's "(2005)", else the game's release
    {
        static const QRegularExpression rx_year(QStringLiteral("\\((19[7-9][0-9]|20[0-9][0-9])\\)"));
        const auto m = rx_year.match(QFileInfo(path).completeBaseName());
        job.year = m.hasMatch() ? m.captured(1).toInt() : game->releaseDate().isValid() ? game->releaseDate().year() : 0;
    }
    job.has_players = game->hasPlayers();  // ("players: 1" is one: kept unless Overwrite)
    job.has_rating = game->rating() > 0.0f;
    // (x-esrb: any value, one typed by hand too, is kept unless Overwrite)
    job.esrb = game->extraMap().value(QStringLiteral("esrb")).toStringList().join(QString()).trimmed();
    job.has_esrb = !job.esrb.isEmpty();
    // (the ESRB descriptors step: lines it has, one typed by hand too, are kept unless Overwrite)
    job.has_esrb_descriptors = !game->extraMap().value(QStringLiteral("esrb-descriptors")).toStringList().join(QString()).trimmed().isEmpty();
    job.has_esrb_interactive = !game->extraMap().value(QStringLiteral("esrb-interactive")).toStringList().join(QString()).trimmed().isEmpty();
    job.title_is_file_name = !path.startsWith(QLatin1String("android:"))
        && QFileInfo(path).completeBaseName().compare(game->title(), Qt::CaseInsensitive) == 0;
    const std::vector<std::pair<const char*, const QStringList*>> slot_lists {
        { "assets.box_front", &assets.boxFrontList() }, { "assets.box_back", &assets.boxBackList() },
        { "assets.cartridge", &assets.cartridgeList() }, { "assets.screenshot", &assets.screenshotList() },
        { "assets.titlescreen", &assets.titlescreenList() }, { "assets.background", &assets.backgroundList() },
        { "assets.logo", &assets.logoList() }, { "assets.video", &assets.videoList() },
        { "assets.steam", &assets.steamList() }, { "assets.banner", &assets.bannerList() },
    };
    for (const auto& entry : slot_lists) {
        QStringList files_now;
        for (const QString& f : *entry.second) {
            if (!f.startsWith(QLatin1String("image://")))
                files_now.append(local(f));
        }
        job.slot_files.insert(QLatin1String(entry.first), files_now);
        if (QLatin1String(entry.first) == QLatin1String("assets.box_front")) {
            for (const QString& f : files_now) {
                if (pegasus_assets::is_3d_box(f)) job.has_box3d = true;
                else job.has_box2d = true;
            }
        }
    }
    job.hidden_art = game->extraMap().value(QStringLiteral("pegasusx-hidden-art")).toStringList();
    const QVariant manual = game->extraMap().value(QStringLiteral("manual"));
    job.slot_files.insert(QStringLiteral("x-manual"), manual.toStringList());
    return job;
}
} // namespace

QString Settings::startScraper(QObject* collections)
{
    return startScraperWith(collections, false);
}

// ES-DE's offline generator: miximages from the art the games have, for the
// systems picked, nothing downloaded
QString Settings::startMiximageGenerator(QObject* collections)
{
    return startScraperWith(collections, true);
}

// Pegasus X: only the ESRB descriptors step (Content > Get ESRB descriptors
// now), for the games of the systems picked that have an x-esrb letter and
// no x-esrb-descriptors line (Overwrite: every one with a letter). Nothing
// else is scraped.
QString Settings::startEsrbDescriptors(QObject* collections)
{
    if (m_scraper && m_scraper->running())
        return tr("The scraper is already running.");
    const auto* const list = qobject_cast<model::ObjectListModel*>(collections);
    if (!list)
        return tr("No library to scrape.");
    QVariantMap settings = scraperSettings();
    if (!settings.value(QStringLiteral("getEsrbDescriptors")).toBool())
        return tr("Turn on ESRB descriptors first.");
    if (!scraper::esrb::endpoint(settings.value(QStringLiteral("esrbServer")).toString()).isValid())
        return tr("The ESRB server address isn't one it can use (https://...).");
    const QStringList systems = settings.value(QStringLiteral("systems")).toStringList();
    if (systems.isEmpty())
        return tr("Pick the systems first.");
    settings.insert(QStringLiteral("esrbOnly"), true);
    settings.insert(QStringLiteral("interactive"), false);
    const bool overwrite = settings.value(QStringLiteral("overwrite")).toBool();
    std::vector<scraper::Job> jobs;
    QSet<QString> seen;
    const QSet<QString> never = scraper::Scraper::neverScrape();
    for (int i = 0; i < list->count(); i++) {
        auto* const coll = qobject_cast<model::Collection*>(list->get(i));
        if (!coll || !systems.contains(coll->name()))
            continue;
        const QString system = scraper::Scraper::system_of(coll->name(), coll->shortName());
        for (model::Game* const game : coll->gameList()->entries()) {
            const std::vector<model::GameFile*>& files = game->filesModel()->entries();
            if (files.empty())
                continue;
            const QString path = files.front()->path();
            if (seen.contains(path) || never.contains(path))
                continue;
            const QVariantMap& extra = game->extraMap();
            if (extra.value(QStringLiteral("esrb")).toStringList().join(QString()).trimmed().isEmpty())
                continue;
            if (!overwrite && !extra.value(QStringLiteral("esrb-descriptors")).toStringList().join(QString()).trimmed().isEmpty())
                continue;
            seen.insert(path);
            jobs.push_back(make_scraper_job(*coll, game, system, path));
            m_scrape_games.insert(path, game);
        }
    }
    if (jobs.empty())
        return tr("No games to ask: they need an ESRB letter (x-esrb) and no descriptors yet.");
    m_single_game.clear();
    return runScraper(std::move(jobs), settings);
}

// Pegasus X: Scraper > Other settings > Find solid-colour art: the art
// scraped before (Pegasus X's downloaded_media only) looked through, off the
// UI thread; what's placeholder art listed (solidArtScanned), nothing deleted
QString Settings::scanSolidArt()
{
    if (m_solid_scanning)
        return tr("Already looking.");
    const QString art = dataDir();
    if (!QFileInfo(art).isDir())
        return tr("There's no scraped art yet (%1).").arg(art);
    m_solid_scanning = true;
    QtConcurrent::run([this, art]{
        QElapsedTimer since;
        since.start();
        const QVariantList found = solid_art::scan(art, [this, &since](int done, int total) {
            if (since.elapsed() < 200 && done < total)
                return;
            since.restart();
            QMetaObject::invokeMethod(this, [this, done, total]{ emit solidArtProgress(done, total); }, Qt::QueuedConnection);
        });
        QMetaObject::invokeMethod(this, [this, found, art]{
            m_solid_scanning = false;
            Log::info(LOGMSG("Find solid-colour art: %1 placeholder pictures in `%2`").arg(found.size()).arg(art));
            emit solidArtScanned(found);
        }, Qt::QueuedConnection);
    });
    return QString();
}

// ...the ones picked deleted, after you said so: each one only if it's a
// picture inside the art folder and still placeholder art when it's deleted;
// the games' metadata lines that name it lose it (backed up first)
QVariantMap Settings::deleteSolidArt(QObject* collections, const QStringList& paths)
{
    QVariantMap out;
    if (m_scraper && m_scraper->running()) {
        out.insert(QStringLiteral("error"), tr("The scraper is running: try again when it's done."));
        return out;
    }
    const QString art = dataDir();
    QSet<QString> deleted;
    int skipped = 0;
    int removed = 0;
    for (const QString& path : paths) {
        if (!solid_art::inside(art, path) || !solid_art::check_file(path).reject) {
            skipped++;
            Log::info(LOGMSG("Find solid-colour art: kept `%1` (not a placeholder picture in the art folder now)").arg(path));
            continue;
        }
        const QString real = QFileInfo(path).canonicalFilePath();
        if (QFile::remove(path)) {
            removed++;
            deleted.insert(QFileInfo(path).absoluteFilePath());
            deleted.insert(real);
            Log::info(LOGMSG("Find solid-colour art: deleted `%1`").arg(path));
        }
        else {
            skipped++;
        }
    }
    // the games' art lines without them
    int games = 0;
    QStringList errors;
#ifdef WITH_COMPAT_ESDE
    const auto* const list = qobject_cast<model::ObjectListModel*>(collections);
    if (list && !deleted.isEmpty()) {
        const auto local = [](const QString& url) {
            return QFileInfo(url.startsWith(QLatin1String("file:")) ? QUrl(url).toLocalFile() : url).absoluteFilePath();
        };
        for (int i = 0; i < list->count(); i++) {
            auto* const coll = qobject_cast<model::Collection*>(list->get(i));
            if (!coll)
                continue;
            std::vector<providers::esde::GameEdit> edits;
            std::vector<std::pair<model::Game*, QVariantMap>> loaded;
            for (model::Game* const game : coll->gameList()->entries()) {
                const std::vector<model::GameFile*>& files = game->filesModel()->entries();
                if (files.empty())
                    continue;
                const model::Assets& assets = game->assets();
                const std::vector<std::pair<const char*, const QStringList*>> art_lists {
                    { "assets.box_front", &assets.boxFrontList() }, { "assets.box_back", &assets.boxBackList() },
                    { "assets.cartridge", &assets.cartridgeList() }, { "assets.screenshot", &assets.screenshotList() },
                    { "assets.titlescreen", &assets.titlescreenList() }, { "assets.background", &assets.backgroundList() },
                    { "assets.logo", &assets.logoList() }, { "assets.steam", &assets.steamList() },
                    { "assets.banner", &assets.bannerList() },
                };
                QVariantMap changes;
                for (const auto& slot : art_lists) {
                    QStringList kept;
                    bool changed = false;
                    for (const QString& f : *slot.second) {
                        if (!f.startsWith(QLatin1String("image://")) && deleted.contains(local(f)))
                            changed = true;
                        else
                            kept.append(f);
                    }
                    if (changed)
                        changes.insert(QLatin1String(slot.first), kept);
                }
                if (changes.isEmpty())
                    continue;
                providers::esde::GameEdit edit;
                edit.path = files.front()->path();
                edit.title = game->title();
                edit.changes = changes;
                edits.push_back(edit);
                loaded.emplace_back(game, changes);
            }
            if (edits.empty())
                continue;
            const QString error = providers::esde::save_games_metadata(coll->name(), edits, true, QStringLiteral("solid-colour art"));
            if (!error.isEmpty()) {
                errors.append(error);
                continue;
            }
            games += static_cast<int>(edits.size());
            for (const auto& entry : loaded)
                apply_scraped(*entry.first, entry.second);
        }
    }
#else
    Q_UNUSED(collections);
#endif
    out.insert(QStringLiteral("deleted"), removed);
    out.insert(QStringLiteral("skipped"), skipped);
    out.insert(QStringLiteral("games"), games);
    out.insert(QStringLiteral("error"), errors.join(QStringLiteral("; ")));
    Log::info(LOGMSG("Find solid-colour art: %1 deleted, %2 kept, %3 games' metadata updated%4")
              .arg(removed).arg(skipped).arg(games)
              .arg(errors.isEmpty() ? QString() : QStringLiteral(": ") + errors.join(QStringLiteral("; "))));
    return out;
}

QStringList Settings::esrbNothingPaths() const
{
    return scraper::esrb::load_nothing(scraper::esrb::nothing_path()).keys();
}

QString Settings::scrapeCollection(QObject* collections, const QString& collection_name, const QString& filter)
{
    QVariantMap overrides;
    overrides.insert(QStringLiteral("systems"), QStringList { collection_name });
    overrides.insert(QStringLiteral("games"), filter == QLatin1String("missing") ? QStringLiteral("missing") : QStringLiteral("all"));
    overrides.insert(QStringLiteral("overwrite"), filter == QLatin1String("replace"));
    // one collection: in the background, no questions (unsure games go to Needs your check)
    overrides.insert(QStringLiteral("interactive"), false);
    overrides.insert(QStringLiteral("reviewQueue"), true);
    return startScraperWith(collections, false, overrides);
}

QString Settings::startScraperWith(QObject* collections, bool offline, const QVariantMap& overrides)
{
    if (m_scraper && m_scraper->running())
        return tr("The scraper is already running.");
    const auto* const list = qobject_cast<model::ObjectListModel*>(collections);
    if (!list)
        return tr("No library to scrape.");
    QVariantMap settings = scraperSettings();
    for (auto it = overrides.cbegin(); it != overrides.cend(); ++it)
        settings.insert(it.key(), it.value());
    const QStringList systems = settings.value(QStringLiteral("systems")).toStringList();
    const QString filter = offline ? QStringLiteral("all") : settings.value(QStringLiteral("games")).toString();
    if (systems.isEmpty())
        return tr("Pick the systems first.");
    if (offline) {
        settings.insert(QStringLiteral("offlineMix"), true);
        settings.insert(QStringLiteral("interactive"), false);
    }
    const QString source = settings.value(QStringLiteral("source")).toString();
    const bool has_ss = scraperHasScreenScraper();
    const bool has_lb = launchBox().ready();
    if (!offline && source == QLatin1String("launchbox") && !has_lb)
        return tr("Download LaunchboxDB in Account settings first.");
    if (!offline && source == QLatin1String("screenscraper") && !has_ss && !has_lb
            && !settings.value(QStringLiteral("useLibretro")).toBool())
        return tr("ScreenScraper isn't in this build yet. Download LaunchboxDB in Account settings.");

    std::vector<scraper::Job> jobs;
    QSet<QString> seen;
    const QSet<QString> never = scraper::Scraper::neverScrape();
    for (int i = 0; i < list->count(); i++) {
        auto* const coll = qobject_cast<model::Collection*>(list->get(i));
        if (!coll || !systems.contains(coll->name()))
            continue;
        const QString system = scraper::Scraper::system_of(coll->name(), coll->shortName());
        for (model::Game* const game : coll->gameList()->entries()) {
            const std::vector<model::GameFile*>& files = game->filesModel()->entries();
            if (files.empty())
                continue;
            const QString path = files.front()->path();
            if (seen.contains(path) || never.contains(path))
                continue;
            const model::Assets& assets = game->assets();
            const bool no_details = game->description().isEmpty() && game->summary().isEmpty() && game->developerListConst().isEmpty();
            const auto real = [](const QStringList& l) {
                for (const QString& f : l) { if (!f.startsWith(QLatin1String("image://"))) return true; }
                return false;
            };
            const bool no_image = !real(assets.boxFrontList()) && assets.screenshotList().isEmpty();
            const bool no_video = assets.videoList().isEmpty();
            // Pegasus X: a game with no x-esrb has a gap too (Details on), so a
            // scrape of what's missing fills it in games scraped before
            const bool no_esrb = settings.value(QStringLiteral("getDetails"), true).toBool()
                && game->extraMap().value(QStringLiteral("esrb")).toStringList().join(QString()).trimmed().isEmpty();
            bool take = true;
            if (filter == QLatin1String("favorites")) take = game->isFavorite();
            else if (filter == QLatin1String("nometadata")) take = no_details;
            else if (filter == QLatin1String("noimage")) take = no_image;
            else if (filter == QLatin1String("novideo")) take = no_video;
            else if (filter == QLatin1String("missing")) take = no_details || no_image || no_video || assets.logoList().isEmpty() || no_esrb;
            if (!take)
                continue;
            seen.insert(path);

            jobs.push_back(make_scraper_job(*coll, game, system, path));
            m_scrape_games.insert(path, game);
        }
    }
    if (jobs.empty())
        return tr("No games to scrape with these settings.");
    m_single_game.clear();
    return runScraper(std::move(jobs), settings);
}

QStringList Settings::scraperLog() const
{
    return m_scraper ? m_scraper->log() : QStringList();
}

QString Settings::scrapeGame(QObject* game_obj, const QString& collection_name, bool overwrite)
{
    if (m_scraper && m_scraper->running())
        return tr("The scraper is already running.");
    auto* const game = qobject_cast<model::Game*>(game_obj);
    if (!game || game->filesModel()->entries().empty())
        return tr("No game to scrape.");
    const model::Collection* coll = nullptr;
    for (model::Collection* const c : game->collectionsModel()->entries()) {
        if (c->name() == collection_name || !coll)
            coll = c;
    }
    if (!coll)
        return tr("No game to scrape.");
    QVariantMap settings = scraperSettings();
    settings.insert(QStringLiteral("overwrite"), overwrite);
    // one game: always shows what it found, to pick and accept
    settings.insert(QStringLiteral("interactive"), true);
    // the test environment scrapes one game by itself: the first match
    if (!qEnvironmentVariable("PEGASUSX_TEST_SCRAPE").isEmpty()) {
        settings.insert(QStringLiteral("interactive"), false);
        settings.insert(QStringLiteral("autoAcceptSingle"), true);
    }
    const QString source = settings.value(QStringLiteral("source")).toString();
    // (with none: libretro's free boxes and screenshots only)
    if (!scraperHasScreenScraper() && !launchBox().ready()
            && !settings.value(QStringLiteral("useLibretro")).toBool())
        return tr("Download LaunchboxDB in Library > Scraper > Account settings first.");
    if (source == QLatin1String("launchbox") && !launchBox().ready())
        return tr("Download LaunchboxDB in Library > Scraper > Account settings first.");
    std::vector<scraper::Job> jobs;
    jobs.push_back(make_scraper_job(*coll, game, scraper::Scraper::system_of(coll->name(), coll->shortName()),
                                    game->filesModel()->entries().front()->path()));
    m_scrape_games.insert(game->filesModel()->entries().front()->path(), game);
    m_single_game = game;  // what it saves shows at once (apply_scraped)
    const QString error = runScraper(std::move(jobs), settings);
    if (!error.isEmpty())
        m_single_game.clear();
    return error;
}

// -- Settings > Library: status, Complete my library, Needs your check ---------

namespace {
bool has_real(const QStringList& files)
{
    for (const QString& f : files) {
        if (!f.startsWith(QLatin1String("image://")))
            return true;
    }
    return false;
}

// what a game misses, of the kinds Complete my library fills
struct Missing {
    bool box = false, shots = false, details = false, fanart = false, videos = false;
};
Missing missing_of(const model::Game& game)
{
    const model::Assets& a = game.assets();
    Missing m;
    m.box = !has_real(a.boxFrontList());
    m.shots = a.screenshotList().isEmpty();
    m.details = game.description().isEmpty() && game.summary().isEmpty();
    m.fanart = a.backgroundList().isEmpty();
    m.videos = a.videoList().isEmpty();
    return m;
}
} // namespace

bool Settings::playtimeUsageAccess() const
{
#ifdef Q_OS_ANDROID
    return ::android::has_usage_access();
#else
    return false;
#endif
}

void Settings::openUsageAccess()
{
#ifdef Q_OS_ANDROID
    ::android::open_usage_access();
#endif
}

QVariantMap Settings::libraryStatus(QObject* collections) const
{
    QVariantMap out;
    const auto* const list = qobject_cast<model::ObjectListModel*>(collections);
    int games = 0, box = 0, shots = 0, details = 0, fanart = 0, videos = 0, any = 0;
    QVariantMap per_coll;
    QSet<QString> seen;
    const QSet<QString> never = scraper::Scraper::neverScrape();
    for (int i = 0; list && i < list->count(); i++) {
        auto* const coll = qobject_cast<model::Collection*>(list->get(i));
        if (!coll)
            continue;
        int coll_missing = 0;
        for (model::Game* const game : coll->gameList()->entries()) {
            const std::vector<model::GameFile*>& files = game->filesModel()->entries();
            const QString path = files.empty() ? QString() : files.front()->path();
            const Missing m = missing_of(*game);
            const bool art_missing = m.box || m.shots;
            if (art_missing && !never.contains(path))
                coll_missing++;
            if (path.isEmpty() || seen.contains(path))
                continue;
            seen.insert(path);
            games++;
            if (never.contains(path))
                continue;
            box += m.box;
            shots += m.shots;
            details += m.details;
            fanart += m.fanart;
            videos += m.videos;
            any += (m.box || m.shots || m.details);
        }
        per_coll.insert(coll->name(), coll_missing);
    }
    const QVariantMap settings = scraperSettings();
    out.insert(QStringLiteral("games"), games);
    out.insert(QStringLiteral("box"), box);
    out.insert(QStringLiteral("shots"), shots);
    out.insert(QStringLiteral("details"), details);
    out.insert(QStringLiteral("fanart"), fanart);
    out.insert(QStringLiteral("videos"), videos);
    out.insert(QStringLiteral("any"), any);
    out.insert(QStringLiteral("collections"), per_coll);
    out.insert(QStringLiteral("review"), scraper::Scraper::reviewList().size());
    out.insert(QStringLiteral("ss"), scraperHasScreenScraper());
    out.insert(QStringLiteral("launchbox"), launchBox().ready());
    return out;
}

QVariantMap Settings::libraryHousekeeping() const
{
    const auto size = providers::gamedir::backup_size();
    QString data = dataDir();
    if (data.isEmpty())
        data = paths::writableConfigDir() + QStringLiteral("/downloaded_media");
    const providers::gamedir::Cleanup gone = providers::gamedir::clean_up(data, true);
    return QVariantMap {
        { QStringLiteral("backupFiles"), size.first },
        { QStringLiteral("backupMB"), static_cast<double>(size.second) / 1048576.0 },
        { QStringLiteral("goneGames"), gone.games },
        { QStringLiteral("goneFiles"), gone.files },
        { QStringLiteral("goneTitles"), QVariant(gone.titles.mid(0, 20)) },
    };
}

void Settings::requestLibraryHousekeeping()
{
    QtConcurrent::run([this]{
        const QVariantMap out = libraryHousekeeping();
        QMetaObject::invokeMethod(this, [this, out]{ emit libraryHousekeepingReady(out); }, Qt::QueuedConnection);
    });
}

int Settings::clearBackups()
{
    return providers::gamedir::clear_backups();
}

QVariantMap Settings::cleanUpGoneGames()
{
    QString data = dataDir();
    if (data.isEmpty())
        data = paths::writableConfigDir() + QStringLiteral("/downloaded_media");
    const providers::gamedir::Cleanup done = providers::gamedir::clean_up(data, false);
    if (done.games > 0 && done.error.isEmpty())
        reloadLibrary();
    return QVariantMap {
        { QStringLiteral("games"), done.games },
        { QStringLiteral("files"), done.files },
        { QStringLiteral("error"), done.error },
    };
}

QString Settings::completeLibrary(QObject* collections, const QVariantMap& what)
{
    if (m_scraper && m_scraper->running())
        return tr("The scraper is already running.");
    const auto* const list = qobject_cast<model::ObjectListModel*>(collections);
    if (!list)
        return tr("No library to scrape.");
    const bool want_box = what.value(QStringLiteral("boxes")).toBool();
    const bool want_shots = what.value(QStringLiteral("shots")).toBool();
    const bool want_details = what.value(QStringLiteral("details")).toBool();
    const bool want_fanart = what.value(QStringLiteral("fanart")).toBool();
    const bool want_videos = what.value(QStringLiteral("videos")).toBool();
    if (!want_box && !want_shots && !want_details && !want_fanart && !want_videos)
        return tr("Tick what to fill first.");

    QVariantMap settings = scraperSettings();
    const bool has_ss = scraperHasScreenScraper();
    // only what's empty, nothing asked: what it isn't sure about waits in Needs your check
    settings.insert(QStringLiteral("overwrite"), false);
    settings.insert(QStringLiteral("interactive"), false);
    settings.insert(QStringLiteral("reviewQueue"), true);
    settings.insert(QStringLiteral("getNames"), false);
    settings.insert(QStringLiteral("getCovers"), want_box);
    settings.insert(QStringLiteral("getScreenshots"), want_shots);
    settings.insert(QStringLiteral("getTitlescreens"), want_shots);
    settings.insert(QStringLiteral("getDetails"), want_details);
    settings.insert(QStringLiteral("getRatings"), want_details);
    settings.insert(QStringLiteral("getFanart"), want_fanart);
    settings.insert(QStringLiteral("getLogos"), want_fanart);
    settings.insert(QStringLiteral("getVideos"), want_videos);
    settings.insert(QStringLiteral("getManuals"), want_videos);
    settings.insert(QStringLiteral("getBackcovers"), false);
    settings.insert(QStringLiteral("getPhysical"), false);
    const bool has_lb = launchBox().ready();
    if (!has_ss && !has_lb && !settings.value(QStringLiteral("useLibretro")).toBool())
        return tr("Download LaunchboxDB in Scraper > Account settings first.");

    std::vector<scraper::Job> jobs;
    QSet<QString> seen;
    const QSet<QString> never = scraper::Scraper::neverScrape();
    for (int i = 0; i < list->count(); i++) {
        auto* const coll = qobject_cast<model::Collection*>(list->get(i));
        if (!coll)
            continue;
        const QString system = scraper::Scraper::system_of(coll->name(), coll->shortName());
        // no source for this system: nothing could be found
        if (!has_ss && !scraper::Scraper::hasFreeArt(system)
                && !(has_lb && launchBox().hasSystem(system)))
            continue;
        for (model::Game* const game : coll->gameList()->entries()) {
            const std::vector<model::GameFile*>& files = game->filesModel()->entries();
            if (files.empty())
                continue;
            const QString path = files.front()->path();
            if (seen.contains(path) || never.contains(path))
                continue;
            const Missing m = missing_of(*game);
            const bool take = (want_box && m.box) || (want_shots && m.shots) || (want_details && m.details)
                           || (want_fanart && m.fanart) || (want_videos && m.videos);
            if (!take)
                continue;
            seen.insert(path);
            jobs.push_back(make_scraper_job(*coll, game, system, path));
            m_scrape_games.insert(path, game);
        }
    }
    if (jobs.empty())
        return tr("Nothing is missing.");
    m_single_game.clear();
    return runScraper(std::move(jobs), settings);
}

QVariantList Settings::reviewList() const
{
    return scraper::Scraper::reviewList();
}

QString Settings::reviewScrape(QObject* collections, const QString& path, const QString& mode, int launchbox_id,
                               const QString& launchbox_platform)
{
    if (m_scraper && m_scraper->running())
        return tr("The scraper is already running.");
    const auto* const list = qobject_cast<model::ObjectListModel*>(collections);
    model::Game* found = nullptr;
    const model::Collection* found_coll = nullptr;
    for (int i = 0; list && i < list->count() && !found; i++) {
        auto* const coll = qobject_cast<model::Collection*>(list->get(i));
        if (!coll)
            continue;
        for (model::Game* const game : coll->gameList()->entries()) {
            const std::vector<model::GameFile*>& files = game->filesModel()->entries();
            if (!files.empty() && files.front()->path() == path) {
                found = game;
                found_coll = coll;
                break;
            }
        }
    }
    if (!found)
        return tr("This game isn't in the library any more.");
    QVariantMap settings = scraperSettings();
    settings.insert(QStringLiteral("overwrite"), false);
    settings.insert(QStringLiteral("reviewQueue"), true);
    settings.insert(QStringLiteral("interactive"), mode == QLatin1String("choose"));
    // "use": the LaunchBox match it found, no questions asked
    if (mode == QLatin1String("use") && launchbox_id > 0 && launchBox().ready())
        settings.insert(QStringLiteral("source"), QStringLiteral("launchbox"));
    scraper::Job job = make_scraper_job(*found_coll, found,
        scraper::Scraper::system_of(found_coll->name(), found_coll->shortName()), path);
    m_scrape_games.insert(path, found);
    if (mode == QLatin1String("use")) {
        job.launchbox_id = launchbox_id;
        job.launchbox_platform = launchbox_platform;  // a system you searched (else the system's own)
    }
    std::vector<scraper::Job> jobs;
    jobs.push_back(std::move(job));
    m_single_game = found;
    const QString error = runScraper(std::move(jobs), settings);
    if (!error.isEmpty())
        m_single_game.clear();
    return error;
}

void Settings::setNeverScrape(const QString& path, const QString& title, bool never)
{
    scraper::Scraper::setNeverScrape(path, title, never);
}

// -- Pegasus X: RetroAchievements ------------------------------------------------

namespace {
const QString RA_GROUP = QStringLiteral("retroachievements/");
// a game's x-ra-* fields as loaded (extra["ra-id"]...): "" when not there
QString ra_extra(const model::Game& game, const char* key)
{
    const QVariant v = game.extraMap().value(QLatin1String(key));
    const QStringList list = v.toStringList();
    return list.isEmpty() ? v.toString() : list.first();
}
/// on RA with achievements, but RA doesn't support this file (from the
/// match's stored fields: the count on the RetroAchievements page and its
/// Need another version list both go by this)
bool ra_needs_other_version(const model::Game& game)
{
    return ra_extra(game, "ra-id").toInt() > 0
        && ra_extra(game, "ra-achievements").toInt() > 0
        && ra_extra(game, "ra-version") == QLatin1String("wrong");
}
} // namespace

scraper::RetroAchievements& Settings::ra()
{
    if (!m_ra) {
        m_ra = new scraper::RetroAchievements(this);
        connect(m_ra, &scraper::RetroAchievements::progress, this, &Settings::raProgress);
        connect(m_ra, &scraper::RetroAchievements::loginChecked, this, &Settings::raLoginChecked);
        // every game written: the loaded game takes its x-ra-* fields in
        // place (themes see game.extra["ra-id"]... at once, no library read)
        connect(m_ra, &scraper::RetroAchievements::gameWritten, this, [this](const QString& path, const QVariantMap& changes){
            const QPointer<model::Game> game = m_ra_games.value(path);
            if (game)
                apply_scraped(*game, changes);
        });
        connect(m_ra, &scraper::RetroAchievements::finished, this, [this](QVariantMap result){
            m_ra_quiet = false;
            m_ra_games.clear();
            emit raFinished(result);
        });
    }
    return *m_ra;
}

QVariantMap Settings::raSettings() const
{
    const QSettings file(pegasusx_settings_path(), QSettings::IniFormat);
    return QVariantMap {
        { QStringLiteral("user"), file.value(RA_GROUP + QStringLiteral("user")).toString() },
        { QStringLiteral("key"), file.value(RA_GROUP + QStringLiteral("key")).toString() },
        { QStringLiteral("icons"), file.value(RA_GROUP + QStringLiteral("icons"), true).toBool() },
        { QStringLiteral("autoRefresh"), file.value(RA_GROUP + QStringLiteral("autoRefresh"), true).toBool() },
    };
}

void Settings::setRaSetting(const QString& key, const QVariant& value)
{
    QSettings file(pegasusx_settings_path(), QSettings::IniFormat);
    file.setValue(RA_GROUP + key, value);
}

void Settings::raCheckLogin()
{
    const QVariantMap s = raSettings();
    ra().checkLogin(s.value(QStringLiteral("user")).toString(), s.value(QStringLiteral("key")).toString());
}

QVariantMap Settings::raState() const
{
    return m_ra ? m_ra->state() : QVariantMap { { QStringLiteral("running"), false } };
}

void Settings::raStop()
{
    if (m_ra)
        m_ra->stop();
}

QVariantMap Settings::gameExtraFields(const QString& collection_name, const QString& game_path, const QString& prefix) const
{
#ifdef WITH_COMPAT_ESDE
    return providers::esde::game_extra_fields(collection_name, game_path, prefix);
#else
    Q_UNUSED(collection_name); Q_UNUSED(game_path); Q_UNUSED(prefix);
    return {};
#endif
}

void Settings::raForgetLists()
{
    QDir dir(scraper::RetroAchievements::dir());
    for (const QString& name : dir.entryList({ QStringLiteral("console-*.json") }, QDir::Files))
        dir.remove(name);
}

QString Settings::raMatch(QObject* collections, bool only_new)
{
    return raStart(collections, only_new, false, nullptr, QString());
}

QString Settings::raRefreshProgress(QObject* collections)
{
    return raStart(collections, false, true, nullptr, QString());
}

QString Settings::raCheckGame(QObject* game_obj, const QString& collection_name)
{
    auto* const game = qobject_cast<model::Game*>(game_obj);
    if (!game)
        return tr("No game to check.");
    return raStart(nullptr, false, false, game, collection_name);
}

QString Settings::raMatchCollection(QObject* collections, const QString& collection_name)
{
    return raStart(collections, false, false, nullptr, QString(), collection_name);
}

namespace {
const model::Collection* collection_of(model::Game& game, const QString& name)
{
    const model::Collection* coll = nullptr;
    for (model::Collection* const c : game.collectionsModel()->entries()) {
        if (c->name() == name || !coll)
            coll = c;
    }
    return coll;
}
} // namespace

int Settings::raConsoleOf(QObject* game_obj, const QString& collection_name) const
{
    auto* const game = qobject_cast<model::Game*>(game_obj);
    if (!game)
        return 0;
    const model::Collection* const coll = collection_of(*game, collection_name);
    return coll ? scraper::RetroAchievements::console_for(scraper::Scraper::system_of(coll->name(), coll->shortName())) : 0;
}

void Settings::raLoadHashes(QObject* game_obj)
{
    auto* const game = qobject_cast<model::Game*>(game_obj);
    const int id = game ? ra_extra(*game, "ra-id").toInt() : 0;
    if (id <= 0) {
        emit raHashesReady(id, {}, tr("Not matched with RetroAchievements."));
        return;
    }
    const QVariantMap s = raSettings();
    ra().fetchHashes(id, s.value(QStringLiteral("user")).toString(), s.value(QStringLiteral("key")).toString(),
                     [this, id](QVariantList hashes, QString error){ emit raHashesReady(id, hashes, error); });
}

void Settings::raLoadList(QObject* game, const QString& collection_name)
{
    const int console = raConsoleOf(game, collection_name);
    if (console <= 0) {
        emit raListReady(tr("RetroAchievements has no console for this system."));
        return;
    }
    const QVariantMap s = raSettings();
    ra().fetchList(console, s.value(QStringLiteral("user")).toString(), s.value(QStringLiteral("key")).toString(),
                   [this](QString error){ emit raListReady(error); });
}

QVariantList Settings::raCandidates(QObject* game, const QString& collection_name, const QString& query) const
{
    const int console = raConsoleOf(game, collection_name);
    return console > 0 ? scraper::RetroAchievements::candidates(console, query) : QVariantList();
}

QString Settings::raSetMatch(QObject* game_obj, const QString& collection_name, const QVariantMap& pick)
{
    auto* const game = qobject_cast<model::Game*>(game_obj);
    if (!game || game->filesModel()->entries().empty())
        return tr("No game.");
    const int id = pick.value(QStringLiteral("id")).toInt();
    QVariantMap changes {
        { QStringLiteral("x-ra-id"), QString::number(qMax(0, id)) },
        { QStringLiteral("x-ra-match"), id > 0 ? QStringLiteral("manual") : QStringLiteral("none-manual") },
    };
    if (id > 0) {
        changes.insert(QStringLiteral("x-ra-title"), pick.value(QStringLiteral("title")).toString());
        changes.insert(QStringLiteral("x-ra-achievements"), QString::number(pick.value(QStringLiteral("achievements")).toInt()));
        changes.insert(QStringLiteral("x-ra-points"), QString::number(pick.value(QStringLiteral("points")).toInt()));
    }
    else {
        changes.insert(QStringLiteral("x-ra-title"), QString());
        changes.insert(QStringLiteral("x-ra-achievements"), QString());
        changes.insert(QStringLiteral("x-ra-points"), QString());
    }
    // another game: its progress and icon aren't this one's
    if (ra_extra(*game, "ra-id").toInt() != id) {
        changes.insert(QStringLiteral("x-ra-earned"), QString());
        changes.insert(QStringLiteral("x-ra-earned-hardcore"), QString());
        changes.insert(QStringLiteral("x-ra-icon"), QString());
    }
    const model::Collection* const coll = collection_of(*game, collection_name);
    const QString path = game->filesModel()->entries().front()->path();
    return saveGameMetadata(coll ? coll->name() : collection_name, path, game->title(), changes, game);
}

QString Settings::raStart(QObject* collections, bool only_new, bool progress_only, model::Game* one_game, const QString& one_collection,
                          const QString& only_collection)
{
    if (m_ra && m_ra->running())
        return tr("RetroAchievements is still working.");
    const QVariantMap s = raSettings();
    const QString user = s.value(QStringLiteral("user")).toString().trimmed();
    const QString key = s.value(QStringLiteral("key")).toString().trimmed();
    if (user.isEmpty() || key.isEmpty())
        return tr("Enter your RetroAchievements username and web API key first.");
    std::vector<scraper::RetroAchievements::Job> jobs;
    QSet<QString> seen;
    const auto add = [&](const model::Collection& coll, model::Game* game) {
        const std::vector<model::GameFile*>& files = game->filesModel()->entries();
        if (files.empty())
            return;
        const QString path = files.front()->path();
        if (path.startsWith(QLatin1String("android:")) || seen.contains(path))
            return;
        const int ra_id = ra_extra(*game, "ra-id").toInt();
        const bool checked = !ra_extra(*game, "ra-id").isEmpty();
        // picked by hand: a match keeps it (an explicit check of the game asks again)
        const QString how = ra_extra(*game, "ra-match");
        const bool manual = how == QLatin1String("manual") || how == QLatin1String("none-manual");
        if (progress_only && ra_id <= 0)
            return;
        if (only_new && checked)
            return;
        if (manual && !progress_only && !one_game && ra_id <= 0)
            return;
        seen.insert(path);
        m_ra_games.insert(path, game);
        scraper::RetroAchievements::Job job;
        job.path = path;
        job.title = game->title();
        job.collection = coll.name();
        job.system = scraper::Scraper::system_of(coll.name(), coll.shortName());
        job.ra_id = progress_only ? ra_id : 0;
        if (manual && !progress_only && !one_game) {
            job.ra_id = ra_id;
            job.keep = true;
        }
        jobs.push_back(std::move(job));
    };
    if (one_game) {
        const model::Collection* coll = nullptr;
        for (model::Collection* const c : one_game->collectionsModel()->entries()) {
            if (c->name() == one_collection || !coll)
                coll = c;
        }
        if (!coll)
            return tr("No game to check.");
        add(*coll, one_game);
    }
    else {
        const auto* const list = qobject_cast<model::ObjectListModel*>(collections);
        if (!list)
            return tr("No library.");
        for (int i = 0; i < list->count(); i++) {
            auto* const coll = qobject_cast<model::Collection*>(list->get(i));
            if (!coll || (!only_collection.isEmpty() && coll->name() != only_collection))
                continue;
            for (model::Game* const game : coll->gameList()->entries())
                add(*coll, game);
        }
    }
    if (jobs.empty())
        return progress_only ? tr("No matched games yet: Match my games first.")
             : only_new ? tr("Every game has been checked already.") : tr("No games to check.");
    QString media = dataDir();
    if (media.isEmpty())
        media = paths::writableConfigDir() + QStringLiteral("/downloaded_media");
    ra().start(std::move(jobs), user, key, s.value(QStringLiteral("icons")).toBool(), media, progress_only);
    return {};
}

QVariantList Settings::raWrongVersionGames(QObject* collections) const
{
    // the games raStatus counts as wrongVersion, all systems in one list:
    // what the last match stored, nothing checked or asked here
    QVariantList out;
    const auto* const list = qobject_cast<model::ObjectListModel*>(collections);
    QSet<QString> seen;
    for (int i = 0; list && i < list->count(); i++) {
        auto* const coll = qobject_cast<model::Collection*>(list->get(i));
        if (!coll)
            continue;
        for (model::Game* const game : coll->gameList()->entries()) {
            const std::vector<model::GameFile*>& files = game->filesModel()->entries();
            if (files.empty() || files.front()->path().startsWith(QLatin1String("android:")) || seen.contains(files.front()->path()))
                continue;
            seen.insert(files.front()->path());
            if (!ra_needs_other_version(*game))
                continue;
            out.append(QVariantMap {
                { QStringLiteral("title"), game->title() },
                { QStringLiteral("collection"), coll->name() },
                { QStringLiteral("raTitle"), ra_extra(*game, "ra-title") },
                { QStringLiteral("achievements"), ra_extra(*game, "ra-achievements").toInt() },
                { QStringLiteral("hash"), ra_extra(*game, "ra-hash") },
                { QStringLiteral("game"), QVariant::fromValue(static_cast<QObject*>(game)) },
            });
        }
    }
    std::sort(out.begin(), out.end(), [](const QVariant& a, const QVariant& b) {
        return QString::localeAwareCompare(a.toMap().value(QStringLiteral("title")).toString(),
                                           b.toMap().value(QStringLiteral("title")).toString()) < 0;
    });
    return out;
}

QVariantMap Settings::raStatus(QObject* collections) const
{
    QVariantMap out;
    int games = 0, checked = 0, matched = 0, with = 0, not_found = 0, earned = 0, total = 0, wrong = 0;
    const auto* const list = qobject_cast<model::ObjectListModel*>(collections);
    QSet<QString> seen;
    for (int i = 0; list && i < list->count(); i++) {
        auto* const coll = qobject_cast<model::Collection*>(list->get(i));
        if (!coll)
            continue;
        for (model::Game* const game : coll->gameList()->entries()) {
            const std::vector<model::GameFile*>& files = game->filesModel()->entries();
            if (files.empty() || files.front()->path().startsWith(QLatin1String("android:")) || seen.contains(files.front()->path()))
                continue;
            seen.insert(files.front()->path());
            games++;
            const QString id = ra_extra(*game, "ra-id");
            if (id.isEmpty())
                continue;
            checked++;
            if (id.toInt() <= 0) {
                not_found++;
                continue;
            }
            matched++;
            const int n = ra_extra(*game, "ra-achievements").toInt();
            if (ra_needs_other_version(*game))
                wrong++;
            if (n > 0) {
                with++;
                total += n;
                earned += ra_extra(*game, "ra-earned").toInt();
            }
        }
    }
    out.insert(QStringLiteral("games"), games);
    out.insert(QStringLiteral("checked"), checked);
    out.insert(QStringLiteral("matched"), matched);
    out.insert(QStringLiteral("withAchievements"), with);
    out.insert(QStringLiteral("notFound"), not_found);
    out.insert(QStringLiteral("unsupported"), checked - matched - not_found);
    out.insert(QStringLiteral("earned"), earned);
    out.insert(QStringLiteral("wrongVersion"), wrong);  ///< on RA with achievements, but not this file
    out.insert(QStringLiteral("total"), total);
    // the cached lists
    int lists = 0;
    QDateTime oldest;
    for (const QFileInfo& f : QDir(scraper::RetroAchievements::dir()).entryInfoList({ QStringLiteral("console-*.json") }, QDir::Files)) {
        lists++;
        if (!oldest.isValid() || f.lastModified() < oldest)
            oldest = f.lastModified();
    }
    out.insert(QStringLiteral("lists"), lists);
    out.insert(QStringLiteral("listsDate"), oldest.isValid() ? oldest.toString(QStringLiteral("yyyy-MM-dd")) : QString());
    return out;
}

void Settings::raAfterGame(model::Game* game)
{
    if (!game || !raSettings().value(QStringLiteral("autoRefresh")).toBool())
        return;
    if (ra_extra(*game, "ra-id").toInt() <= 0)
        return;
    if (m_ra && m_ra->running())
        return;
    const model::Collection* coll = game->collectionsModel()->entries().empty() ? nullptr : game->collectionsModel()->entries().front();
    if (!coll)
        return;
    // the game's loaded fields are updated in place when it's written (gameWritten)
    m_ra_quiet = true;
    if (!raStart(nullptr, false, true, game, coll->name()).isEmpty())
        m_ra_quiet = false;
}

scraper::LaunchBoxDb& Settings::launchBox() const
{
    if (!m_launchbox) {
        m_launchbox = new scraper::LaunchBoxDb(const_cast<Settings*>(this));
        connect(m_launchbox, &scraper::LaunchBoxDb::progress, this, &Settings::launchBoxProgress);
        connect(m_launchbox, &scraper::LaunchBoxDb::finished, this, &Settings::launchBoxFinished);
    }
    return *m_launchbox;
}

QVariantMap Settings::launchBoxStatus()
{
    return launchBox().status();
}

void Settings::launchBoxUpdate(QObject* collections, bool force)
{
    QStringList systems;
    const auto* const list = qobject_cast<model::ObjectListModel*>(collections);
    for (int i = 0; list && i < list->count(); i++) {
        auto* const coll = qobject_cast<model::Collection*>(list->get(i));
        if (!coll)
            continue;
        const QString system = scraper::Scraper::system_of(coll->name(), coll->shortName());
        if (!system.isEmpty() && !systems.contains(system))
            systems.append(system);
    }
    // Pegasus X: the extra systems ticked for Android, saved too
    launchBox().update(systems, force, scraperSettings().value(QStringLiteral("androidExtra")).toStringList());
}

void Settings::launchBoxCancel()
{
    launchBox().cancel();
}

QVariantList Settings::launchBoxPlatforms() const
{
    const QVariantMap all = scraper::LaunchBoxDb::all_platforms();
    const QStringList saved = scraper::LaunchBoxDb::saved_platforms();
    QStringList names = all.keys();
    names.sort(Qt::CaseInsensitive);
    QVariantList out;
    for (const QString& name : names) {
        if (name.trimmed().isEmpty())
            continue;
        out.append(QVariantMap {
            { QStringLiteral("name"), name },
            { QStringLiteral("games"), all.value(name).toInt() },
            { QStringLiteral("saved"), saved.contains(name) },
        });
    }
    return out;
}

void Settings::launchBoxAddPlatforms(const QStringList& platforms)
{
    launchBox().update({}, false, platforms);
}

QString Settings::launchBoxRemovePlatform(QObject* collections, const QString& platform)
{
    const auto* const list = qobject_cast<model::ObjectListModel*>(collections);
    for (int i = 0; list && i < list->count(); i++) {
        auto* const coll = qobject_cast<model::Collection*>(list->get(i));
        if (!coll)
            continue;
        const QString system = scraper::Scraper::system_of(coll->name(), coll->shortName());
        if (scraper::LaunchBoxDb::saved_platforms_for(system).contains(platform))
            return tr("%1 stays: your collection %2 uses it.").arg(platform, coll->name());
    }
    if (launchBox().working())
        return tr("LaunchboxDB is busy: try again when it's done.");
    launchBox().remove_platform(platform);
    return {};
}

QVariantList Settings::launchBoxSearchOn(const QString& platform, const QString& name)
{
    QVariantList out;
    for (const scraper::LaunchBoxDb::Game& g : launchBox().candidates_on(platform, name, 15)) {
        QStringList info { g.platform };
        if (g.year > 0)
            info.append(QString::number(g.year));
        out.append(QVariantMap {
            { QStringLiteral("id"), g.id },
            { QStringLiteral("name"), g.name },
            { QStringLiteral("info"), info.join(QStringLiteral(" · ")) },
            { QStringLiteral("score"), g.score },
        });
    }
    return out;
}

QString Settings::runScraper(std::vector<scraper::Job>&& jobs, const QVariantMap& settings)
{
    const bool has_ss = scraperHasScreenScraper();
    QString data = dataDir();
    if (data.isEmpty())
        data = paths::writableConfigDir() + QStringLiteral("/downloaded_media");

    if (!m_scraper) {
        m_scraper = new scraper::Scraper(this);
        m_scraper->setLaunchBox(&launchBox());
        connect(m_scraper, &scraper::Scraper::progress, this, &Settings::scraperProgress);
        // every game saved: the loaded game takes the changes in place, so
        // themes show them at once and the library isn't read again
        connect(m_scraper, &scraper::Scraper::gameSaved, this, [this](const QString& path, const QVariantMap& changes){
            const QPointer<model::Game> game = m_scrape_games.value(path);
            if (game)
                apply_scraped(*game, changes);
            else
                m_scrape_unapplied++;
        });
        connect(m_scraper, &scraper::Scraper::choiceNeeded, this, &Settings::scraperNeedsChoice);
        connect(m_scraper, &scraper::Scraper::thumbReady, this, &Settings::scraperThumb);
        connect(m_scraper, &scraper::Scraper::finished, this, [this](QVariantMap state){
            m_single_game.clear();
            emit scraperFinished(state);
            // the loaded games took what was saved as it went (gameSaved);
            // only a game that isn't loaded any more needs a read
            if (m_scrape_unapplied > 0 && !m_library_open)
                reloadLibrary();
            m_scrape_unapplied = 0;
            m_scrape_games.clear();
        });
    }
    m_scraper->start(std::move(jobs), settings,
                     has_ss ? unmask(PEGASUSX_SS_DEVID, PEGASUSX_SS_DEVID_LEN) : QString(),
                     has_ss ? unmask(PEGASUSX_SS_DEVPASSWORD, PEGASUSX_SS_DEVPASSWORD_LEN) : QString(),
                     data);
    return {};
}

void Settings::stopScraper()
{
    if (m_scraper)
        m_scraper->stop();
}

void Settings::scraperChoose(int index)
{
    if (m_scraper)
        m_scraper->choose(index);
}

void Settings::scraperRefine(const QString& search_name)
{
    if (m_scraper)
        m_scraper->refine(search_name);
}

void Settings::scraperThumbFirst(int index)
{
    if (m_scraper)
        m_scraper->thumbFirst(index);
}

void Settings::scraperSkip()
{
    if (m_scraper)
        m_scraper->skip();
}

QVariantMap Settings::scraperPendingChoice() const
{
    return m_scraper ? m_scraper->pendingChoice() : QVariantMap();
}

QVariantMap Settings::scraperState() const
{
    return m_scraper ? m_scraper->state() : QVariantMap { { QStringLiteral("running"), false } };
}

int Settings::emulatorListAgeDays() const
{
    const QFileInfo finfo(esde_lists_dir() + QStringLiteral("/es_systems.xml"));
    if (!finfo.exists())
        return -1;
    return static_cast<int>(finfo.lastModified().daysTo(QDateTime::currentDateTime()));
}

QString Settings::dataDir() const
{
    const QSettings file(pegasusx_settings_path(), QSettings::IniFormat);
    const QString saved = file.value(QStringLiteral("data/dir")).toString();
    // always <folder>/downloaded_media/<system>/<kind>, laid out like ES-DE's:
    // in the Pegasus X folder, or in the folder picked
    return art_dir_of(saved.isEmpty() ? paths::writableConfigDir() : saved);
}

void Settings::setDataDir(const QString& dir)
{
    QSettings file(pegasusx_settings_path(), QSettings::IniFormat);
    file.setValue(QStringLiteral("data/dir"), dir);
    emit dataDirChanged();
    // art of the old layout in it: into its downloaded_media
    move_media_folder();
}

QString Settings::lastBrowseFolder() const
{
    const QSettings file(pegasusx_settings_path(), QSettings::IniFormat);
    return file.value(QStringLiteral("browse/last")).toString();
}

void Settings::setLastBrowseFolder(const QString& dir)
{
    QSettings file(pegasusx_settings_path(), QSettings::IniFormat);
    file.setValue(QStringLiteral("browse/last"), dir);
    QStringList recent = file.value(QStringLiteral("browse/recent")).toStringList();
    recent.removeAll(dir);
    recent.prepend(dir);
    while (recent.size() > 5)
        recent.removeLast();
    file.setValue(QStringLiteral("browse/recent"), recent);
    emit lastBrowseFolderChanged();
}

QStringList Settings::recentBrowseFolders() const
{
    const QSettings file(pegasusx_settings_path(), QSettings::IniFormat);
    QStringList recent = file.value(QStringLiteral("browse/recent")).toStringList();
    const QString last = file.value(QStringLiteral("browse/last")).toString();
    if (!last.isEmpty() && !recent.contains(last))
        recent.prepend(last);  // from before the list was kept
    return recent;
}

bool Settings::dataDirAsked() const
{
    const QSettings file(pegasusx_settings_path(), QSettings::IniFormat);
    return file.value(QStringLiteral("data/asked"), false).toBool();
}

void Settings::setDataDirAsked(bool value)
{
    QSettings file(pegasusx_settings_path(), QSettings::IniFormat);
    file.setValue(QStringLiteral("data/asked"), value);
    emit dataDirChanged();
}

bool Settings::makeDir(const QString& path) const
{
    return !path.isEmpty() && QDir().mkpath(path);
}

QString Settings::importArt(const QString& source, const QString& collection_name,
                            const QString& kind_folder, const QString& name, const QString& short_name) const
{
    const QString data = dataDir();
    if (data.isEmpty() || source.isEmpty() || !QFileInfo(source).isFile())
        return source;
    const QString clean_data = QDir::cleanPath(data);
    if (QDir::cleanPath(source).startsWith(clean_data + QLatin1Char('/')))
        return source;  // already there

    // names that work on every file system
    const auto safe = [](QString text) {
        static const QRegularExpression rx_bad(QStringLiteral("[\\\\/:*?\"<>|]"));
        text.replace(rx_bad, QStringLiteral("_"));
        return text.trimmed();  // as the scraper names its files
    };
    // media/<system>/<kind>: the collection's short name (as the scraper)
    const QString dir = clean_data + QLatin1Char('/') + safe(short_name.isEmpty() ? collection_name : short_name)
                      + QLatin1Char('/') + safe(kind_folder);
    hide_from_gallery(clean_data);
    if (!QDir().mkpath(dir))
        return source;
    // one file per game and kind, named like the scraper names them (the
    // game's file), written over; older time-stamped copies go. Library's
    // picture views don't cache, so the new picture shows at once.
    const QString base = safe(name);
    const QString ext = QFileInfo(source).suffix();
    const QString target = dir + QLatin1Char('/') + base + (ext.isEmpty() ? QString() : QLatin1Char('.') + ext);
    static const QRegularExpression rx_stamp(QStringLiteral("^~\\d{14}$"));
    for (const QFileInfo& other : QDir(dir).entryInfoList(QDir::Files)) {
        const QString stem = other.completeBaseName();
        const bool same = stem == base || (stem.startsWith(base) && rx_stamp.match(stem.mid(base.length())).hasMatch());
        if (same)
            QFile::remove(other.absoluteFilePath());
    }
    if (!QFile::copy(source, target)) {
        Log::warning(LOGMSG("Could not copy `%1` to `%2`").arg(source, target));
        return source;
    }
    Log::info(LOGMSG("Art copied to `%1`").arg(target));
    return target;
}

QString Settings::firstExistingDir(const QStringList& paths) const
{
    for (const QString& path : paths) {
        if (!path.isEmpty() && QFileInfo(path).isDir())
            return path;
    }
    return {};
}

QStringList Settings::libraryGenres(QObject* all_games) const
{
    return libraryValues(all_games, QStringLiteral("genre"));
}


// -- Library > Metadata ------------------------------------------------------------------------

namespace {
const QStringList& meta_list(const model::Game& game, int field)
{
    return field == aliases::Genre ? game.genreListConst()
        : field == aliases::Publisher ? game.publisherListConst() : game.developerListConst();
}
// the genres Android sorts apps by: not genres here (as Genres always did)
bool meta_skipped(int field, const QString& key)
{
    return field == aliases::Genre && (key == QLatin1String("application") || key == QLatin1String("emulator"));
}
QVariantList meta_counts(const QHash<QString, int>& counts)
{
    std::vector<std::pair<QString, int>> v;
    for (auto it = counts.cbegin(); it != counts.cend(); ++it)
        v.emplace_back(it.key(), it.value());
    std::sort(v.begin(), v.end(), [](const std::pair<QString, int>& a, const std::pair<QString, int>& b) {
        if (a.second != b.second)
            return a.second > b.second;
        return a.first < b.first;
    });
    QVariantList out;
    for (const auto& e : v)
        out.append(QVariantMap { { QStringLiteral("name"), e.first }, { QStringLiteral("count"), e.second } });
    return out;
}
QString meta_coll(const model::Game& game)
{
    const auto& colls = game.collectionsModel()->entries();
    return colls.empty() ? QString() : colls.front()->name();
}
} // namespace

QVariantList Settings::metadataValues(QObject* all_games, const QString& field_name)
{
    QVariantList out;
    const int field = aliases::field_of(field_name);
    const auto* const list = qobject_cast<model::ObjectListModel*>(all_games);
    if (field < 0 || !list)
        return out;
    QElapsedTimer timer;
    timer.start();
    const aliases::Table table = aliases::current();
    std::vector<MetaGroup>& groups = m_meta[field];
    QHash<QString, int>& index = m_meta_index[field];
    QHash<QString, int>& raw_count = m_meta_raw_count[field];
    groups.clear();
    index.clear();
    raw_count.clear();
    const int n = list->count();
    for (int i = 0; i < n; i++) {
        auto* const game = qobject_cast<model::Game*>(list->get(i));
        if (!game)
            continue;
        QSet<QString> seen;
        for (const QString& value : meta_list(*game, field)) {
            const QString name = value.trimmed();
            if (name.isEmpty())
                continue;
            const QString key = aliases::invisible_key(name);
            if (seen.contains(key) || meta_skipped(field, key))
                continue;
            seen.insert(key);
            auto it = index.constFind(key);
            int at = 0;
            if (it == index.cend()) {
                at = static_cast<int>(groups.size());
                index.insert(key, at);
                groups.emplace_back();
                groups.back().key = key;
            }
            else
                at = it.value();
            MetaGroup& g = groups[at];
            g.count++;
            g.spellings[name]++;
            g.games.emplace_back(game, name);
        }
        // the spellings as the files have them, under the value they show as
        QSet<QString> seen_raw;
        for (const QString& raw : aliases::raw_list(*game, field)) {
            const QString r = raw.trimmed();
            if (r.isEmpty() || seen_raw.contains(r))
                continue;
            seen_raw.insert(r);
            raw_count[r]++;
            const QString key = aliases::invisible_key(aliases::shown(table, field, r).trimmed());
            const auto it = index.constFind(key);
            if (it != index.cend())
                groups[it.value()].raws[r]++;
        }
    }
    for (MetaGroup& g : groups) {
        // the name: its most used spelling (the same: A to Z)
        int best = -1;
        for (auto it = g.spellings.cbegin(); it != g.spellings.cend(); ++it) {
            if (it.value() > best || (it.value() == best && it.key() < g.name)) {
                best = it.value();
                g.name = it.key();
            }
        }
    }
    std::vector<int> order(groups.size());
    std::iota(order.begin(), order.end(), 0);
    std::sort(order.begin(), order.end(), [&groups](int a, int b) {
        const int c = groups[a].name.toLower().localeAwareCompare(groups[b].name.toLower());
        return c != 0 ? c < 0 : groups[a].name < groups[b].name;
    });
    for (int at : order) {
        const MetaGroup& g = groups[at];
        out.append(QVariantMap {
            { QStringLiteral("key"), g.key },
            { QStringLiteral("name"), g.name },
            { QStringLiteral("count"), g.count },
            { QStringLiteral("spellings"), meta_counts(g.spellings) },
        });
    }
    Log::info(LOGMSG("Metadata: %1 games read for %2s in %3 ms: %4 values")
        .arg(n).arg(field_name).arg(timer.elapsed()).arg(groups.size()));
    return out;
}

QVariantList Settings::metadataGames(const QString& field_name, const QString& key) const
{
    QVariantList out;
    const int field = aliases::field_of(field_name);
    if (field < 0)
        return out;
    const auto it = m_meta_index[field].constFind(key);
    if (it == m_meta_index[field].cend())
        return out;
    const MetaGroup& g = m_meta[field][it.value()];
    std::vector<std::pair<QString, QVariantMap>> rows;
    for (const auto& entry : g.games) {
        if (!entry.first)
            continue;
        const model::Game& game = *entry.first;
        rows.emplace_back(game.title().toLower(), QVariantMap {
            { QStringLiteral("obj"), QVariant::fromValue<QObject*>(entry.first.data()) },
            { QStringLiteral("title"), game.title() },
            { QStringLiteral("coll"), meta_coll(game) },
            { QStringLiteral("spelling"), entry.second },
        });
    }
    std::stable_sort(rows.begin(), rows.end(), [](const std::pair<QString, QVariantMap>& a, const std::pair<QString, QVariantMap>& b) {
        return a.first.localeAwareCompare(b.first) < 0;
    });
    for (auto& r : rows)
        out.append(std::move(r.second));
    return out;
}

void Settings::metadataSuggest(const QString& field_name)
{
    const int field = aliases::field_of(field_name);
    if (field < 0)
        return;
    // the values as read last (names and counts), looked at on another thread
    std::vector<aliases::Value> values;
    QStringList keys;
    for (const MetaGroup& g : m_meta[field]) {
        aliases::Value v;
        v.name = g.name;
        v.count = g.count;
        values.push_back(v);
        keys.append(g.key);
    }
    const int gen = ++m_meta_gen;
    QtConcurrent::run([this, field_name, values, keys, gen]{
        QElapsedTimer timer;
        timer.start();
        const std::vector<aliases::Suggestion> found = aliases::suggest(values);
        QVariantList out;
        for (const aliases::Suggestion& sg : found) {
            QVariantList members;
            for (int i : sg.values) {
                members.append(QVariantMap {
                    { QStringLiteral("key"), keys.at(i) },
                    { QStringLiteral("name"), values[i].name },
                    { QStringLiteral("count"), values[i].count },
                });
            }
            out.append(QVariantMap {
                { QStringLiteral("level"), sg.level },
                { QStringLiteral("games"), sg.games },
                { QStringLiteral("values"), members },
            });
        }
        const int ms = static_cast<int>(timer.elapsed());
        const int n = static_cast<int>(values.size());
        QMetaObject::invokeMethod(this, [this, field_name, out, ms, gen, n]{
            if (gen != m_meta_gen)
                return;  // (another one asked for since)
            Log::info(LOGMSG("Metadata: %1 suggested merges for %2s (%3 values) in %4 ms")
                .arg(out.size()).arg(field_name).arg(n).arg(ms));
            emit metadataSuggested(field_name, out, ms);
        }, Qt::QueuedConnection);
    });
}

QVariantList Settings::metadataMerged(const QString& field_name) const
{
    QVariantList out;
    const int field = aliases::field_of(field_name);
    if (field < 0)
        return out;
    const aliases::Table table = aliases::current();
    QHash<QString, QStringList> by_to;
    for (auto it = table.map[field].cbegin(); it != table.map[field].cend(); ++it)
        by_to[it.value()].append(it.key());
    QStringList tos = by_to.keys();
    std::sort(tos.begin(), tos.end(), [](const QString& a, const QString& b) {
        return a.toLower().localeAwareCompare(b.toLower()) < 0;
    });
    for (const QString& to : tos) {
        QHash<QString, int> counts;
        for (const QString& from : by_to.value(to))
            counts.insert(from, m_meta_raw_count[field].value(from, 0));
        const QString key = aliases::invisible_key(to);
        const auto it = m_meta_index[field].constFind(key);
        out.append(QVariantMap {
            { QStringLiteral("to"), to },
            { QStringLiteral("key"), key },
            { QStringLiteral("from"), meta_counts(counts) },
            { QStringLiteral("games"), it != m_meta_index[field].cend() ? m_meta[field][it.value()].count : 0 },
        });
    }
    return out;
}

namespace {
// the loaded games shown through the aliases as they are now
int meta_reapply(QObject* all_games, const aliases::Table& table)
{
    const auto* const list = qobject_cast<model::ObjectListModel*>(all_games);
    if (!list)
        return 0;
    int changed = 0;
    for (int i = 0; i < list->count(); i++) {
        auto* const game = qobject_cast<model::Game*>(list->get(i));
        if (game && aliases::reapply(*game, table)) {
            game->notifyDataChanged();
            changed++;
        }
    }
    return changed;
}
} // namespace

QVariantMap Settings::metadataMerge(QObject* all_games, const QString& field_name, const QStringList& keys, const QString& to)
{
    const int field = aliases::field_of(field_name);
    if (field < 0)
        return { { QStringLiteral("error"), QStringLiteral("not a field") } };
    // every spelling of these values: as shown, and as the files have them
    QStringList from;
    for (const QString& key : keys) {
        const auto it = m_meta_index[field].constFind(key);
        if (it == m_meta_index[field].cend())
            continue;
        const MetaGroup& g = m_meta[field][it.value()];
        for (auto s = g.spellings.cbegin(); s != g.spellings.cend(); ++s)
            from.append(s.key());
        for (auto r = g.raws.cbegin(); r != g.raws.cend(); ++r)
            from.append(r.key());
    }
    from.removeDuplicates();
    aliases::Table table = aliases::current();
    const QString error = aliases::add(table, field, from, to);
    if (!error.isEmpty()) {
        Log::warning(LOGMSG("Metadata: merge into \"%1\" (%2s) not made: %3").arg(to, field_name, error));
        return { { QStringLiteral("error"), error } };
    }
    if (!aliases::save(aliases::file_path(), table))
        return { { QStringLiteral("error"), QStringLiteral("couldn't save `%1`").arg(aliases::file_path()) } };
    aliases::set_current(table);
    const int games = meta_reapply(all_games, table);
    const QStringList now = aliases::spellings_of(table, field, to.trimmed());
    Log::info(LOGMSG("Metadata: %1s merged: %2 shown as \"%3\" (%4 games show it now); no game file changed")
        .arg(field_name, now.join(QStringLiteral(" | ")), to.trimmed()).arg(games));
    return { { QStringLiteral("error"), QString() }, { QStringLiteral("spellings"), now.size() }, { QStringLiteral("games"), games } };
}

QVariantMap Settings::metadataUndo(QObject* all_games, const QString& field_name, const QString& to)
{
    const int field = aliases::field_of(field_name);
    if (field < 0)
        return { { QStringLiteral("error"), QStringLiteral("not a field") } };
    aliases::Table table = aliases::current();
    const QStringList from = aliases::spellings_of(table, field, to);
    const int n = aliases::remove(table, field, from);
    if (n == 0)
        return { { QStringLiteral("error"), QStringLiteral("nothing to undo") } };
    if (!aliases::save(aliases::file_path(), table))
        return { { QStringLiteral("error"), QStringLiteral("couldn't save `%1`").arg(aliases::file_path()) } };
    aliases::set_current(table);
    const int games = meta_reapply(all_games, table);
    Log::info(LOGMSG("Metadata: %1s merge undone: %2 shown as they are again, not as \"%3\" (%4 games)")
        .arg(field_name, from.join(QStringLiteral(" | ")), to).arg(games));
    return { { QStringLiteral("error"), QString() }, { QStringLiteral("spellings"), n }, { QStringLiteral("games"), games } };
}

QStringList Settings::rawValues(QObject* game_obj, const QString& field_name) const
{
    const auto* const game = qobject_cast<model::Game*>(game_obj);
    const int field = aliases::field_of(field_name);
    return game && field >= 0 ? aliases::raw_list(*game, field) : QStringList();
}

QString Settings::shownValue(const QString& field_name, const QString& spelling) const
{
    return aliases::shown(aliases::current(), aliases::field_of(field_name), spelling);
}


// every distinct genre, developer, publisher or title in the library (`field`),
// for the keyboard's suggestions
QStringList Settings::libraryValues(QObject* all_games, const QString& field) const
{
    QStringList out;
    const auto* const list = qobject_cast<model::ObjectListModel*>(all_games);
    if (!list)
        return out;
    const bool genres = field == QLatin1String("genre");
    const bool developers = field == QLatin1String("developer");
    const bool publishers = field == QLatin1String("publisher");
    const bool titles = field == QLatin1String("title");
    if (!genres && !developers && !publishers && !titles)
        return out;
    QSet<QString> seen;
    for (int i = 0; i < list->count(); i++) {
        const auto* const game = qobject_cast<model::Game*>(list->get(i));
        if (!game)
            continue;
        const QStringList values = titles ? QStringList { game->title() }
            : genres ? game->genreListConst()
            : developers ? game->developerListConst() : game->publisherListConst();
        for (const QString& value : values) {
            const QString key = value.trimmed().toLower();
            if (key.isEmpty() || seen.contains(key))
                continue;
            if (genres && (key == QLatin1String("application") || key == QLatin1String("emulator")))
                continue;
            seen.insert(key);
            out.append(value.trimmed());
        }
    }
    std::sort(out.begin(), out.end(), [](const QString& a, const QString& b) { return a.compare(b, Qt::CaseInsensitive) < 0; });
    return out;
}

QStringList Settings::libraryWords(QObject* all_games)
{
    const auto* const list = qobject_cast<model::ObjectListModel*>(all_games);
    if (!list)
        return {};
    if (m_words_games == list->count())
        return m_words;
    QElapsedTimer timer;
    timer.start();
    // lowered word -> how often, and how it's written most
    struct Word { int count = 0; QHash<QString, int> forms; };
    QHash<QString, Word> words;
    const auto add_text = [&words](const QString& text) {
        int start = -1;
        const int n = text.size();
        for (int i = 0; i <= n; i++) {
            const bool part = i < n && (text[i].isLetterOrNumber() || ((text[i] == QLatin1Char('\'') || text[i] == QLatin1Char('-'))
                                                                       && start >= 0 && i + 1 < n && text[i + 1].isLetter()));
            if (part) {
                if (start < 0)
                    start = i;
                continue;
            }
            if (start >= 0) {
                const QString word = text.mid(start, i - start);
                start = -1;
                bool letters = false;
                for (const QChar c : word) {
                    if (c.isLetter()) { letters = true; break; }
                }
                if (word.size() < 2 || word.size() > 30 || !letters)
                    continue;
                Word& w = words[word.toLower()];
                w.count++;
                w.forms[word]++;
            }
        }
    };
    for (int i = 0; i < list->count(); i++) {
        const auto* const game = qobject_cast<model::Game*>(list->get(i));
        if (!game)
            continue;
        add_text(game->title());
        add_text(game->summary());
        add_text(game->description());
        for (const QString& v : game->developerListConst()) add_text(v);
        for (const QString& v : game->publisherListConst()) add_text(v);
        for (const QString& v : game->genreListConst()) add_text(v);
    }
    std::vector<std::pair<int, QString>> sorted;
    sorted.reserve(static_cast<size_t>(words.size()));
    for (auto it = words.cbegin(); it != words.cend(); ++it) {
        // the way it's written most ("Mario", "the")
        QString best;
        int best_n = 0;
        for (auto f = it->forms.cbegin(); f != it->forms.cend(); ++f) {
            if (f.value() > best_n) { best_n = f.value(); best = f.key(); }
        }
        sorted.emplace_back(it->count, best);
    }
    std::sort(sorted.begin(), sorted.end(), [](const std::pair<int, QString>& a, const std::pair<int, QString>& b){
        return a.first != b.first ? a.first > b.first : a.second < b.second;
    });
    m_words.clear();
    const size_t max = qMin<size_t>(sorted.size(), 40000);
    m_words.reserve(static_cast<int>(max));
    for (size_t i = 0; i < max; i++)
        m_words.append(sorted[i].second);
    m_words_games = list->count();
    Log::info(LOGMSG("Library: %1 words for the keyboard's suggestions (%2 ms)").arg(m_words.size()).arg(timer.elapsed()));
    return m_words;
}

void Settings::reloadLibrary()
{
    Log::info(LOGMSG("Reloading the library..."));
    emit libraryReloadRequested();
}

QVariantMap Settings::themeSystemArt(const QString& collection_name, const QString& short_name) const
{
    QString dir = m_themes.currentQmlDir();
    if (dir.isEmpty() || dir.startsWith(QLatin1Char(':')) || dir.startsWith(QLatin1String("qrc")))
        return {};

    // every picture of the theme, by lower-case name (read once per theme)
    static QString cached_dir;
    static QHash<QString, QStringList> pictures;
    if (cached_dir != dir) {
        cached_dir = dir;
        pictures.clear();
        static const QStringList exts { QStringLiteral("png"), QStringLiteral("jpg"), QStringLiteral("jpeg"),
                                        QStringLiteral("webp"), QStringLiteral("svg"), QStringLiteral("gif") };
        QDirIterator it(dir, QDir::Files, QDirIterator::Subdirectories);
        while (it.hasNext()) {
            it.next();
            const QFileInfo fi = it.fileInfo();
            if (exts.contains(fi.suffix().toLower()))
                pictures[fi.completeBaseName().toLower()].append(fi.absoluteFilePath());
        }
    }

    QString normalized;
    for (const QChar c : collection_name.toLower()) {
        if (c.isLetterOrNumber())
            normalized += c;
    }
    QString logo;
    QString background;
    for (const QString& key : { short_name.toLower(), normalized }) {
        if (key.isEmpty())
            continue;
        for (const QString& path : pictures.value(key)) {
            const QString in = path.mid(dir.length()).toLower();
            if (logo.isEmpty() && in.contains(QLatin1String("logo")))
                logo = path;
            else if (background.isEmpty() && (in.contains(QLatin1String("background")) || in.contains(QLatin1String("fanart"))))
                background = path;
        }
        if (!logo.isEmpty() && !background.isEmpty())
            break;
    }
    return QVariantMap {
        { QStringLiteral("logo"), logo },
        { QStringLiteral("background"), background },
    };
}

void Settings::reloadAllGames()
{
#ifdef WITH_COMPAT_ESDE
    // games added to a ROM folder since its list was made: in the list (a
    // background refresh still going stops after its folder, this one reads)
    providers::esde::cancel_rom_folder_refresh();
    providers::esde::refresh_rom_folders();
#endif
    emit reloadAllRequested();
    reloadProviders();
}

void Settings::reloadProviders()
{
    Log::info(LOGMSG("Reloading..."));
    emit providerReloadingRequested();
}

} // namespace model
