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


#pragma once

#include <QByteArray>
#include <QJsonObject>
#include <QString>


// Pegasus X: "Update custom emulator rules" (Settings > Library > Options),
// the community launch rules of GlazedBelmont/es-de-android-custom-systems:
// its latest published release's es_systems.xml and es_find_rules.xml, put
// in ES-DE/custom_systems, the one place Pegasus X (and ES-DE) reads custom
// systems and find rules from. Only when you press it; the official list
// (Emulator list, esde-lists/) is never touched.
//
// This part is the files: which ones a release has, checking them, and
// putting them in place. The requests are the Settings' (Settings.cpp).
namespace customrules {

/// the repository, and the files a release needs
QString repo();
QString latest_release_url();   ///< GitHub's releases/latest (never tags sorted by name)
extern const char* const SYSTEMS_FILE;  ///< es_systems.xml
extern const char* const RULES_FILE;    ///< es_find_rules.xml

/// What the latest release is and where its two files come from: the
/// release's own files (assets) if it has them, else the repository's
/// files at its tag
struct Release {
    QString tag;            ///< "v1.69"
    QString systems_url;
    QString rules_url;
    bool from_assets = false;
    QString error;          ///< "" when usable
};
Release read_release(const QJsonObject& json);

/// A GitHub answer that isn't the release, as you read it: no network, the
/// rate limit (with when it's over), not found, or the status
QString github_error(int status, int network_error, const QByteArray& rate_remaining,
                     const QByteArray& rate_reset);

/// "" when `data` is the file it should be: XML that reads to its end, with
/// `<systemList>` (with a `<system>` with a name) for es_systems.xml, and
/// `<ruleList>` (with an `<emulator>`) for es_find_rules.xml; else why not.
/// `count` (if given): its systems or emulators.
QString check_file(const QByteArray& data, const char* name, int* count = nullptr);

/// The record of what this updater put there (in the Pegasus X folder, not
/// with the files): the release and each file's checksum, so a file you
/// edited afterwards is noticed. { version, systems, rules, dir, at }
QString record_path();
QJsonObject load_record(const QString& path);

/// What's in `dir` now, against the record
struct Current {
    bool readable = true;       ///< the files there could be read (or there are none)
    bool has_files = false;     ///< either file is there
    bool from_updater = false;  ///< both match what this updater put there last
    QString version;            ///< the release put there (from the record), "" if none
    QString error;              ///< why not readable
};
Current current(const QString& dir, const QJsonObject& record);

/// Putting both files in `dir` (ES-DE/custom_systems; made if missing),
/// together: both are checked first; the files there now are copied to
/// `dir`/pegasusx-backups/<when>/; each is then saved the safe way
/// (SafeFile.h); if the second can't be, the first is put back as it was.
/// The record is written last.
struct Installed {
    bool ok = false;
    QString error;          ///< what went wrong; nothing changed in `dir`
    QString backup_dir;     ///< where the files there before are ("" if none were)
    bool was_edited = false;    ///< those weren't what this updater put there (your own)
    int systems = 0;
    int emulators = 0;
};
Installed install(const QString& dir, const QByteArray& systems, const QByteArray& rules,
                  const QString& version, const QString& record_file, const QString& when);

/// Already there: the record's release is `tag` and both files are as this
/// updater put them
bool up_to_date(const QString& dir, const QJsonObject& record, const QString& tag);

} // namespace customrules
