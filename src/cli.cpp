#include "cli.h"

#include <QCoreApplication>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QTextStream>

#include "loglocator.h"
#include "logtailer.h"
#include "parser.h"
#include "session.h"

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
    Session session;
    session.setCosts(options.costs);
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

    if (options.json) {
        QJsonObject root = session.toJson();
        root["lines"] = lines;
        root["recognised"] = recognised;
        root["patterns"] = parser.name();
        if (options.events)
            root["events"] = events;
        out() << QJsonDocument(root).toJson(QJsonDocument::Indented);
    } else {
        printSummary(session);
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
        "\n"
        "Options:\n"
        "  --cps <pec>        cost per shot in PEC (decay + ammo burn / 100)\n"
        "  --cph <pec>        cost per heal in PEC\n"
        "  --avatar <name>    your avatar, to count your own globals\n"
        "  --patterns <file>  use another pattern file (e.g. for the Unreal client)\n"
        "  --events           list every recognised event (replay)\n"
        "  --from-start       read the whole log first (tail)\n"
        "  --json             machine-readable output\n");
}

bool Cli::handles(const QStringList &arguments) {
    const QString command = arguments.value(1);
    return QStringList{"replay", "tail", "locate", "patterns", "help", "--help", "-h", "--version"}.contains(command);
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
    err() << usage();
    return 1;
}
