#include "cli.h"

#include <QCoreApplication>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QTextStream>

#include "gear.h"
#include "loglocator.h"
#include "logtailer.h"
#include "parser.h"
#include "session.h"
#include "store.h"

#include <QHash>
#include <QRegularExpression>
#include <algorithm>

namespace {

QTextStream &out() {
    static QTextStream stream(stdout);
    return stream;
}

QTextStream &err() {
    static QTextStream stream(stderr);
    return stream;
}

struct Options {
    QStringList positional;
    bool json = false;
    bool events = false;
    bool fromStart = false;
    Costs costs;
    QString avatar;
    QString patterns;
    QString slot;
    QString weapon, amp, heal;
    int limit = 0;
};

bool parseOptions(const QStringList &args, Options *options, QString *error) {
    for (int i = 0; i < args.size(); ++i) {
        const QString &arg = args[i];
        auto value = [&](const char *name) -> QString {
            if (i + 1 >= args.size()) {
                *error = QStringLiteral("%1 needs a value").arg(name);
                return {};
            }
            return args[++i];
        };
        if (arg == "--json") options->json = true;
        else if (arg == "--events") options->events = true;
        else if (arg == "--from-start") options->fromStart = true;
        else if (arg == "--cps") options->costs.perShotPec = value("--cps").toDouble();
        else if (arg == "--cph") options->costs.perHealPec = value("--cph").toDouble();
        else if (arg == "--avatar") options->avatar = value("--avatar");
        else if (arg == "--patterns") options->patterns = value("--patterns");
        else if (arg == "--slot") options->slot = value("--slot");
        else if (arg == "--weapon") options->weapon = value("--weapon");
        else if (arg == "--amp") options->amp = value("--amp");
        else if (arg == "--heal") options->heal = value("--heal");
        else if (arg == "--limit") options->limit = value("--limit").toInt();
        else if (arg.startsWith("--")) *error = QStringLiteral("unknown option %1").arg(arg);
        else options->positional << arg;
        if (!error->isEmpty())
            return false;
    }
    return true;
}

bool loadParser(const Options &options, Parser *parser) {
    if (options.patterns.isEmpty())
        return true;
    QString error;
    if (!parser->load(options.patterns, &error)) {
        err() << "swirl: " << options.patterns << ": " << error << Qt::endl;
        return false;
    }
    return true;
}

QString ped(double value) { return QString::number(value, 'f', 2) + " PED"; }

void printSummary(const Session &s) {
    out() << "Hunt " << s.started().toString("yyyy-MM-dd HH:mm") << " - " << s.lastSeen().toString("HH:mm")
          << QString(" (%1 h)").arg(s.hours(), 0, 'f', 2) << Qt::endl;
    out() << QString("  Shots %1  hits %2 (%3%)  crits %4 (%5%)  kills %6  heals %7  deaths %8")
                 .arg(s.shots()).arg(s.hits()).arg(s.hitRate(), 0, 'f', 1).arg(s.crits())
                 .arg(s.critRate(), 0, 'f', 1).arg(s.kills()).arg(s.heals()).arg(s.deaths())
          << Qt::endl;
    out() << "  Loot (TT)  " << ped(s.lootPed()) << Qt::endl;
    if (s.costs().perShotPec > 0) {
        out() << "  Cost       " << ped(s.costPed()) << Qt::endl;
        out() << "  Net        " << ped(s.netPed())
              << QString("   return %1%").arg(s.returnPercent(), 0, 'f', 2) << Qt::endl;
        out() << QString("  Damage per PEC %1").arg(s.damagePerPec(), 0, 'f', 3) << Qt::endl;
    } else {
        out() << "  (pass --cps <PEC per shot> to see cost, net and return)" << Qt::endl;
    }
    if (s.missionPed() > 0)
        out() << "  Mission rewards " << ped(s.missionPed()) << " (not counted as loot)" << Qt::endl;
    if (s.enhancerBreaks() > 0)
        out() << QString("  Enhancers broke %1 (shrapnel %2)").arg(s.enhancerBreaks()).arg(ped(s.enhancerShrapnelPed()))
              << Qt::endl;
    if (!s.skills().isEmpty()) {
        out() << "  Skills" << Qt::endl;
        for (auto it = s.skills().cbegin(); it != s.skills().cend(); ++it)
            out() << QString("    %1 %2").arg(it.key(), -28).arg(it.value(), 0, 'f', 4) << Qt::endl;
    }
    if (!s.attributes().isEmpty()) {
        out() << "  Attributes" << Qt::endl;
        for (auto it = s.attributes().cbegin(); it != s.attributes().cend(); ++it)
            out() << QString("    %1 %2").arg(it.key(), -28).arg(it.value(), 0, 'f', 4) << Qt::endl;
    }
    if (s.myGlobals() > 0)
        out() << QString("  Your globals %1, HoFs %2").arg(s.myGlobals()).arg(s.myHofs()) << Qt::endl;
}

// Turns --weapon, --amp and --heal into costs from the saved Nexus list.
bool gearCosts(const Options &options, Costs *costs) {
    if (options.weapon.isEmpty() && options.amp.isEmpty() && options.heal.isEmpty())
        return true;
    GearCatalog catalog;
    if (!catalog.load()) {
        err() << "swirl: no item list yet; run \"swirl gear update\" first" << Qt::endl;
        return false;
    }
    auto pick = [&](const QString &name, const char *slot, double *cost) {
        if (name.isEmpty())
            return true;
        auto gear = catalog.find(name, slot);
        if (!gear) {
            const auto close = catalog.search(name, slot, 1);
            if (close.isEmpty()) {
                err() << "swirl: no " << slot << " called " << name << Qt::endl;
                return false;
            }
            gear = close.first();
        }
        err() << slot << ": " << gear->name << " " << QString::number(gear->costPec(), 'f', 3) << " PEC" << Qt::endl;
        *cost += gear->costPec();
        return true;
    };
    double shot = 0, heal = 0;
    if (!pick(options.weapon, "weapon", &shot) || !pick(options.amp, "amp", &shot) || !pick(options.heal, "heal", &heal))
        return false;
    if (!options.weapon.isEmpty())
        costs->perShotPec = shot;
    if (!options.heal.isEmpty())
        costs->perHealPec = heal;
    return true;
}

int replay(const Options &options) {
    if (options.positional.isEmpty()) {
        err() << "swirl replay: give a chat.log file" << Qt::endl;
        return 1;
    }
    QFile file(options.positional.first());
    if (!file.open(QIODevice::ReadOnly)) {
        err() << "swirl replay: cannot open " << file.fileName() << Qt::endl;
        return 1;
    }
    Parser parser;
    if (!loadParser(options, &parser))
        return 1;
    Costs costs = options.costs;
    if (!gearCosts(options, &costs))
        return 1;
    Session session;
    session.setCosts(costs);
    session.setAvatar(options.avatar);

    QJsonArray events;
    int lines = 0, recognised = 0;
    Event event;
    while (!file.atEnd()) {
        const QString line = QString::fromUtf8(file.readLine());
        ++lines;
        if (!parser.parse(line, &event))
            continue;
        ++recognised;
        session.add(event);
        if (options.events) {
            if (options.json)
                events << event.toJson();
            else
                out() << event.time.toString("HH:mm:ss") << "  " << event.type << "  "
                      << QStringList(event.fields.keys()).join(",") << Qt::endl;
        }
    }

    Store store;
    const MarkupBook markup = store.isOpen() ? store.markup() : MarkupBook();
    if (options.json) {
        QJsonObject root = session.toJson();
        root["loot_with_markup_ped"] = session.lootWithMarkup(markup);
        root["return_with_markup_percent"] = session.returnWithMarkup(markup);
        root["lines"] = lines;
        root["recognised"] = recognised;
        root["patterns"] = parser.name();
        if (options.events)
            root["events"] = events;
        out() << QJsonDocument(root).toJson(QJsonDocument::Indented);
    } else {
        printSummary(session);
        const double withMarkup = session.lootWithMarkup(markup);
        if (withMarkup > session.lootPed() + 0.005) {
            out() << "  Loot with markup " << ped(withMarkup);
            if (session.costs().perShotPec > 0)
                out() << QString("   return %1%").arg(session.returnWithMarkup(markup), 0, 'f', 2);
            out() << Qt::endl;
        }
        out() << QString("  %1 of %2 lines recognised (%3 patterns)").arg(recognised).arg(lines).arg(parser.name())
              << Qt::endl;
    }
    return 0;
}

int locate(const Options &options) {
    const auto found = LogLocator().find();
    if (options.json) {
        QJsonArray array;
        for (const auto &f : found)
            array << QJsonObject{{"path", f.path}, {"modified", f.modified.toString(Qt::ISODate)},
                                 {"size", f.size}, {"source", f.source}};
        out() << QJsonDocument(array).toJson(QJsonDocument::Indented);
    } else if (found.isEmpty()) {
        out() << "No chat.log found. In the game, turn on Options > HUD > Main Chat Logging." << Qt::endl;
    } else {
        for (const auto &f : found)
            out() << f.modified.toString("yyyy-MM-dd HH:mm") << "  " << f.source << "  " << f.path << Qt::endl;
    }
    return found.isEmpty() ? 1 : 0;
}

int tail(const Options &options) {
    QString path = options.positional.value(0);
    if (path.isEmpty()) {
        const auto found = LogLocator().find();
        if (found.isEmpty()) {
            err() << "swirl tail: no chat.log found; give its path" << Qt::endl;
            return 1;
        }
        path = found.first().path;
    }
    static Parser parser;
    if (!loadParser(options, &parser))
        return 1;
    static LogTailer tailer;
    const bool json = options.json;
    QObject::connect(&tailer, &LogTailer::lines, [json](const QStringList &lines) {
        Event event;
        for (const QString &line : lines) {
            if (!parser.parse(line, &event))
                continue;
            if (json)
                out() << QJsonDocument(event.toJson()).toJson(QJsonDocument::Compact) << Qt::endl;
            else
                out() << event.time.toString("HH:mm:ss") << "  " << event.type << "  " << event.raw.mid(20)
                      << Qt::endl;
        }
    });
    if (!tailer.start(path, options.fromStart)) {
        err() << "swirl tail: cannot follow " << path << Qt::endl;
        return 1;
    }
    err() << "Following " << path << " (Ctrl+C to stop)" << Qt::endl;
    return QCoreApplication::exec();
}

int patterns(const Options &options) {
    Parser parser;
    if (!loadParser(options, &parser))
        return 1;
    out() << parser.name() << ": " << parser.ruleCount() << " rules" << Qt::endl;
    return 0;
}

int gear(const Options &options) {
    GearCatalog catalog;
    catalog.load();
    if (options.positional.value(0) == "update") {
        static GearUpdater updater(&catalog);
        int code = 0;
        QObject::connect(&updater, &GearUpdater::finished, [&](bool ok, const QString &message) {
            if (ok)
                out() << catalog.size() << " items saved to " << catalog.path() << Qt::endl;
            else
                err() << "swirl gear update: " << message << Qt::endl;
            code = ok ? 0 : 1;
            QCoreApplication::exit(code);
        });
        err() << "Downloading from " << GearUpdater::apiBase() << " ..." << Qt::endl;
        updater.update();
        QCoreApplication::exec();
        return code;
    }
    if (catalog.size() == 0) {
        err() << "swirl gear: no item list yet; run \"swirl gear update\" first" << Qt::endl;
        return 1;
    }
    const QString query = options.positional.join(' ');
    const QStringList slotNames = options.slot.isEmpty() ? QStringList{"weapon", "amp", "heal"} : QStringList{options.slot};
    QJsonArray array;
    for (const QString &slot : slotNames) {
        for (const Gear &gear : catalog.search(query, slot, options.limit > 0 ? options.limit : 10)) {
            if (options.json) {
                array << QJsonObject{{"slot", slot}, {"name", gear.name}, {"decay_pec", gear.decayPec},
                                     {"ammo_burn", gear.ammoBurn}, {"cost_pec", gear.costPec()},
                                     {"efficiency", gear.efficiency}, {"max_heal", gear.maxHeal}};
            } else {
                out() << QString("%1  %2 PEC").arg(slot, -6).arg(gear.costPec(), 8, 'f', 3);
                if (gear.efficiency > 0)
                    out() << QString("  %1%").arg(gear.efficiency, 5, 'f', 1);
                else
                    out() << "       ";
                out() << "  " << gear.name << Qt::endl;
            }
        }
    }
    if (options.json)
        out() << QJsonDocument(array).toJson(QJsonDocument::Indented);
    return 0;
}

int markupCommand(const Options &options) {
    Store store;
    if (!store.isOpen()) {
        err() << "swirl markup: " << store.error() << Qt::endl;
        return 1;
    }
    const QString action = options.positional.value(0);
    if (action == "set") {
        const auto markup = MarkupBook::parseValue(options.positional.value(1), options.positional.value(2));
        if (!markup) {
            err() << "swirl markup set: give an item and a markup such as 104.5% or +12.50" << Qt::endl;
            return 1;
        }
        store.setMarkup(*markup);
        out() << markup->item << "  " << markup->text() << Qt::endl;
        return 0;
    }
    if (action == "remove") {
        return store.removeMarkup(options.positional.mid(1).join(' ')) ? 0 : 1;
    }
    if (action == "import") {
        QFile file;
        const QString path = options.positional.value(1, "-");
        if (path == "-" ? !file.open(stdin, QIODevice::ReadOnly) : (file.setFileName(path), !file.open(QIODevice::ReadOnly))) {
            err() << "swirl markup import: cannot read " << path << Qt::endl;
            return 1;
        }
        QStringList skipped;
        const auto read = MarkupBook::parse(QString::fromUtf8(file.readAll()), &skipped);
        for (const Markup &markup : read)
            store.setMarkup(markup);
        out() << read.size() << " items read" << Qt::endl;
        for (const QString &line : skipped)
            err() << "skipped: " << line << Qt::endl;
        return read.isEmpty() ? 1 : 0;
    }
    QJsonArray array;
    for (const Markup &markup : store.markup().all()) {
        if (options.json)
            array << QJsonObject{{"item", markup.item}, {"value", markup.value}, {"absolute", markup.absolute},
                                 {"updated", markup.updated.toString(Qt::ISODate)}};
        else
            out() << QString("%1  %2").arg(markup.text(), 9).arg(markup.item) << Qt::endl;
    }
    if (options.json)
        out() << QJsonDocument(array).toJson(QJsonDocument::Indented);
    return 0;
}

int historyCommand(const Options &options) {
    Store store;
    if (!store.isOpen()) {
        err() << "swirl history: " << store.error() << Qt::endl;
        return 1;
    }
    const MarkupBook markup = store.markup();
    QJsonArray array;
    for (const auto &row : store.sessions()) {
        const QJsonObject &s = row.summary;
        double withMarkup = 0;
        const QJsonObject items = s.value("loot_by_item").toObject();
        const QJsonObject quantities = s.value("loot_qty_by_item").toObject();
        for (auto it = items.begin(); it != items.end(); ++it)
            withMarkup += markup.apply(it.key(), it.value().toDouble(), quantities.value(it.key()).toDouble());
        const double cost = s.value("cost_ped").toDouble();
        if (options.json) {
            QJsonObject o = s;
            o["id"] = row.id;
            o["loadout"] = row.loadout;
            o["loot_with_markup_ped"] = withMarkup;
            array << o;
            continue;
        }
        out() << QString("#%1  %2  %3 h  kills %4  loot %5  cost %6  return %7%  with markup %8%  %9")
                     .arg(row.id, -4)
                     .arg(row.started.toString("yyyy-MM-dd HH:mm"))
                     .arg(s.value("hours").toDouble(), 5, 'f', 2)
                     .arg(s.value("kills").toInt(), 4)
                     .arg(s.value("loot_ped").toDouble(), 8, 'f', 2)
                     .arg(cost, 8, 'f', 2)
                     .arg(cost > 0 ? 100 * s.value("loot_ped").toDouble() / cost : 0, 6, 'f', 1)
                     .arg(cost > 0 ? 100 * withMarkup / cost : 0, 6, 'f', 1)
                     .arg(row.loadout)
              << Qt::endl;
    }
    if (options.json)
        out() << QJsonDocument(array).toJson(QJsonDocument::Indented);
    return 0;
}

// Lists the lines Swirl doesn't count, grouped by their shape (numbers
// replaced by #), most frequent first: the quickest way to write a pattern
// file for a new client or a language Swirl doesn't know.
int unmatched(const Options &options) {
    if (options.positional.isEmpty()) {
        err() << "swirl unmatched: give a chat.log file" << Qt::endl;
        return 1;
    }
    QFile file(options.positional.first());
    if (!file.open(QIODevice::ReadOnly)) {
        err() << "swirl unmatched: cannot open " << file.fileName() << Qt::endl;
        return 1;
    }
    Parser parser;
    if (!loadParser(options, &parser))
        return 1;
    static const QRegularExpression timestamp(QStringLiteral("^\\d{4}-\\d{2}-\\d{2}[ T]\\d{2}:\\d{2}:\\d{2}\\s*"));
    static const QRegularExpression digits(QStringLiteral("\\d+(?:[.,]\\d+)*"));
    struct Shape {
        int count = 0;
        QString kind;
        QString example;
    };
    QHash<QString, Shape> shapes;
    Event event;
    int unknown = 0, skipped = 0;
    while (!file.atEnd()) {
        QString line = QString::fromUtf8(file.readLine()).trimmed();
        const Parser::Kind kind = parser.classify(line, &event);
        if (kind != Parser::Kind::Unknown && kind != Parser::Kind::Skipped)
            continue;
        kind == Parser::Kind::Unknown ? ++unknown : ++skipped;
        QString shape = line;
        shape.remove(timestamp);
        shape.replace(digits, "#");
        Shape &entry = shapes[shape];
        if (entry.count++ == 0) {
            entry.kind = kind == Parser::Kind::Unknown ? "unknown format" : "not counted";
            entry.example = line;
        }
    }
    QList<QPair<QString, Shape>> sorted;
    for (auto it = shapes.cbegin(); it != shapes.cend(); ++it)
        sorted << qMakePair(it.key(), it.value());
    std::sort(sorted.begin(), sorted.end(), [](const auto &a, const auto &b) { return a.second.count > b.second.count; });
    const int limit = options.limit > 0 ? options.limit : 40;
    if (options.json) {
        QJsonArray array;
        for (const auto &entry : sorted.mid(0, limit))
            array << QJsonObject{{"shape", entry.first}, {"count", entry.second.count},
                                 {"kind", entry.second.kind}, {"example", entry.second.example}};
        out() << QJsonDocument(QJsonObject{{"unknown_format", unknown}, {"not_counted", skipped}, {"shapes", array}})
                     .toJson(QJsonDocument::Indented);
        return 0;
    }
    out() << unknown << " lines in an unknown format, " << skipped << " system lines not counted" << Qt::endl;
    for (const auto &entry : sorted.mid(0, limit))
        out() << QString("%1  %2  %3").arg(entry.second.count, 6).arg(entry.second.kind, -14).arg(entry.first) << Qt::endl;
    return 0;
}

} // namespace

QString Cli::usage() {
    return QStringLiteral(
        "Usage: swirl [command] [options]\n"
        "\n"
        "  swirl                     open the tracker window\n"
        "  swirl replay <chat.log>   summarise a log: loot, cost, return, skills\n"
        "  swirl tail [chat.log]     print events live as the game writes them\n"
        "  swirl locate              list chat.log files in Proton, Wine and Lutris prefixes\n"
        "  swirl patterns            check a pattern file (with --patterns)\n"
        "  swirl unmatched <log>     list the lines Swirl doesn't count, by shape\n"
        "  swirl gear update         download weapon, amp and heal lists from Entropia Nexus\n"
        "  swirl gear <words>        find an item and its cost per use (--slot weapon|amp|heal)\n"
        "  swirl markup              list your markup entries\n"
        "  swirl markup set <item> <value>   e.g. \"Animal Oil Residue\" 104.5%, or +12.50\n"
        "  swirl markup import [file|-]      one \"item value\" per line\n"
        "  swirl markup remove <item>\n"
        "  swirl history             list saved sessions\n"
        "\n"
        "Options:\n"
        "  --cps <pec>        cost per shot in PEC (decay + ammo burn / 100)\n"
        "  --cph <pec>        cost per heal in PEC\n"
        "  --weapon <name>    cost per shot from the item list (with --amp <name>)\n"
        "  --heal <name>      cost per heal from the item list\n"
        "  --avatar <name>    your avatar, to count your own globals\n"
        "  --patterns <file>  use another pattern file (e.g. for the Unreal client)\n"
        "  --events           list every recognised event (replay)\n"
        "  --from-start       read the whole log first (tail)\n"
        "  --json             machine-readable output\n");
}

bool Cli::handles(const QStringList &arguments) {
    const QString command = arguments.value(1);
    return QStringList{"replay", "tail", "locate", "patterns", "unmatched", "gear", "markup", "history",
                       "help", "--help", "-h", "--version"}.contains(command);
}

int Cli::run(const QStringList &arguments) {
    const QString command = arguments.value(1);
    if (command == "help" || command == "--help" || command == "-h") {
        out() << usage();
        return 0;
    }
    if (command == "--version") {
        out() << "swirl " << QCoreApplication::applicationVersion() << Qt::endl;
        return 0;
    }
    Options options;
    QString error;
    if (!parseOptions(arguments.mid(2), &options, &error)) {
        err() << "swirl " << command << ": " << error << Qt::endl;
        return 1;
    }
    if (command == "replay") return replay(options);
    if (command == "tail") return tail(options);
    if (command == "locate") return locate(options);
    if (command == "patterns") return patterns(options);
    if (command == "unmatched") return unmatched(options);
    if (command == "gear") return gear(options);
    if (command == "markup") return markupCommand(options);
    if (command == "history") return historyCommand(options);
    err() << usage();
    return 1;
}
