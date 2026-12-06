// Pegasus X
// Copyright (C) 2026  Esteban (MisterE88)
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


#include "CustomRules.h"

#include "Log.h"
#include "Paths.h"
#include "SafeFile.h"

#include <QCryptographicHash>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QUrl>
#include <QXmlStreamReader>


namespace customrules {

const char* const SYSTEMS_FILE = "es_systems.xml";
const char* const RULES_FILE = "es_find_rules.xml";

namespace {
const QString LOG_TAG = QStringLiteral("Custom rules");
const char* const BACKUPS = "pegasusx-backups";

QString sha1(const QByteArray& data)
{
    return QString::fromLatin1(QCryptographicHash::hash(data, QCryptographicHash::Sha1).toHex());
}

/// the file's bytes; false when it's there but can't be read
bool read_all(const QString& path, QByteArray& out, bool& exists)
{
    out.clear();
    exists = QFileInfo::exists(path);
    if (!exists)
        return true;
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return false;
    out = file.readAll();
    return true;
}
} // namespace


QString repo()
{
    return QStringLiteral("GlazedBelmont/es-de-android-custom-systems");
}

QString latest_release_url()
{
    return QStringLiteral("https://api.github.com/repos/") + repo() + QStringLiteral("/releases/latest");
}

Release read_release(const QJsonObject& json)
{
    Release out;
    out.tag = json.value(QStringLiteral("tag_name")).toString().trimmed();
    if (out.tag.isEmpty()) {
        out.error = QStringLiteral("GitHub's answer has no release in it.");
        return out;
    }
    // (releases/latest is never a draft or a prerelease; checked anyway)
    if (json.value(QStringLiteral("draft")).toBool() || json.value(QStringLiteral("prerelease")).toBool()) {
        out.error = QStringLiteral("The latest release isn't a published one.");
        return out;
    }

    // the release's own files, when it has both
    QString systems_asset;
    QString rules_asset;
    const QJsonArray assets = json.value(QStringLiteral("assets")).toArray();
    for (const QJsonValue& value : assets) {
        const QJsonObject asset = value.toObject();
        const QString name = asset.value(QStringLiteral("name")).toString();
        const QString url = asset.value(QStringLiteral("browser_download_url")).toString();
        if (!url.startsWith(QLatin1String("https://")))
            continue;
        if (name == QLatin1String(SYSTEMS_FILE))
            systems_asset = url;
        else if (name == QLatin1String(RULES_FILE))
            rules_asset = url;
    }
    if (!systems_asset.isEmpty() && !rules_asset.isEmpty()) {
        out.systems_url = systems_asset;
        out.rules_url = rules_asset;
        out.from_assets = true;
        return out;
    }

    // else the repository's files at the release's tag
    const QString raw = QStringLiteral("https://raw.githubusercontent.com/") + repo() + QLatin1Char('/')
        + QString::fromLatin1(QUrl::toPercentEncoding(out.tag)) + QLatin1Char('/');
    out.systems_url = raw + QLatin1String(SYSTEMS_FILE);
    out.rules_url = raw + QLatin1String(RULES_FILE);
    return out;
}

QString github_error(int status, int network_error, const QByteArray& rate_remaining,
                     const QByteArray& rate_reset)
{
    if (status == 0) {
        return network_error != 0
            ? QStringLiteral("No network: couldn't reach GitHub.")
            : QStringLiteral("No answer from GitHub.");
    }
    if ((status == 403 || status == 429) && rate_remaining.trimmed() == "0") {
        bool ok = false;
        const qint64 reset = rate_reset.trimmed().toLongLong(&ok);
        if (ok && reset > 0) {
            const QString at = QDateTime::fromSecsSinceEpoch(reset).toLocalTime().toString(QStringLiteral("HH:mm"));
            return QStringLiteral("GitHub rate limit reached: try again after %1.").arg(at);
        }
        return QStringLiteral("GitHub rate limit reached: try again in an hour.");
    }
    if (status == 429)
        return QStringLiteral("GitHub rate limit reached: try again later.");
    if (status == 404)
        return QStringLiteral("No published release found on GitHub.");
    return QStringLiteral("GitHub answered %1.").arg(status);
}

QString check_file(const QByteArray& data, const char* name, int* count)
{
    if (count)
        *count = 0;
    const bool systems = qstrcmp(name, SYSTEMS_FILE) == 0;
    const QLatin1String root(systems ? "systemList" : "ruleList");
    const QLatin1String child(systems ? "system" : "emulator");
    if (data.trimmed().isEmpty())
        return QStringLiteral("%1 is empty.").arg(QLatin1String(name));

    QXmlStreamReader xml(data);
    if (!xml.readNextStartElement() || xml.name() != root)
        return QStringLiteral("%1 isn't a <%2> file.").arg(QLatin1String(name), root);
    int found = 0;
    while (xml.readNextStartElement()) {
        if (xml.name() != child) {
            xml.skipCurrentElement();
            continue;
        }
        if (systems) {
            bool named = false;
            while (xml.readNextStartElement()) {
                if (xml.name() == QLatin1String("name") && !xml.readElementText().trimmed().isEmpty())
                    named = true;
                else
                    xml.skipCurrentElement();
            }
            if (named)
                found++;
        }
        else {
            if (!xml.attributes().value(QLatin1String("name")).trimmed().isEmpty())
                found++;
            xml.skipCurrentElement();
        }
    }
    if (xml.hasError())
        return QStringLiteral("%1 is broken XML (line %2: %3).")
            .arg(QLatin1String(name)).arg(xml.lineNumber()).arg(xml.errorString());
    if (found == 0)
        return QStringLiteral("%1 has no <%2> in it.").arg(QLatin1String(name), child);
    if (count)
        *count = found;
    return {};
}

QString record_path()
{
    return paths::writableConfigDir() + QStringLiteral("/pegasusx-custom-rules.json");
}

QJsonObject load_record(const QString& path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return {};
    return QJsonDocument::fromJson(file.readAll()).object();
}

Current current(const QString& dir, const QJsonObject& record)
{
    Current out;
    out.version = record.value(QStringLiteral("version")).toString();
    QByteArray systems;
    QByteArray rules;
    bool systems_there = false;
    bool rules_there = false;
    const QString systems_path = dir + QLatin1Char('/') + QLatin1String(SYSTEMS_FILE);
    const QString rules_path = dir + QLatin1Char('/') + QLatin1String(RULES_FILE);
    if (!read_all(systems_path, systems, systems_there)) {
        out.readable = false;
        out.error = QStringLiteral("Can't read %1 (folder not readable).").arg(systems_path);
    }
    else if (!read_all(rules_path, rules, rules_there)) {
        out.readable = false;
        out.error = QStringLiteral("Can't read %1 (folder not readable).").arg(rules_path);
    }
    out.has_files = systems_there || rules_there;
    out.from_updater = out.readable && systems_there && rules_there
        && !out.version.isEmpty()
        && sha1(systems) == record.value(QStringLiteral("systems")).toString()
        && sha1(rules) == record.value(QStringLiteral("rules")).toString();
    return out;
}

bool up_to_date(const QString& dir, const QJsonObject& record, const QString& tag)
{
    const Current now = current(dir, record);
    return now.from_updater && now.version == tag;
}

Installed install(const QString& dir, const QByteArray& systems, const QByteArray& rules,
                  const QString& version, const QString& record_file, const QString& when)
{
    Installed out;

    // 1. both are what they should be, before anything is touched
    out.error = check_file(systems, SYSTEMS_FILE, &out.systems);
    if (out.error.isEmpty())
        out.error = check_file(rules, RULES_FILE, &out.emulators);
    if (!out.error.isEmpty()) {
        out.error = QStringLiteral("Invalid file: ") + out.error + QStringLiteral(" Nothing changed.");
        return out;
    }

    // 2. what's there now (readable, or nothing is changed)
    const Current now = current(dir, load_record(record_file));
    if (!now.readable) {
        out.error = now.error + QStringLiteral(" Nothing changed.");
        return out;
    }
    if (!QDir().mkpath(dir) || !QFileInfo(dir).isDir()) {
        out.error = QStringLiteral("Can't make the folder %1 (not writable). Nothing changed.").arg(dir);
        return out;
    }

    const QString systems_path = dir + QLatin1Char('/') + QLatin1String(SYSTEMS_FILE);
    const QString rules_path = dir + QLatin1Char('/') + QLatin1String(RULES_FILE);
    QByteArray old_systems;
    QByteArray old_rules;
    bool old_systems_there = false;
    bool old_rules_there = false;
    read_all(systems_path, old_systems, old_systems_there);
    read_all(rules_path, old_rules, old_rules_there);

    // 3. a copy of the files there now, kept (never removed by Pegasus X)
    if (old_systems_there || old_rules_there) {
        out.was_edited = !now.from_updater;
        const QString backup = dir + QLatin1Char('/') + QLatin1String(BACKUPS) + QLatin1Char('/') + when;
        if (!QDir().mkpath(backup)) {
            out.error = QStringLiteral("Can't make the backup folder %1 (not writable). Nothing changed.").arg(backup);
            return out;
        }
        for (const auto& file : { qMakePair(QString::fromLatin1(SYSTEMS_FILE), qMakePair(old_systems_there, old_systems)),
                                  qMakePair(QString::fromLatin1(RULES_FILE), qMakePair(old_rules_there, old_rules)) }) {
            if (!file.second.first)
                continue;
            if (!safefile::write(backup + QLatin1Char('/') + file.first, file.second.second)) {
                out.error = QStringLiteral("Can't back up %1 to %2 (not writable). Nothing changed.").arg(file.first, backup);
                return out;
            }
        }
        out.backup_dir = backup;
    }

    // 4. both in place: the systems, then the rules; if the rules can't be
    // saved, the systems go back as they were
    if (!safefile::write(systems_path, systems)) {
        out.error = QStringLiteral("Can't write %1 (folder not writable). Nothing changed.").arg(systems_path);
        return out;
    }
    if (!safefile::write(rules_path, rules)) {
        const bool back = old_systems_there ? safefile::write(systems_path, old_systems) : QFile::remove(systems_path);
        out.error = back
            ? QStringLiteral("Can't write %1 (folder not writable). Nothing changed.").arg(rules_path)
            : QStringLiteral("Can't write %1, and %2 couldn't be put back: your previous files are in %3.")
                .arg(rules_path, systems_path, out.backup_dir);
        Log::warning(LOG_TAG, LOGMSG("%1").arg(out.error));
        return out;
    }

    // 5. the record: what's there now came from this release
    const QJsonObject record {
        { QStringLiteral("version"), version },
        { QStringLiteral("systems"), sha1(systems) },
        { QStringLiteral("rules"), sha1(rules) },
        { QStringLiteral("dir"), dir },
        { QStringLiteral("at"), when },
    };
    QDir().mkpath(QFileInfo(record_file).path());
    if (!safefile::write(record_file, QJsonDocument(record).toJson()))
        Log::warning(LOG_TAG, LOGMSG("Couldn't save %1: the next update treats these files as your own").arg(record_file));

    out.ok = true;
    Log::info(LOG_TAG, LOGMSG("%1 put in %2 (%3 systems, %4 emulators)%5")
        .arg(version, dir).arg(out.systems).arg(out.emulators)
        .arg(out.backup_dir.isEmpty() ? QString()
             : QStringLiteral("; the previous files%1 are in %2")
                 .arg(out.was_edited ? QStringLiteral(" (your own)") : QString(), out.backup_dir)));
    return out;
}

} // namespace customrules
