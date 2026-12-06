#include <QDir>
#include <QFile>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QtTest>

#include "backend.h"
#include "loglocator.h"
#include "logtailer.h"
#include "parser.h"
#include "session.h"
#include "store.h"
#include "theme.h"
#include "translator.h"

static const QString Fixture = QStringLiteral(SWIRL_FIXTURES "/hunt-classic.log");

class SwirlTests : public QObject {
    Q_OBJECT

private slots:
    // --- Parser -----------------------------------------------------------

    void parsesEachEventType_data()
    {
        QTest::addColumn<QString>("line");
        QTest::addColumn<QString>("type");
        QTest::addColumn<QString>("key");
        QTest::addColumn<QString>("value");

        auto row = [](const char *name, const QString &body, const char *type, const char *key, const QString &value,
                      const char *channel = "System") {
            QTest::newRow(name) << QStringLiteral("2026-12-06 19:00:00 [%1] [] %2").arg(channel, body)
                                << QString(type) << QString(key) << value;
        };
        row("loot", "You received Shrapnel x (62885) Value: 6.28 PED", "loot", "item", "Shrapnel");
        row("loot bracketed", "You received [Energy Matter Residue] x (1681) Value: 16.81 PED", "loot", "item",
            "Energy Matter Residue");
        row("loot comma qty", "You received Shrapnel x (1,500) Value: 0.15 PED", "loot", "qty", "1,500");
        row("pickup", "Picked up Bombardo (12)", "pickup", "item", "Bombardo");
        row("damage", "You inflicted 125.8 points of damage", "damage_dealt", "amount", "125.8");
        row("crit", "Critical hit - Additional damage! You inflicted 17.7 points of damage", "crit_dealt", "amount",
            "17.7");
        row("taken", "You took 3.1 points of damage", "damage_taken", "amount", "3.1");
        row("crit taken", "Critical hit - Armor penetration! You took 50.9 points of damage", "crit_taken", "kind",
            "Armor penetration");
        row("miss", "You missed", "miss", "", "");
        row("target dodged", "The target Dodged your attack", "target_avoided", "how", "Dodged");
        row("you jammed", "You Jammed the attack", "avoided", "how", "Jammed");
        row("missed you", "The attack missed you", "avoided", "how", "missed");
        row("deflected", "Damage deflected!", "avoided", "how", "deflected");
        row("heal self", "You healed yourself 23.4 points", "heal_self", "amount", "23.4");
        row("heal other", "You healed Some Friend with 38.2 points", "heal_other", "target", "Some Friend");
        row("skill xp", "You have gained 0.6742 experience in your Rifle skill", "skill", "skill", "Rifle");
        row("skill", "You have gained 0.3438 Bravado", "skill", "skill", "Bravado");
        row("attribute", "Your Intelligence has improved by 0.0775", "attribute", "attribute", "Intelligence");
        row("enhancer", "Your enhancer Weapon Damage Enhancer 1 on your Omegaton M83 Predator broke. You have 246 "
                        "enhancers remaining on the item. You received 0.8000 PED Shrapnel.",
            "enhancer_break", "item", "Omegaton M83 Predator");
        row("tier", "Your Arsonistic Chip 2 (L) has reached tier 1.12", "tier_up", "tier", "1.12");
        row("death", "You were killed by the vicious Atrox Old", "death", "mob", "vicious Atrox Old");
        row("mission", "Mission completed (Iron Challenge)", "mission_done", "mission", "Iron Challenge");
        row("position", "[Calypso, 12345, 54321, 987, Waypoint]", "position", "planet", "Calypso");
        row("global kill", "Prowler Gankoholic Reloaded killed a creature (Reinforced Drill Bot 1001) with a value of 16 PED!",
            "global_kill", "mob", "Reinforced Drill Bot 1001", "Globals");
        row("global hof", "Test Player Name killed a creature (Kerberos Young) with a value of 1500 PED at DSEC-9! A record has been added to the Hall of Fame!",
            "global_kill", "location", "DSEC-9", "Globals");
        row("global team", "Team \"Night Owls\" killed a creature (Atrox Old) with a value of 230 PED!", "global_kill",
            "team", "Night Owls", "Globals");
        row("global comma mob", "Someone killed a creature (Disecter, Brood of Bram) with a value of 80 PED!",
            "global_kill", "mob", "Disecter, Brood of Bram", "Globals");
        row("global mining", "blind again try found a deposit (Iron Stone) with a value of 76 PED! A record has been added to the Hall of Fame!",
            "global_mining", "resource", "Iron Stone", "Globals");
        row("global rare", "Richman1 Richman1 Killer has found a rare item (Augmented Hyperion Armor Catalyst) with a value of 10 PEC! A record has been added to the Hall of Fame!",
            "global_rare", "unit", "PEC", "Globals");
        row("global craft", "Maker Person manufactured an item (Explosive Projectiles) worth 120 PED!", "global_craft",
            "item", "Explosive Projectiles", "Globals");
        row("global romanian", "Mira Sol a ucis o creatură (Thorifoid Apprentice Shaman) cu o valoare de 1080 PED! O înregistrare a fost adăugată la Hall of Fame!",
            "global_kill", "player", "Mira Sol", "Globals");
    }

    void parsesEachEventType()
    {
        QFETCH(QString, line);
        QFETCH(QString, type);
        QFETCH(QString, key);
        QFETCH(QString, value);
        Parser parser;
        Event event;
        QVERIFY2(parser.parse(line, &event), qPrintable(line));
        QCOMPARE(event.type, type);
        if (!key.isEmpty())
            QCOMPARE(event.text(key), value);
        QCOMPARE(event.time, QDateTime(QDate(2026, 12, 6), QTime(19, 0)));
    }

    void rejectsSpoofedAndChatLines()
    {
        Parser parser;
        Event event;
        QVERIFY(!parser.parse("2020-12-24 18:35:50 [Rookie] [axedude] [System]: You received [Energy Matter Residue] x "
                              "(1681) Value: 16.81 PED", &event));
        QVERIFY(!parser.parse("2020-12-24 18:35:50 [Trade] [Someone] You received Shrapnel x (1) Value: 9999.00 PED",
                              &event));
        QVERIFY(!parser.parse("You received Shrapnel x (1) Value: 1.00 PED", &event));
        QVERIFY(!parser.parse("", &event));
    }

    void decodesEntitiesAndLineEndings()
    {
        QCOMPARE(Parser::decodeEntities("Brown &amp;amp; Gold &quot;Paint&quot;"), QString("Brown & Gold \"Paint\""));
        Parser parser;
        Event event;
        QVERIFY(parser.parse(QString::fromUtf8("\xEF\xBB\xBF") + "2026-12-06 19:00:30 [System] [] You received Paint Can "
                             "(Brown &amp;amp; Gold) x (1) Value: 0.05 PED\r\n", &event));
        QCOMPARE(event.text("item"), QString("Paint Can (Brown & Gold)"));
        QCOMPARE(event.number("value"), 0.05);
    }

    void rejectsBrokenPatternFiles()
    {
        Parser parser;
        QString error;
        // Plain literals, not raw strings: Qt 6.12's moc stops finding the
        // test class when the file contains raw string literals.
        const QByteArray missingGroups = "{\"line\": \"^(?<ts>.+)$\", \"rules\": []}";
        const QByteArray badRule = "{\"line\": \"^(?<ts>\\\\S+) \\\\[(?<channel>[^\\\\]]*)\\\\] \\\\[(?<speaker>[^\\\\]]*)\\\\] (?<body>.*)$\"," "\"rules\": [{\"event\": \"x\", \"pattern\": \"[unclosed\"}]}";
        const bool loadedMissing = parser.loadJson(missingGroups, &error);
        QVERIFY(!loadedMissing);
        QVERIFY(error.contains("channel"));
        const bool loadedBad = parser.loadJson(badRule, &error);
        QVERIFY(!loadedBad);
        // A failed load leaves the working patterns in place.
        QCOMPARE(parser.name(), QString("classic"));
        QVERIFY(parser.ruleCount() > 20);
    }

    // --- Session ----------------------------------------------------------

    void sessionTotalsFromFixture()
    {
        Session session;
        session.setAvatar("Test Hunter");
        session.setCosts({10.0, 5.0});
        const int recognised = replay(Fixture, session);

        QCOMPARE(recognised, 30);
        QCOMPARE(session.shots(), 7);
        QCOMPARE(session.hits(), 5);
        QCOMPARE(session.crits(), 1);
        QCOMPARE(session.misses(), 2);
        QCOMPARE(session.kills(), 4);
        QCOMPARE(session.heals(), 1);
        QCOMPARE(session.deaths(), 1);
        QCOMPARE(session.enhancerBreaks(), 1);
        QVERIFY(qFuzzyCompare(session.lootPed(), 53.57));
        QVERIFY(qFuzzyCompare(session.missionPed(), 50.0));
        QVERIFY(qFuzzyCompare(session.damageDealt(), 241.8));
        QVERIFY(qFuzzyCompare(session.damageTaken(), 42.5));
        QVERIFY(qFuzzyCompare(session.costPed(), 0.75));
        QVERIFY(qFuzzyCompare(session.netPed(), 52.82));
        QVERIFY(qFuzzyCompare(session.lootByItem().value("Shrapnel"), 52.57));
        QVERIFY(qFuzzyCompare(session.skills().value("Laser Weaponry Technology"), 0.6742));
        QVERIFY(qFuzzyCompare(session.attributes().value("Agility"), 0.0775));
        QCOMPARE(session.globals().size(), 3);
        QCOMPARE(session.myGlobals(), 1);
        QCOMPARE(session.myHofs(), 0);
        QCOMPARE(session.returnHistory().size(), 4);
        QCOMPARE(session.hours(), 40.0 / 3600.0);
    }

    void sessionWithoutCostsHasNoReturn()
    {
        Session session;
        replay(Fixture, session);
        QCOMPARE(session.costPed(), 0.0);
        QCOMPARE(session.returnPercent(), 0.0);
    }

    // --- LogTailer --------------------------------------------------------

    void tailerFollowsAppendsTruncationAndRotation()
    {
        QTemporaryDir dir;
        const QString path = dir.filePath("chat.log");
        append(path, "old line\r\n");

        LogTailer tailer;
        tailer.setPollInterval(20);
        QStringList got;
        connect(&tailer, &LogTailer::lines, this, [&got](const QStringList &lines) { got << lines; });
        QVERIFY(tailer.start(path));

        // Only what is written after starting.
        append(path, "first\r\nsecond\r\n");
        QTRY_COMPARE(got, QStringList({"first", "second"}));

        // Half a line waits for its end.
        append(path, "thi");
        tailer.poll();
        QCOMPARE(got.size(), 2);
        append(path, "rd\n");
        QTRY_COMPARE(got.last(), QString("third"));

        // The client starting a new, shorter log.
        QSignalSpy restarted(&tailer, &LogTailer::restarted);
        QFile::resize(path, 0);
        append(path, "fresh\n");
        QTRY_COMPARE(got.last(), QString("fresh"));
        QVERIFY(restarted.count() >= 1);

        // The file replaced by a new one (rotation).
        QFile::remove(path);
        append(path, "rotated one\nrotated two\nrotated three\n");
        QTRY_COMPARE(got.last(), QString("rotated three"));
    }

    void tailerCanReadFromStart()
    {
        LogTailer tailer;
        QStringList got;
        connect(&tailer, &LogTailer::lines, this, [&got](const QStringList &lines) { got << lines; });
        QVERIFY(tailer.start(Fixture, true));
        QCOMPARE(got.size(), 32);
        QVERIFY(!got.first().endsWith('\r'));
    }

    // --- LogLocator -------------------------------------------------------

    void locatorFindsProtonWineAndLutrisLogs()
    {
        QTemporaryDir home;
        const QString library = home.filePath("ssd/SteamLibrary");
        const QString proton = home.filePath(".local/share/Steam/steamapps/compatdata/3642750/pfx/drive_c/users/"
                                             "steamuser/Documents/Entropia Universe/chat.log");
        const QString unreal = library + "/steamapps/compatdata/4000000/pfx/drive_c/users/steamuser/Documents/"
                                         "Entropia Universe Unreal/chat.log";
        const QString wine = home.filePath(".wine/drive_c/users/me/Documents/Entropia Universe/chat.log");
        const QString lutris = home.filePath("Games/entropia-universe/drive_c/users/me/Documents/Entropia Universe/chat.log");
        for (const QString &path : {proton, unreal, wine, lutris})
            append(path, "x\n");
        append(home.filePath(".local/share/Steam/steamapps/libraryfolders.vdf"),
               ("\"libraryfolders\"\n{\n \"1\"\n {\n  \"path\"  \"" + library + "\"\n }\n}\n").toUtf8());
        // An unrelated game's prefix.
        append(home.filePath(".local/share/Steam/steamapps/compatdata/480/pfx/drive_c/users/steamuser/Documents/"
                             "Other Game/chat.log"), "x\n");

        QFile log(lutris);
        QVERIFY(log.open(QIODevice::ReadWrite));
        log.setFileTime(QDateTime::currentDateTime().addSecs(60), QFileDevice::FileModificationTime);
        log.close();

        const auto found = LogLocator(home.path()).find();
        QStringList paths;
        for (const auto &f : found)
            paths << f.path;
        QCOMPARE(found.size(), 4);
        QCOMPARE(found.first().source, QString("lutris"));
        for (const QString &path : {proton, unreal, wine, lutris})
            QVERIFY2(paths.contains(QFileInfo(path).absoluteFilePath()), qPrintable(path));
    }

    // --- Store ------------------------------------------------------------

    void storeKeepsSessionsAndEvents()
    {
        QTemporaryDir dir;
        Store store(dir.filePath("swirl.db"));
        QVERIFY2(store.isOpen(), qPrintable(store.error()));
        const qint64 id = store.beginSession("test", "/tmp/chat.log", 6.6, 2.0);
        QVERIFY(id > 0);

        Parser parser;
        Event event;
        QVERIFY(parser.parse("2026-12-06 19:00:07 [System] [] You received Shrapnel x (4210) Value: 0.42 PED", &event));
        QVERIFY(store.addEvents(id, {event}));
        store.endSession(id, QJsonObject{{"loot_ped", 0.42}});

        const auto sessions = store.sessions();
        QCOMPARE(sessions.size(), 1);
        QCOMPARE(sessions.first().perShotPec, 6.6);
        QCOMPARE(sessions.first().summary.value("loot_ped").toDouble(), 0.42);
        const auto events = store.events(id);
        QCOMPARE(events.size(), 1);
        QCOMPARE(events.first().type, QString("loot"));
        QCOMPARE(events.first().text("item"), QString("Shrapnel"));
        QCOMPARE(events.first().time, event.time);
    }

    // --- Backend ----------------------------------------------------------

    void backendReplaysAndSavesSettings()
    {
        QTemporaryDir dir;
        {
            Backend backend(dir.filePath("swirl.db"), dir.filePath("swirl.ini"));
            backend.setAvatar("Test Hunter");
            backend.setCostPerShot(10);
            backend.setCostPerHeal(5);
            QVERIFY(backend.replayFile(Fixture));
            const QVariantMap stats = backend.stats();
            QCOMPARE(stats.value("kills").toInt(), 4);
            QVERIFY(qFuzzyCompare(stats.value("cost").toDouble(), 0.75));
            QCOMPARE(backend.topLoot().first().toMap().value("item").toString(), QString("Shrapnel"));
            QCOMPARE(backend.globals().size(), 3);
            QCOMPARE(backend.skills().size(), 3);
        }
        Backend again(dir.filePath("swirl.db"), dir.filePath("swirl.ini"));
        QCOMPARE(again.avatar(), QString("Test Hunter"));
        QCOMPARE(again.costPerShot(), 10.0);
        QCOMPARE(again.costPerHeal(), 5.0);
    }

    void backendRecordsALiveSession()
    {
        QTemporaryDir dir;
        const QString log = dir.filePath("chat.log");
        append(log, "2026-12-06 18:59:00 [System] [] You received Shrapnel x (1) Value: 9.99 PED\n");

        Backend backend(dir.filePath("swirl.db"), dir.filePath("swirl.ini"));
        backend.setLogPath(log);
        QVERIFY(backend.start());
        QVERIFY(backend.running());
        append(log, "2026-12-06 19:00:02 [System] [] You inflicted 40.5 points of damage\n"
                    "2026-12-06 19:00:07 [System] [] You received Shrapnel x (4210) Value: 0.42 PED\n");
        QTRY_COMPARE(backend.stats().value("kills").toInt(), 1);
        // The line written before the session started is not counted.
        QVERIFY(qFuzzyCompare(backend.stats().value("loot").toDouble(), 0.42));
        backend.stop();
        QVERIFY(!backend.running());

        Store store(dir.filePath("swirl.db"));
        QCOMPARE(store.sessions().size(), 1);
        QCOMPARE(store.events(store.sessions().first().id).size(), 2);
        QCOMPARE(store.sessions().first().summary.value("kills").toInt(), 1);
    }

    // --- Theme ------------------------------------------------------------

    void themeFallsBack()
    {
        QTemporaryDir dir;
        Theme theme(dir.filePath("omarchy"), dir.filePath("noctalia/colors.json"));
        QCOMPARE(theme.source(), QString("default"));
        QCOMPARE(theme.accent(), QString("#FFD60A"));
        QCOMPARE(theme.accentForeground(), QString("black"));
    }

    void themeReadsOmarchy()
    {
        QTemporaryDir dir;
        append(dir.filePath("omarchy/theme/colors.toml"),
               "accent = \"#112233\"\nbackground = \"#000011\"\nforeground = \"#eeeeee\"\nred = \"#ff0000\"\n");
        Theme theme(dir.filePath("omarchy"), dir.filePath("noctalia/colors.json"));
        QCOMPARE(theme.source(), QString("omarchy"));
        QCOMPARE(theme.accent(), QString("#112233"));
        QCOMPARE(theme.background(), QString("#000011"));
        QCOMPARE(theme.negative(), QString("#ff0000"));
        QCOMPARE(theme.accentForeground(), QString("white"));
    }

    void themeReadsNoctalia()
    {
        QTemporaryDir dir;
        append(dir.filePath("noctalia/colors.json"),
               "{\"mPrimary\": \"#d9803c\", \"mSurface\": \"#1c1611\", \"mOnSurface\": \"#fdfceb\", \"mError\": \"#f4514f\"}");
        Theme theme(dir.filePath("omarchy"), dir.filePath("noctalia/colors.json"));
        QCOMPARE(theme.source(), QString("noctalia"));
        QCOMPARE(theme.accent(), QString("#d9803c"));
        QCOMPARE(theme.background(), QString("#1c1611"));
        QCOMPARE(theme.foreground(), QString("#fdfceb"));
        QCOMPARE(theme.negative(), QString("#f4514f"));

        // A PyreOS palette file (roles in snake_case under "dark") reads too.
        Theme::Palette palette;
        append(dir.filePath("palette.json"), "{\"version\": 2, \"dark\": {\"primary\": \"#66abe5\", \"surface\": \"#101820\"}}");
        QVERIFY(Theme::readNoctalia(dir.filePath("palette.json"), &palette));
        QCOMPARE(palette.accent, QString("#66abe5"));
        QCOMPARE(palette.background, QString("#101820"));
    }

    void themeFollowsAChange()
    {
        QTemporaryDir dir;
        const QString colors = dir.filePath("noctalia/colors.json");
        append(colors, "{\"mPrimary\": \"#111111\"}");
        Theme theme(dir.filePath("omarchy"), colors);
        QCOMPARE(theme.accent(), QString("#111111"));
        QFile::remove(colors);
        append(colors, "{\"mPrimary\": \"#222222\"}");
        QTRY_COMPARE(theme.accent(), QString("#222222"));
    }

    void themeFollowsHyprlandRounding()
    {
        QTemporaryDir dir;
        const QString response = dir.filePath("response.json"), command = dir.filePath("hyprctl");
        append(command, "#!/bin/sh\ncat '" + response.toUtf8() + "'\n");
        QVERIFY(QFile::setPermissions(command, QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner));
        append(response, "{\"int\":0}");

        Theme theme(dir.filePath("omarchy"), dir.filePath("noctalia/colors.json"), nullptr, command);
        QCOMPARE(theme.radius(), 0);
        QFile::remove(response);
        append(response, "{\"int\":6}");
        QTRY_COMPARE(theme.radius(), 6);
    }

    // --- Translator -------------------------------------------------------

    void translatorFallsBackToEnglish()
    {
        QTemporaryDir dir;
        Translator translator(dir.path() + "/language", dir.path());
        QCOMPARE(translator.language(), QString("en"));
        QVERIFY(translator.translate("Main", "Settings").isNull());
    }

    void translatorFollowsTheLanguageFile()
    {
        QTemporaryDir dir;
        append(dir.path() + "/language", "pt-BR\n");
        append(dir.path() + "/pt.json", "{\"Stop\": \"Parar\", \"Settings\": \"Definições\"}");
        append(dir.path() + "/pt-BR.json", "{\"Settings\": \"Configurações\"}");

        Translator translator(dir.path() + "/language", dir.path());
        QCOMPARE(translator.language(), QString("pt-BR"));
        QCOMPARE(translator.translate("Main", "Settings"), QString("Configurações"));
        QCOMPARE(translator.translate("Main", "Stop"), QString("Parar"));
        QVERIFY(translator.translate("Main", "Quit").isNull());
    }

private:
    static int replay(const QString &path, Session &session)
    {
        QFile file(path);
        if (!file.open(QIODevice::ReadOnly))
            return -1;
        Parser parser;
        Event event;
        int recognised = 0;
        while (!file.atEnd()) {
            if (parser.parse(QString::fromUtf8(file.readLine()), &event)) {
                session.add(event);
                ++recognised;
            }
        }
        return recognised;
    }

    static void append(const QString &path, const QByteArray &contents)
    {
        QDir().mkpath(QFileInfo(path).absolutePath());
        QFile file(path);
        QVERIFY(file.open(QIODevice::Append));
        file.write(contents);
    }
};

QTEST_MAIN(SwirlTests)
#include "swirl_tests.moc"
