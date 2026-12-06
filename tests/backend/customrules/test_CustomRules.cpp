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


#include <QtTest/QtTest>

#include "CustomRules.h"
#include "SafeFile.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QTemporaryDir>


// Pegasus X: Update custom emulator rules, its files part: which files a
// release has (its own, else the repository's at its tag), what GitHub's
// errors say, checking both files, putting both in place together with a
// backup, noticing files you edited, and "already up to date"
namespace {
// shaped like GlazedBelmont's v1.69 files (made up here, not copied)
const QByteArray SYSTEMS =
    "<?xml version=\"1.0\"?>\n"
    "<!-- This is the ES-DE game systems configuration file for Android -->\n"
    "<systemList>\n"
    "    <system>\n"
    "        <name>switch</name>\n"
    "        <fullname>Nintendo Switch</fullname>\n"
    "        <path>%ROMPATH%/switch</path>\n"
    "        <extension>.nsp .NSP .xci .XCI</extension>\n"
    "        <command label=\"Lemon (Standalone)\">%EMULATOR_LEMON% %DATA%=%ROMPROVIDER%</command>\n"
    "    </system>\n"
    "    <system>\n"
    "        <name>ps3</name>\n"
    "        <fullname>Sony PlayStation 3</fullname>\n"
    "        <path>%ROMPATH%/ps3</path>\n"
    "        <extension>.ps3 .PS3</extension>\n"
    "        <command label=\"ARMSX3 (Standalone)\">%EMULATOR_ARMSX3% %EXTRA_path%=%ROM%</command>\n"
    "    </system>\n"
    "</systemList>\n";
const QByteArray RULES =
    "<?xml version=\"1.0\"?>\n"
    "<ruleList>\n"
    "\t<emulator name=\"ARMSX3\">\n"
    "        <rule type=\"androidpackage\">\n"
    "            <entry>com.armsx3/com.armsx2.Main</entry>\n"
    "        </rule>\n"
    "    </emulator>\n"
    "\t<emulator name=\"LEMON\">\n"
    "        <rule type=\"androidpackage\">\n"
    "            <entry>dev.lemon.lemon_emulator/dev.lemon.lemon_emu.activities.EmulationActivity</entry>\n"
    "\t\t\t<entry>dev.lemon.lemon_emulator.lite/dev.lemon.lemon_emu.activities.EmulationActivity</entry>\n"
    "        </rule>\n"
    "    </emulator>\n"
    "</ruleList>\n";

QJsonObject release_json(const QString& tag, bool with_assets)
{
    QJsonArray assets;
    if (with_assets) {
        for (const char* name : { "es_find_rules.xml", "es_systems.xml" }) {
            assets.append(QJsonObject {
                { QStringLiteral("name"), QString::fromLatin1(name) },
                { QStringLiteral("browser_download_url"),
                  QStringLiteral("https://github.com/GlazedBelmont/es-de-android-custom-systems/releases/download/%1/%2")
                      .arg(tag, QString::fromLatin1(name)) },
            });
        }
    }
    return QJsonObject {
        { QStringLiteral("tag_name"), tag },
        { QStringLiteral("draft"), false },
        { QStringLiteral("prerelease"), false },
        { QStringLiteral("assets"), assets },
    };
}
} // namespace


class test_CustomRules : public QObject {
    Q_OBJECT

private:
    QTemporaryDir m_tmp;
    QString m_dir;      // ES-DE/custom_systems
    QString m_record;   // the Pegasus X folder's record

    static void write(const QString& p, const QByteArray& bytes) {
        QDir().mkpath(QFileInfo(p).absolutePath());
        QFile f(p);
        QVERIFY(f.open(QIODevice::WriteOnly | QIODevice::Truncate));
        f.write(bytes);
    }
    static QByteArray read(const QString& p) {
        QFile f(p);
        return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
    }
    QString at(const char* name) const { return m_dir + QLatin1Char('/') + QLatin1String(name); }

private slots:
    void init();
    void release_files_from_assets();
    void release_files_from_the_tag();
    void release_without_a_tag();
    void github_errors();
    void checks_both_files();
    void fresh_install();
    void update_keeps_a_backup();
    void your_own_files_are_noticed();
    void edited_files_are_noticed();
    void invalid_file_changes_nothing();
    void rules_not_writable_puts_systems_back();
    void up_to_date();
};

void test_CustomRules::init()
{
    const QString base = m_tmp.path() + QStringLiteral("/") + QString::fromLatin1(QTest::currentTestFunction());
    QDir(base).removeRecursively();
    m_dir = base + QStringLiteral("/ES-DE/custom_systems");
    m_record = base + QStringLiteral("/pegasusx/pegasusx-custom-rules.json");
}

void test_CustomRules::release_files_from_assets()
{
    const customrules::Release r = customrules::read_release(release_json(QStringLiteral("v1.69"), true));
    QVERIFY(r.error.isEmpty());
    QCOMPARE(r.tag, QStringLiteral("v1.69"));
    QVERIFY(r.from_assets);
    QCOMPARE(r.systems_url, QStringLiteral("https://github.com/GlazedBelmont/es-de-android-custom-systems/releases/download/v1.69/es_systems.xml"));
    QCOMPARE(r.rules_url, QStringLiteral("https://github.com/GlazedBelmont/es-de-android-custom-systems/releases/download/v1.69/es_find_rules.xml"));
    QCOMPARE(customrules::latest_release_url(),
             QStringLiteral("https://api.github.com/repos/GlazedBelmont/es-de-android-custom-systems/releases/latest"));
}

void test_CustomRules::release_files_from_the_tag()
{
    // no assets (or only one of the two): the repository's files at the tag
    const customrules::Release r = customrules::read_release(release_json(QStringLiteral("v1.6.2"), false));
    QVERIFY(r.error.isEmpty());
    QVERIFY(!r.from_assets);
    QCOMPARE(r.systems_url, QStringLiteral("https://raw.githubusercontent.com/GlazedBelmont/es-de-android-custom-systems/v1.6.2/es_systems.xml"));
    QCOMPARE(r.rules_url, QStringLiteral("https://raw.githubusercontent.com/GlazedBelmont/es-de-android-custom-systems/v1.6.2/es_find_rules.xml"));

    QJsonObject one = release_json(QStringLiteral("v1.70"), true);
    QJsonArray assets = one.value(QStringLiteral("assets")).toArray();
    assets.removeAt(1);  // es_systems.xml gone
    one.insert(QStringLiteral("assets"), assets);
    QVERIFY(!customrules::read_release(one).from_assets);
}

void test_CustomRules::release_without_a_tag()
{
    QVERIFY(!customrules::read_release(QJsonObject {}).error.isEmpty());
    QJsonObject pre = release_json(QStringLiteral("v2.0"), true);
    pre.insert(QStringLiteral("prerelease"), true);
    QVERIFY(!customrules::read_release(pre).error.isEmpty());
}

void test_CustomRules::github_errors()
{
    QVERIFY(customrules::github_error(0, 3, {}, {}).startsWith(QStringLiteral("No network")));
    QVERIFY(customrules::github_error(403, 0, "0", "1893456000").startsWith(QStringLiteral("GitHub rate limit reached: try again after ")));
    QVERIFY(customrules::github_error(429, 0, {}, {}).startsWith(QStringLiteral("GitHub rate limit")));
    QCOMPARE(customrules::github_error(403, 0, "12", {}), QStringLiteral("GitHub answered 403."));
    QCOMPARE(customrules::github_error(404, 0, {}, {}), QStringLiteral("No published release found on GitHub."));
}

void test_CustomRules::checks_both_files()
{
    int count = 0;
    QCOMPARE(customrules::check_file(SYSTEMS, customrules::SYSTEMS_FILE, &count), QString());
    QCOMPARE(count, 2);
    QCOMPARE(customrules::check_file(RULES, customrules::RULES_FILE, &count), QString());
    QCOMPARE(count, 2);

    // swapped, empty, an HTML page, cut short, nothing in it
    QVERIFY(!customrules::check_file(RULES, customrules::SYSTEMS_FILE).isEmpty());
    QVERIFY(!customrules::check_file(SYSTEMS, customrules::RULES_FILE).isEmpty());
    QVERIFY(!customrules::check_file("", customrules::SYSTEMS_FILE).isEmpty());
    QVERIFY(!customrules::check_file("<html><body>Not Found</body></html>", customrules::SYSTEMS_FILE).isEmpty());
    QVERIFY(customrules::check_file(SYSTEMS.left(SYSTEMS.size() / 2), customrules::SYSTEMS_FILE).contains(QStringLiteral("broken XML")));
    QVERIFY(!customrules::check_file("<?xml version=\"1.0\"?><ruleList></ruleList>", customrules::RULES_FILE).isEmpty());
    QVERIFY(!customrules::check_file("<systemList><system><path>x</path></system></systemList>", customrules::SYSTEMS_FILE).isEmpty());
}

void test_CustomRules::fresh_install()
{
    const customrules::Installed r = customrules::install(m_dir, SYSTEMS, RULES, QStringLiteral("v1.69"), m_record, QStringLiteral("20261206-010000"));
    QVERIFY2(r.ok, qPrintable(r.error));
    QCOMPARE(read(at(customrules::SYSTEMS_FILE)), SYSTEMS);
    QCOMPARE(read(at(customrules::RULES_FILE)), RULES);
    QVERIFY(r.backup_dir.isEmpty());   // nothing was there
    QVERIFY(!r.was_edited);
    QCOMPARE(r.systems, 2);
    QCOMPARE(r.emulators, 2);
    const customrules::Current now = customrules::current(m_dir, customrules::load_record(m_record));
    QVERIFY(now.from_updater);
    QCOMPARE(now.version, QStringLiteral("v1.69"));
}

void test_CustomRules::update_keeps_a_backup()
{
    QVERIFY(customrules::install(m_dir, SYSTEMS, RULES, QStringLiteral("v1.68"), m_record, QStringLiteral("20261206-010000")).ok);
    QByteArray newer = SYSTEMS;
    newer.replace("Lemon (Standalone)", "Lemon 2 (Standalone)");
    const customrules::Installed r = customrules::install(m_dir, newer, RULES, QStringLiteral("v1.69"), m_record, QStringLiteral("20261206-020000"));
    QVERIFY2(r.ok, qPrintable(r.error));
    QVERIFY(!r.was_edited);   // they were the updater's own
    QCOMPARE(r.backup_dir, m_dir + QStringLiteral("/pegasusx-backups/20261206-020000"));
    QCOMPARE(read(r.backup_dir + QStringLiteral("/es_systems.xml")), SYSTEMS);
    QCOMPARE(read(r.backup_dir + QStringLiteral("/es_find_rules.xml")), RULES);
    QCOMPARE(read(at(customrules::SYSTEMS_FILE)), newer);
}

void test_CustomRules::your_own_files_are_noticed()
{
    // files put there by hand, no record: kept, and said so
    const QByteArray mine = "<systemList><system><name>mine</name><path>x</path></system></systemList>";
    write(at(customrules::SYSTEMS_FILE), mine);
    QVERIFY(!customrules::current(m_dir, customrules::load_record(m_record)).from_updater);
    const customrules::Installed r = customrules::install(m_dir, SYSTEMS, RULES, QStringLiteral("v1.69"), m_record, QStringLiteral("20261206-030000"));
    QVERIFY2(r.ok, qPrintable(r.error));
    QVERIFY(r.was_edited);
    QCOMPARE(read(r.backup_dir + QStringLiteral("/es_systems.xml")), mine);
    QVERIFY(!QFileInfo::exists(r.backup_dir + QStringLiteral("/es_find_rules.xml")));  // there wasn't one
}

void test_CustomRules::edited_files_are_noticed()
{
    QVERIFY(customrules::install(m_dir, SYSTEMS, RULES, QStringLiteral("v1.69"), m_record, QStringLiteral("20261206-010000")).ok);
    QByteArray edited = RULES;
    edited.replace("com.armsx3/", "com.armsx3.mine/");
    write(at(customrules::RULES_FILE), edited);
    // the same release again isn't "up to date": the file isn't as it was put
    QVERIFY(!customrules::up_to_date(m_dir, customrules::load_record(m_record), QStringLiteral("v1.69")));
    const customrules::Installed r = customrules::install(m_dir, SYSTEMS, RULES, QStringLiteral("v1.69"), m_record, QStringLiteral("20261206-040000"));
    QVERIFY2(r.ok, qPrintable(r.error));
    QVERIFY(r.was_edited);
    QCOMPARE(read(r.backup_dir + QStringLiteral("/es_find_rules.xml")), edited);
}

void test_CustomRules::invalid_file_changes_nothing()
{
    QVERIFY(customrules::install(m_dir, SYSTEMS, RULES, QStringLiteral("v1.68"), m_record, QStringLiteral("20261206-010000")).ok);
    const QByteArray record_before = read(m_record);
    const customrules::Installed r = customrules::install(m_dir, SYSTEMS, "<html>rate limited</html>", QStringLiteral("v1.69"),
                                                          m_record, QStringLiteral("20261206-050000"));
    QVERIFY(!r.ok);
    QVERIFY(r.error.startsWith(QStringLiteral("Invalid file: ")));
    QCOMPARE(read(at(customrules::SYSTEMS_FILE)), SYSTEMS);
    QCOMPARE(read(at(customrules::RULES_FILE)), RULES);
    QCOMPARE(read(m_record), record_before);
    QVERIFY(!QFileInfo::exists(m_dir + QStringLiteral("/pegasusx-backups/20261206-050000")));
}

void test_CustomRules::rules_not_writable_puts_systems_back()
{
    // es_find_rules.xml can't be saved (SafeFile's test hook cuts that save,
    // the third: the backup of es_systems.xml, es_systems.xml, then this):
    // es_systems.xml goes back to what it was, and both stay as they were
    const QByteArray old_systems = "<systemList><system><name>old</name><path>x</path></system></systemList>";
    write(at(customrules::SYSTEMS_FILE), old_systems);
    int saves = 0;
    safefile::test_hook = [&saves](const char* step) {
        if (qstrcmp(step, "usual-written") == 0 && ++saves == 3)
            return safefile::Step::Die;
        return safefile::Step::Go;
    };
    const customrules::Installed r = customrules::install(m_dir, SYSTEMS, RULES, QStringLiteral("v1.69"), m_record, QStringLiteral("20261206-060000"));
    safefile::test_hook = nullptr;
    QVERIFY(saves >= 4);   // the systems were saved back
    QVERIFY(!r.ok);
    QVERIFY2(r.error.contains(QStringLiteral("Nothing changed")), qPrintable(r.error));
    QCOMPARE(read(at(customrules::SYSTEMS_FILE)), old_systems);
    QVERIFY(!QFileInfo::exists(at(customrules::RULES_FILE)));
    QVERIFY(!QFileInfo::exists(m_record));
    // the backup of what was there stays
    QCOMPARE(read(m_dir + QStringLiteral("/pegasusx-backups/20261206-060000/es_systems.xml")), old_systems);
}

void test_CustomRules::up_to_date()
{
    QVERIFY(!customrules::up_to_date(m_dir, customrules::load_record(m_record), QStringLiteral("v1.69")));  // nothing there
    QVERIFY(customrules::install(m_dir, SYSTEMS, RULES, QStringLiteral("v1.69"), m_record, QStringLiteral("20261206-010000")).ok);
    QVERIFY(customrules::up_to_date(m_dir, customrules::load_record(m_record), QStringLiteral("v1.69")));
    QVERIFY(!customrules::up_to_date(m_dir, customrules::load_record(m_record), QStringLiteral("v1.70")));
    QFile::remove(at(customrules::RULES_FILE));
    QVERIFY(!customrules::up_to_date(m_dir, customrules::load_record(m_record), QStringLiteral("v1.69")));
}


QTEST_MAIN(test_CustomRules)
#include "test_CustomRules.moc"
