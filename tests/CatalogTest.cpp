// What needs no window: the catalog, the filter, listings, paths and presets.
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonValue>
#include <QRegularExpression>

#include "CatalogFile.hpp"
#include "Edits.hpp"
#include "Filter.hpp"
#include "Fixture.hpp"
#include "Format.hpp"
#include "Listing.hpp"
#include "Marks.hpp"
#include "Paths.hpp"
#include "Preset.hpp"
#include "Settings.hpp"
#include "TextFile.hpp"

class CatalogTest : public QObject {
    Q_OBJECT
    Fixture fx;
    Catalog c = fx.catalog();

    Launch plan(const QString& id, int variant, const QString& machine) const {
        const Program* p = c.find(id);
        return preset::plan(c, *p, p->variants[variant], machine);
    }
    // A catalog with one program that has these steps.
    Catalog only(const QByteArray& load, const QString& machine = "PC-1600", const QByteArray& needs = {}) const {
        Catalog one;
        QString error;
        const QByteArray text = "format: vintage-program-catalog\nformat-version: 1\ncatalog-id: t\ncatalog-name: T\ncategories:\n  a: A\nprograms:\n  - id: x\n    name: X\n    tagline: x\n    abstract: x\n"
                                "    category: a\n    requires:\n      machines: [" + machine.toUtf8() + "]\n" + needs + "    load:\n" + load;
        if (!Catalog::parse(text, fx.file(), &one, &error)) qFatal("%s", qPrintable(error));
        return one;
    }
    Launch steps(const QByteArray& load, const QString& machine = "PC-1600", const QByteArray& needs = {}) const {
        const Catalog one = only(load, machine, needs);
        return preset::plan(one, one.programs[0], one.programs[0].variants[0], machine);
    }
    static QStringList ids(const Catalog& c, const Filter& f, const Filter::Launched& launched = {}) {
        QStringList s;
        for (const Program* p : f.apply(c, launched)) s += p->id;
        return s;
    }

    QByteArray edited(const QByteArray& text, const QList<edits::Change>& changes, QString* why = nullptr) const {
        QByteArray out;
        Catalog result;
        QString error;
        const bool ok = edits::edit(text, fx.file(), changes, &out, &result, &error);
        if (why) *why = error;
        else if (!ok) qFatal("%s", qPrintable(error));
        return out;
    }

private slots:
    void reads() {
        QCOMPARE(c.name, "Test");
        QCOMPARE(c.programs.size(), 3);
        const Program& snake = *c.find("snake");
        QVERIFY(snake.single());
        QCOMPARE(snake.abstract, "First paragraph.\n\nSecond paragraph.");
        QCOMPARE(snake.pictures(snake.variants[0]).size(), 1);
        const Program& disk = *c.find("disk");
        QCOMPARE(disk.variants[0].needs.machines, QStringList({"PC-1600", "PC-1500"}));   // from the program
        QCOMPARE(disk.variants[1].needs.machines, QStringList({"PC-1600"}));              // replaced
        QCOMPARE(disk.variants[1].language, QStringList({"de"}));
        QCOMPARE(disk.variantsFor("PC-1500"), QList<int>({0}));
        QCOMPARE(disk.variantsFor({}), QList<int>({0, 1}));
    }
    void namesTheLine_data() {
        QTest::addColumn<QByteArray>("from");
        QTest::addColumn<QByteArray>("to");
        QTest::newRow("unknown key") << QByteArray("    instructions: snake.md") << QByteArray("    instruction: snake.md");
        QTest::newRow("version") << QByteArray("format-version: 1") << QByteArray("format-version: 99");
        QTest::newRow("step") << QByteArray("      - basic: snake.bas") << QByteArray("      - basci: snake.bas");
        QTest::newRow("download") << QByteArray("    authors: [Ann]") << QByteArray("    download: Facebook");
    }
    void namesTheLine() {
        QFETCH(QByteArray, from);
        QFETCH(QByteArray, to);
        QByteArray t = Fixture::text();
        const qsizetype at = t.indexOf(from);
        QVERIFY(at >= 0);
        t.replace(at, from.size(), to);
        Catalog bad;
        QString error;
        QVERIFY(!Catalog::parse(t, fx.file(), &bad, &error));
        const QString line = QString("line %1:").arg(t.left(at).count('\n') + 1);
        QVERIFY2(error.startsWith(line), qPrintable(error + " / " + line));
    }
    void filters() {
        const auto ids = [&](const Filter& f) { return CatalogTest::ids(c, f); };
        QCOMPARE(ids({}), QStringList({"byhand", "disk", "snake"}));
        Filter f;
        f.search = "eat";
        QCOMPARE(ids(f), QStringList({"snake"}));
        f = {};
        f.category = "tools";
        QCOMPARE(f.perCategory(c, {}).value(""), 3);
        QCOMPARE(f.perCategory(c, {}).value("games"), 1);
        QCOMPARE(f.perMachine(c, {}).value("PC-1500"), 1);
        f.sound = true;
        QCOMPARE(ids(f), QStringList({"disk"}));
        f = {};
        f.kind = Filter::Code;
        QCOMPARE(ids(f), QStringList({"disk"}));
        f = {};
        f.help = true;
        QVERIFY(ids(f).contains("snake"));
        QVERIFY(!ids(f).contains("byhand"));
    }
    void readsMarks() {
        QByteArray t = Fixture::text();
        t.replace("    tested: [emulator]\n", "    tested: [emulator]\n    rating: 5\n    work: { launch: ok, note: 'a: b' }\n");
        Catalog m;
        QString error;
        QVERIFY2(Catalog::parse(t, fx.file(), &m, &error), qPrintable(error));
        const Program& p = *m.find("snake");
        QCOMPARE(p.rating, 5);
        QCOMPARE(p.variants[0].work.parts[Work::Launch], Work::Ok);
        QCOMPARE(p.variants[0].work.note, "a: b");
        QCOMPARE(p.status(), Program::Started);
        for (const char* bad : {"rating: 6", "rating: 0", "work: { launch: done }", "work: { sound: ok }", "launched: 1"}) {
            QByteArray u = Fixture::text();
            u.replace("    tested: [emulator]\n", QByteArray("    ") + bad + "\n");
            QVERIFY2(!Catalog::parse(u, fx.file(), &m, &error), bad);
        }
        // With variants, they stand in these
        QByteArray u = Fixture::text();
        u.replace("    variants:\n", "    work: { launch: ok }\n    variants:\n");
        QVERIFY(!Catalog::parse(u, fx.file(), &m, &error));
    }
    void needsAnIdOfTheCatalog() {
        Catalog m;
        QString error;
        for (const char* id : {"", "catalog-id: A b\n", "catalog-id: a.b\n"}) {
            QVERIFY2(!Catalog::parse(Fixture::text().replace("catalog-id: test\n", id), fx.file(), &m, &error), id);
            QVERIFY2(error.contains("catalog-id"), qPrintable(error));
        }
        QCOMPARE(c.id, "test");
    }
    void calculators() {
        Catalog m;
        QString error;
        const QByteArray t = Fixture::text() + Fixture::calculator();
        QVERIFY2(Catalog::parse(t, fx.file(), &m, &error), qPrintable(error));
        const Program& p = *m.find("sum");
        const Variant& v = p.variants[0];
        QVERIFY(v.load.isEmpty() && v.keystrokes() && p.hasProgram() && !v.basic() && !v.code());
        QCOMPARE(v.needs.phrases(), QStringList({"ML module", "PC-100C"}));
        Filter f;
        f.kind = Filter::Keystrokes;
        QCOMPARE(ids(m, f), QStringList({"sum"}));
        Launch l = preset::plan(m, p, v, "TI-59");
        QCOMPARE(l.product, Product::CalcU59);
        QCOMPARE(l.refusal, "The preset sum.ti59 is missing.");
        fx.write("sum.ti59", "model: TI-59\n");
        l = preset::plan(m, p, v, "TI-59");
        QVERIFY(l.possible() && l.text.isEmpty());
        QCOMPARE(l.file, fx.at("sum.ti59"));
        QCOMPARE(l.loaded, QStringList{"sum.ti59"});
        QCOMPARE(preset::plan(m, p, v, "TI-58").refusal, "The catalog names no preset for the TI-58.");
        QCOMPARE(preset::plan(m, *m.find("snake"), m.find("snake")->variants[0], "PC-1600").product, Product::CalcU1600);
        // The other way round, and a pocket computer without steps
        QByteArray u = QByteArray(t).replace("[TI-59]", "[TI-58, TI-58C]").replace("sum.ti59", "sum.ti58c");
        QVERIFY(Catalog::parse(u, fx.file(), &m, &error));
        QVERIFY(!preset::plan(m, *m.find("sum"), m.find("sum")->variants[0], "TI-58").possible());
        QVERIFY(Catalog::parse(QByteArray(t).replace("[TI-59]", "[PC-1500]"), fx.file(), &m, &error));
        QCOMPARE(preset::plan(m, *m.find("sum"), m.find("sum")->variants[0], "PC-1500").refusal, "The catalog names no preset for the PC-1500, and no steps.");
        // Steps can go if there is a preset, and come back
        u = edited(Fixture::text(), {{"snake", {}, {"presets"}, edits::list({"a.pc1600"})}, {"snake", {}, {"load"}, {}}});
        QVERIFY2(!u.contains("snake.bas\n      - type: RUN"), u);
        QString why;
        edited(Fixture::text(), {{"snake", {}, {"load"}, {}}}, &why);
        QVERIFY2(why.contains("\"load\" is missing"), qPrintable(why));
    }
    void versionAndYear() {
        Catalog m;
        QString error;
        QByteArray t = Fixture::text();
        t.replace("    language: [de]\n", "    version: \"1.10\"\n    year: 1986\n    language: [de]\n");
        t.replace("        name: Big\n", "        name: Big\n        year: 1993\n");
        QVERIFY2(Catalog::parse(t, fx.file(), &m, &error), qPrintable(error));
        const auto& v = m.find("disk")->variants;
        QCOMPARE(v[0].version, "1.10");
        QCOMPARE(v[0].year, 1986);
        QCOMPARE(v[1].version, "1.10");   // the program's
        QCOMPARE(v[1].year, 1993);
        QCOMPARE(v[1].own, QStringList({"year", "requires"}));
        QCOMPARE(m.find("snake")->variants[0].year, 0);
        Filter f;
        f.search = "1993";
        QCOMPARE(ids(m, f), QStringList({"disk"}));
        for (const char* bad : {"year: 93", "year: 19930", "year: early", "year: 1993-05"})
            QVERIFY2(!Catalog::parse(Fixture::text().replace("    language: [de]\n", QByteArray("    ") + bad + '\n'), fx.file(), &m, &error), bad);
    }
    void countsLaunches() {
        const QString file = fx.at("folder/of its own/settings.ini");
        {
            Settings s(file);
            QCOMPARE(s.launches("a", "x", {}), 0);
            QVERIFY(s.launched("a").isEmpty());
            QVERIFY(s.countLaunch("a", "x", {}) && s.countLaunch("a", "x", {}) && s.countLaunch("a", "y", "big") && s.countLaunch("b", "x", {}));
        }
        const Settings s(file);
        QCOMPARE(s.launches("a", "x", {}), 2);
        QCOMPARE(s.launches("a", "y", "big"), 1);
        QCOMPARE(s.launches("a", "y", "small"), 0);
        QCOMPARE(s.launches("b", "x", {}), 1);
        QCOMPARE(s.launched("a"), Filter::Launched({"x", "y"}));
        QCOMPARE(s.launched("b"), Filter::Launched({"x"}));
        QFile text(file);
        QVERIFY(text.open(QIODevice::ReadOnly));
        const QByteArray t = text.readAll();
        QVERIFY2(t.contains("[launched]") && t.contains("a.x=2") && t.contains("a.y.big=1"), t);
    }
    void status() {
        Program p = *c.find("disk");
        QCOMPARE(p.status(), Program::New);
        for (auto& s : p.variants[0].work.parts) s = Work::GivenUp;
        QCOMPARE(p.status(), Program::Started);   // the other edition
        for (auto& s : p.variants[1].work.parts) s = Work::Ok;
        QCOMPARE(p.status(), Program::Done);
        p.variants[1].work.parts[2] = Work::Todo;
        QCOMPARE(p.status(), Program::Todo);
    }
    void filtersMarks() {
        Catalog m = c;
        m.programs[0].rating = 5;
        m.programs[1].rating = 3;
        m.programs[2].variants[0].work.parts[0] = Work::Todo;
        const auto ids = [&](const Filter& f) { return CatalogTest::ids(m, f); };
        Filter f;
        f.category = Filter::kFavorites;
        QCOMPARE(ids(f), QStringList({"snake"}));
        QCOMPARE(f.perCategory(m, {}).value(Filter::kFavorites), 1);
        f = {};
        f.rating = 3;
        QCOMPARE(ids(f), QStringList({"disk", "snake"}));
        f.rating = Filter::kNotRated;
        QCOMPARE(ids(f), QStringList({"byhand"}));
        f = {};
        f.neverLaunched = true;
        QCOMPARE(CatalogTest::ids(m, f, {"disk"}), QStringList({"byhand", "snake"}));
        f = {};
        f.status = Program::Todo;
        QCOMPARE(ids(f), QStringList({"byhand"}));
    }
    // One change after the other; each may touch its own lines only.
    void writesMarks() {
        using marks::Change;
        QByteArray t = Fixture::text();
        t.replace("    load:\n      - basic: snake.bas\n      - type", "    # How it starts\n    load:   # steps\n      - basic: snake.bas\n      - type");
        const QByteArray original = t;
        const auto change = [&](const Change& x) {
            QByteArray out;
            Catalog result;
            QString error;
            if (!edits::edit(t, fx.file(), marks::changes(x), &out, &result, &error)) qFatal("%s", qPrintable(error));
            t = out;
        };
        const auto state = [](const QString& p, const QString& v, Work::Part part, Work::State s) {
            return Change{Change::State, p, v, 0, part, s, {}};
        };
        const auto note = [](const QString& p, const QString& v, const QString& s) {
            return Change{Change::Note, p, v, 0, {}, {}, marks::line(s)};
        };
        change({Change::Rating, "snake", {}, 4, {}, {}, {}});
        change(state("snake", {}, Work::Pictures, Work::Ok));
        change(note("snake", {}, "Explain: the #1"));
        change(state("snake", {}, Work::Launch, Work::GivenUp));
        QVERIFY2(t.contains("    work:\n      launch: given-up\n      pictures: ok\n      note: 'Explain: the #1'\n    # How it starts\n    load:   # steps\n"), t);
        QVERIFY(t.contains("    rating: 4\n"));
        change({Change::Rating, "disk", {}, 5, {}, {}, {}});
        change(state("disk", "big", Work::Program, Work::Todo));
        QVERIFY2(t.contains("          ram: 80\n        work:\n          program: todo\n        load:\n"), t);
        QVERIFY(t.contains("    rating: 5\n    variants:\n"));
        // All taken away again
        change({Change::Rating, "snake", {}, 0, {}, {}, {}});
        change({Change::Rating, "disk", {}, 0, {}, {}, {}});
        change(state("snake", {}, Work::Launch, Work::Unchecked));
        change(state("snake", {}, Work::Pictures, Work::Unchecked));
        change(note("snake", {}, ""));
        change(state("disk", "big", Work::Program, Work::Unchecked));
        QCOMPARE(t, original);
    }
    void writesMarksInOtherLayouts() {
        using marks::Change;
        const Change fixed{Change::State, "snake", {}, 0, Work::Program, Work::Fixed, {}};
        const auto with = [&](const QByteArray& keys, const Change& x) {
            QByteArray t = Fixture::text(), out;
            t.replace("    tested: [emulator]\n", keys);
            Catalog result;
            QString error;
            return edits::edit(t, fx.file(), marks::changes(x), &out, &result, &error) ? out : error.toUtf8();
        };
        QVERIFY(with("    work: { launch: ok, note: 'a: b' }   # mine\n", fixed).contains("    work:   # mine\n      launch: ok\n      program: fixed\n      note: 'a: b'\n"));
        QVERIFY(with("    work:\n      # first\n      program: todo   # soon\n", fixed).contains("    work:\n      # first\n      program: fixed   # soon\n"));
        QByteArray crlf = Fixture::text().replace("\n", "\r\n"), out;
        Catalog result;
        QString error;
        QVERIFY(edits::edit(crlf, fx.file(), marks::changes(fixed), &out, &result, &error));
        QVERIFY(out.contains("    work:\r\n      program: fixed\r\n"));
        QCOMPARE(out.count('\n'), out.count("\r\n"));
        Change gone = fixed;
        gone.program = "gone";
        QVERIFY(with("", gone).contains("no longer has this program"));
    }
    void notes_data() {
        QTest::addColumn<QString>("typed");
        QTest::addColumn<QString>("kept");
        for (const char* s : {"Simple", "It's # one", "yes", "12", "- dash", "[a", "\"quoted\"", "C:\\x: y", "ends:", "'a' and 'b'", "\u00dcber \u2192 80%", "{x}", "2026-12-27", "a \"b # c\" d"})
            QTest::newRow(s) << QString(s) << QString(s);
        QTest::newRow("lines") << " a\nb\t c " << "a b c";
        QTest::newRow("both quotes") << "It's \"x\": y" << QString::fromUtf8("It\u2019s \"x\": y");
        QTest::newRow("quote and backslash") << "'\\n: x" << QString::fromUtf8("\u2019\\n: x");
    }
    void notes() {
        QFETCH(QString, typed);
        QFETCH(QString, kept);
        QCOMPARE(marks::line(typed), kept);
        QByteArray out;
        Catalog result;
        QString error;
        const marks::Change x{marks::Change::Note, "snake", {}, 0, {}, {}, kept};
        QVERIFY2(edits::edit(Fixture::text(), fx.file(), marks::changes(x), &out, &result, &error), qPrintable(error));
        QCOMPARE(result.find("snake")->variants[0].work.note, kept);
    }
    void editsKeys() {
        const QByteArray t = Fixture::text();
        const auto with = [&](const char* from, const char* to) { return QByteArray(t).replace(from, to); };
        QCOMPARE(edited(t, {{"snake", {}, {"name"}, edits::text("Boa: the sequel")}}), with("name: Snake", "name: 'Boa: the sequel'"));
        QCOMPARE(edited(t, {{"snake", {}, {"name"}, edits::text("Snake")}}), t);
        // A text of several lines, longer and shorter
        QCOMPARE(edited(t, {{"snake", {}, {"abstract"}, edits::verbatim("One.\n\nTwo\n# three")}}),
                 with("      First paragraph.\n\n      Second paragraph.\n", "      One.\n\n      Two\n      # three\n"));
        QCOMPARE(edited(t, {{"disk", {}, {"abstract"}, edits::verbatim("Short")}}), with("abstract: Copies files.", "abstract: |\n      Short"));
        // New ones in the order of the format, and away again
        QByteArray u = edited(t, {{"snake", {}, {"details"}, edits::verbatim("More")}, {"snake", {}, {"rights"}, edits::text("Free")},
                                  {"disk", "big", {"tagline"}, edits::text("80 KB")}});
        QVERIFY(u.contains("      Second paragraph.\n    details: |\n      More\n    category: games\n"));
        QVERIFY(u.contains("    rights: Free\n    requires:"));
        QVERIFY(u.contains("        name: Big\n        tagline: '80 KB'\n        requires:"));
        QCOMPARE(edited(u, {{"snake", {}, {"details"}, {}}, {"snake", {}, {"rights"}, {}}, {"disk", "big", {"tagline"}, {}}}), t);
        QCOMPARE(edited(t, {{"snake", {}, {"authors"}, edits::list({"Ann", "Bob, Jr."})}}), with("[Ann]", "[Ann, 'Bob, Jr.']"));
        QCOMPARE(edited(t, {{"byhand", {}, {"known-problem"}, {}}}), with("    known-problem: It is slow\n", ""));
        QString why;
        edited(t, {{"snake", {}, {"name"}, {}}}, &why);
        QVERIFY2(why.contains("\"name\" is missing"), qPrintable(why));
        edited(t, {{"gone", {}, {"name"}, edits::text("x")}}, &why);
        QVERIFY(why.contains("no longer has this program"));
        // Windows' line ends stay
        const QByteArray crlf = edited(QByteArray(t).replace("\n", "\r\n"), {{"snake", {}, {"abstract"}, edits::verbatim("a\nb")}});
        QVERIFY(crlf.contains("abstract: |\r\n      a\r\n      b\r\n    category"));
        QCOMPARE(crlf.count('\n'), crlf.count("\r\n"));
    }
    void editsStepsAndHardware() {
        QByteArray t = Fixture::text();
        t.replace("      - basic: snake.bas\n      - type: RUN\n", "      # the game\n      - basic: snake.bas   # listing\n      # starts it\n      - type: RUN\n");
        Catalog now;
        QString error;
        QVERIFY(Catalog::parse(t, fx.file(), &now, &error));
        QList<Step> l = now.find("snake")->variants[0].load;
        Step code;
        code.kind = Step::MachineCode;
        code.text = "plain.bin";
        code.address = 0xC100;
        l.insert(1, code);
        Step line;
        line.kind = Step::Type;
        line.text = "NEW \"S0:\",&2782";
        line.mode = "pro";
        l.prepend(line);
        const QByteArray u = edited(t, {{"snake", {}, {"load"}, edits::steps(l)}});
        QVERIFY2(u.contains("    load:\n      - type: NEW \"S0:\",&2782\n        mode: pro\n      # the game\n      - basic: snake.bas   # listing\n"
                            "      - machine-code: plain.bin\n        address: 0xC100\n      # starts it\n      - type: RUN\n        mode: run\n    tested:"), u);
        QCOMPARE(edited(u, {{"snake", {}, {"load"}, edits::steps(now.find("snake")->variants[0].load)}}), t);
        // Written differently, but the same
        QCOMPARE(edited(QByteArray(t).replace("0xC110", "0xc110"), {{"disk", "big", {"load"}, edits::steps(now.find("disk")->variants[1].load)}}),
                 QByteArray(t).replace("0xC110", "0xc110"));
        Hardware h = now.find("disk")->variants[1].needs;
        h.printer = {"CE-150", "CE-1600P"};
        h.ram = 0;
        QVERIFY(edited(t, {{"disk", "big", {"requires"}, edits::hardware(h)}}).contains("          machines: [PC-1600]\n          printer: [CE-150, CE-1600P]\n        load:"));
        Document web;
        web.url = "https://example.org/a.pdf";
        web.title = "Manual";
        const QByteArray d = edited(t, {{"disk", {}, {"documents"}, edits::documents(now.find("disk")->documents + QList<Document>{web})}});
        QVERIFY(d.contains("    documents:\n      - { file: disk.pdf, title: Manual, language: [de] }\n      - url: https://example.org/a.pdf\n        title: Manual\n    requires:"));
        QVERIFY(Catalog::parse(d, fx.file(), &now, &error));
        QCOMPARE(now.find("disk")->documents[1], web);
    }
    void noticesOthers() {
        const QByteArray t = Fixture::text(), u = QByteArray(t).replace("Eat and grow", "Other");
        QVERIFY(!edits::untouched(t, u, {{"snake", {}, {"tagline"}, {}}}));
        QVERIFY(edits::untouched(t, u, {{"snake", {}, {"name"}, {}}, {"disk", {}, {"tagline"}, {}}}));
    }
    void formTexts() {
        const QString wide = "One two three\nfour.\n\n- a\n- b\n\n```\nx\n\n  y\n```";
        QCOMPARE(edits::joined(wide), "One two three four.\n\n- a\n- b\n\n```\nx\n\n  y\n```");
        QCOMPARE(edits::wrapped(edits::joined(wide), 14), wide);
        QCOMPARE(edits::wrapped("aaaa bbbb - cccc", 9), "aaaa bbbb -\ncccc");   // no list by accident
        Hardware h;
        h.ram = 80;
        h.slot1 = QStringList{"CE-163F"};
        h.slot1Ram = 32;
        h.printer = QStringList{"CE-150", "CE-1600P"};
        h.other = "a switch";
        QCOMPARE(edits::fields(h), QStringList({"80", "CE-163F, 32 KB", "", "CE-150, CE-1600P", "", "", "a switch"}));
        QCOMPARE(edits::hardware(edits::fields(h)), h);
        // Setup keeps every key: one that it doesn't know would be lost with Save
        const auto fill = [](const char* key, auto& value) {
            if (qstrcmp(key, "machines") == 0) return;   // chosen, not typed
            if constexpr (std::is_same_v<decltype(value), int&>) value = 32;
            else value = {QString(key)};
        };
        Hardware all;
        format::each(all, fill);
        QCOMPARE(edits::hardware(edits::fields(all)), all);
        QVERIFY(edits::isMemory(" 48 kb") && !edits::isMemory("much") && !edits::isMemory("0"));
        QCOMPARE(edits::address("&c0c5"), 0xC0C5);
        QVERIFY(!edits::address("RUN"));
        QCOMPARE(edits::shown(*edits::defines("A=1, B = 0x10")), "A=1, B=16");
        QVERIFY(!edits::defines("A"));
        QCOMPARE(format::kindOf("x/A.ASM"), Step::Assembly);
        QCOMPARE(format::kindOf("a.bbin"), Step::Basic);
        QVERIFY(!format::kindOf("a.pdf"));
        QVERIFY(format::isUrl("https://example.org") && !format::isUrl("https://"));
        QCOMPARE(c.path(c.named(fx.at("x/y.md"))), c.path("x/y.md"));
        QVERIFY(edits::writable("PRINT \"it's\"") && edits::writable("../x  y.bas"));
        QVERIFY(!edits::writable("\"it's\": 1") && !edits::writable("a\nb") && !edits::writable(""));
    }
    void folders() {
        const QByteArray t = Fixture::text().replace("categories:\n", "folders:\n  far: ../far/programs\n  far-img: ../far/programs/img\n  mine: ~/mine\ncategories:\n")
                                 .replace("      - basic: snake.bas\n      - type", "      - basic: $far/a/snake.bas\n      - type");
        Catalog k;
        QString error;
        QVERIFY2(Catalog::parse(t, fx.file(), &k, &error), qPrintable(error));
        QCOMPARE(k.path("$far/a/snake.bas"), k.path("../far/programs/a/snake.bas"));
        QCOMPARE(k.path("$mine/x.bas"), QDir::homePath() + "/mine/x.bas");
        QCOMPARE(k.path("$other/x.bas"), fx.at("$other/x.bas"));   // no such name
        // The closest one, and the catalog's own folder before all of them
        for (const char* name : {"$far/a/snake.bas", "$far-img/a.png", "$mine/x.bas", "snake.md", "img/a.png", "../far/program.bas"})
            QCOMPARE(k.named(k.path(name)), name);
        // Written without quotes
        QVERIFY(edited(t, {{"snake", {}, {"instructions"}, edits::text("$far/a/snake.md")}}).contains("    instructions: $far/a/snake.md\n"));
        for (const char* wrong : {"  Far: x\n", "  far: $mine/x\n"}) {
            QVERIFY(!Catalog::parse(Fixture::text().replace("categories:\n", QByteArray("folders:\n") + wrong + "categories:\n"), fx.file(), &k, &error));
            QVERIFY2(error.startsWith("line 6"), qPrintable(error));
        }
    }
    void formatAsInTheSchema() {
        QFile f(SCHEMA);
        QVERIFY(f.open(QIODevice::ReadOnly));
        const QJsonValue defs = QJsonDocument::fromJson(f.readAll())["$defs"];
        const auto sorted = [](QStringList l) {
            l.removeDuplicates();
            l.sort();
            return l;
        };
        const auto names = [](const auto& l) { return QStringList(std::begin(l), std::end(l)); };
        const auto keys = [](const QJsonValue& v) { return v["properties"].toObject().keys(); };
        const auto values = [](const QJsonValue& v) { return v["enum"].toVariant().toStringList(); };
        QCOMPARE(format::kMachines, values(defs["machines"]["items"]));
        const QStringList program = keys(defs["program"]), variant = keys(defs["program"]["properties"]["variants"]["items"]);
        QStringList entry, hardware;
        for (const QByteArray& k : format::kEntry) entry += k;
        QCOMPARE(sorted(entry), sorted(program + variant));
        for (const char* k : format::kReplaced) QVERIFY2(program.contains(k) && variant.contains(k), k);
        for (const auto& k : format::kHardware) hardware += k.key;
        QCOMPARE(sorted(hardware), sorted(keys(defs["requires"]) + keys(defs["hardware"])));
        // Each step by its first key
        QStringList steps;
        for (const QJsonValue& s : defs["load"]["items"]["oneOf"].toArray()) {
            steps += s["required"][0].toString();
            if (s["properties"].toObject().contains("mode")) QCOMPARE(names(format::kModes), values(s["properties"]["mode"]));
            if (s["properties"].toObject().contains("as"))
                for (const QString name : {"S2:DW.CFG", "X:A", "S4:A", "X:", "Y:a/b", "A"})
                    QCOMPARE(format::isOnDrive(name), QRegularExpression(s["properties"]["as"]["pattern"].toString()).match(name).hasMatch());
        }
        QCOMPARE(names(format::kSteps), steps);
        QCOMPARE(sorted(names(format::kParts) << "note"), keys(defs["work"]));
        QCOMPARE(names(format::kStates), values(defs["state"]));
        QCOMPARE(names(format::kTested), values(defs["tested"]["items"]));
        QCOMPARE(format::kTagline, defs["tagline"]["maxLength"].toInt());
        const QJsonValue document = defs["documents"]["items"]["properties"];
        const QRegularExpression paper(document["file"]["pattern"].toString()), url(defs["url"]["pattern"].toString());
        for (const QString& s : format::kPapers + QStringList{"PDF", "doc", "gif"}) QCOMPARE(format::isPaper("a." + s), paper.match("a." + s).hasMatch());
        for (const QString s : {"https://a.b", "HTTP://a.b/c", "https://a", "ftp://a.b", "https://a.b c"}) QCOMPARE(format::isUrl(s), url.match(s).hasMatch());
    }
    void keepsTheBytesOfATextFile() {
        const auto after = [&](const QByteArray& data, const char* from, const char* to) {
            fx.write("t.txt", data);
            const TextFile t = TextFile::read(fx.at("t.txt"));
            return t.with(QString(t.text).replace(from, to));
        };
        QCOMPARE(after("10 A\r\n20 B\r\n\x1a", "B", "C\nD"), "10 A\r\n20 C\r\nD\r\n\x1a");
        QCOMPARE(after("\xef\xbb\xbf" "a\rb", "b", "\u00dc"), "\xef\xbb\xbf" "a\r\u00dc");
        QCOMPARE(after("a\nb\r\nc\n", "x", "y"), "a\nb\r\nc\n");   // unchanged
        fx.write("t.txt", "\x81");
        QVERIFY(!TextFile::read(fx.at("t.txt")).utf8);
        fx.write("t.txt", QByteArray("a\0b", 3));
        QVERIFY(!TextFile::read(fx.at("t.txt")).utf8);
        QVERIFY(!TextFile::read(fx.at("none.txt")).there);
        QCOMPARE(TextFile().with("a\n"), "a\n");
    }
    void assembly() {
        const Listing l = Listing::assembly("a: ld a,';'  ; x\n\n  ex af,af' ; y\n");
        QCOMPARE(l.lines.size(), 3);
        QCOMPARE(l.lines[2].number, "3");
        QCOMPARE(l.lines[0].parts.size(), 1);
        QCOMPARE(l.lines[0].parts[0].start, 13);
        QCOMPARE(l.lines[2].parts[0].start, 12);
    }
    // With CATALOG_FILE: the keys of every entry of that catalog can be changed, and back. Nothing is written. It takes
    // 20 s; CATALOG_PART=0/6 to 5/6 are its parts, to run at the same time.
    void editsARealCatalog() {
        QFile f(qEnvironmentVariable("CATALOG_FILE"));
        if (!f.open(QIODevice::ReadOnly)) QSKIP("CATALOG_FILE is not set");
        const QByteArray t = f.readAll();
        Catalog all;
        QString error;
        QVERIFY2(Catalog::parse(t, f.fileName(), &all, &error), qPrintable(error));
        const auto roundTrip = [&](const QList<edits::Change>& there, const QList<edits::Change>& back, const QString& id) {
            QByteArray u, v;
            Catalog r;
            if (!edits::edit(t, f.fileName(), there, &u, &r, &error) || !edits::edit(u, f.fileName(), back, &v, &r, &error))
                qFatal("%s: %s", qPrintable(id), qPrintable(error));
            if (v != t) {
                const auto a = t.split('\n'), b = v.split('\n');
                qsizetype i = 0;
                while (i < a.size() && i < b.size() && a[i] == b[i]) ++i;
                qWarning("%s, line %d: %s / %s", qPrintable(id), int(i + 1), a.value(i).constData(), b.value(i).constData());
            }
        };
        const QStringList part = qEnvironmentVariable("CATALOG_PART", "0/1").split('/');
        for (qsizetype i = part[0].toInt(); i < all.programs.size(); i += qMax(1, part.value(1).toInt())) {
            const Program& p = all.programs[i];
            roundTrip({{p.id, {}, {"name"}, edits::text("X: 'y'")}, {p.id, {}, {"abstract"}, edits::verbatim("x\n\ny")}},
                      {{p.id, {}, {"name"}, edits::text(p.name)}, {p.id, {}, {"abstract"}, edits::prose(edits::joined(p.abstract), false)}}, p.id);
            for (const Variant& v : p.variants) {
                QList<Step> load = v.load;
                if (load.isEmpty()) {   // only presets
                    load.append(Step{});
                    load.first().text = "Switch it on";
                } else {
                    load.prepend(load.takeLast());
                    load.append(v.load.first());
                }
                roundTrip({{p.id, v.id, {"load"}, edits::steps(load)}}, {{p.id, v.id, {"load"}, v.load.isEmpty() ? edits::Value() : edits::steps(v.load)}},
                          p.id + '.' + v.id);
                Hardware h = v.needs;
                h.other = "x";
                h.ram = 7;
                const QString owner = v.own.contains("requires") ? v.id : QString();
                roundTrip({{p.id, owner, {"requires"}, edits::hardware(h)}}, {{p.id, owner, {"requires"}, edits::hardware(v.needs)}}, p.id + '.' + v.id + " requires");
            }
        }
    }
    void listing() {
        const QByteArray data = fx.read("snake.bas");
        QVERIFY(Listing::is(data));
        const Listing l = Listing::basic(TextFile::read(fx.at("snake.bas")).text);
        QCOMPARE(l.lines.size(), 4);
        QCOMPARE(l.lines[1].number, "20");
        const auto jumps = [&](int line) {
            QStringList s;
            for (const auto& p : l.lines[line].parts)
                if (p.look == Listing::Jump) s += l.lines[line].text.mid(p.start, p.length);
            return s;
        };
        QCOMPARE(jumps(0), QStringList());
        QCOMPARE(jumps(1), QStringList({"40"}));
        QCOMPARE(jumps(2), QStringList());   // in a string
        QCOMPARE(jumps(3), QStringList({"10", "30"}));
        QVERIFY(!Listing::is(QByteArray("\xff\x10\x00\x00", 4)));
    }
    void header() {
        QVERIFY(preset::header(Fixture::code("00c000")).starts);
        QVERIFY(!preset::header(Fixture::code("ffffff")).starts);
        QVERIFY(!preset::header(Fixture::code("000000")).starts);
        QVERIFY(preset::header(Fixture::code("ffff00")).there);
        QVERIFY(!preset::header("code").there);
    }
    void readsAPreset() {
        const Listing l = Listing::yaml("# One\nname: \"a # b\"  # c\n- type: PRINT #1\n- a#b it's\n");
        QCOMPARE(l.lines.size(), 4);
        QCOMPARE(l.lines[1].number, "2");
        QCOMPARE(l.lines[0].parts.size(), 1);
        QCOMPARE(l.lines[1].parts[0].start, 15);
        QCOMPARE(l.lines[2].parts[0].start, 14);   // YAML takes this for a remark too
        QVERIFY(l.lines[3].parts.isEmpty());
    }
    void cutsOutAnEntry() {
        const QByteArray t = Fixture::text();
        int line = 0;
        const QByteArray disk = edits::entryText(t, "disk", &line);
        QCOMPARE(line, 1 + t.left(t.indexOf("  - id: disk\n")).count('\n'));
        QVERIFY(disk.startsWith("  - id: disk\n") && disk.endsWith("            start: 0xC110\n"));   // with its editions
        QVERIFY(t.contains(disk));
        QCOMPARE(edits::entryText(t, "snake", &line) + disk + edits::entryText(t, "byhand", &line), t.mid(t.indexOf("  - id: snake")));
        QVERIFY(edits::entryText(t, "none", &line).isEmpty());
        // Its own remarks and empty lines are part of it; what stands before the next one is not
        const QByteArray more = QByteArray(t).replace("    tagline: Files\n", "    # mine\n\n    tagline: Files\n").replace("  - id: byhand", "\n  # next\n  - id: byhand");
        QCOMPARE(edits::entryText(more, "disk", &line), QByteArray(disk).replace("    tagline: Files\n", "    # mine\n\n    tagline: Files\n"));
    }
    void typesOfPrograms() {
        const auto counts = [](const Catalog& c) {
            const auto n = Filter().perKind(c, {});
            return QList<int>{n.value(Filter::Any), n.value(Filter::WithProgram), n.value(Filter::Basic), n.value(Filter::Code), n.value(Filter::PresetOnly)};
        };
        const Catalog typed = only("      - type: 10 GRAPH\n        mode: pro\n      - type: '20 END'\n        mode: pro\n      - type: RUN\n        mode: run\n");
        QCOMPARE(typed.programs[0].variants[0].typedProgram(), QStringList({"10 GRAPH", "20 END"}));
        QCOMPARE(counts(typed), QList<int>({1, 1, 1, 0, 0}));
        // Commands, and a sum in RUN mode, are no program
        QCOMPARE(counts(only("      - type: MODE 1\n        mode: pro\n      - type: 10 *5\n        mode: run\n")), QList<int>({1, 0, 0, 0, 1}));
        // Lines typed beside a file are not a program of their own
        const Catalog both = only("      - machine-code: a.bin\n        address: 0xC000\n      - type: 10 PRINT\n        mode: pro\n");
        QVERIFY(both.programs[0].variants[0].typedProgram().isEmpty());
        QCOMPARE(counts(both), QList<int>({1, 1, 0, 1, 0}));
        Filter own;
        own.ownPreset = true;
        QVERIFY(own.apply(both, {}).isEmpty());
        Catalog with = both;
        with.programs[0].variants[0].presets += "a.pc1600";
        QCOMPARE(own.apply(with, {}).size(), 1);
        QVERIFY(own != Filter());
    }
    void presetOfBasic() {
        const Launch l = plan("snake", 0, "PC-1600");
        QVERIFY2(l.possible(), qPrintable(l.refusal));
        QCOMPARE(l.name, "snake.pc1600");
        QVERIFY(l.text.contains("model: PC-1600\n"));
        QVERIFY(l.text.contains("program:\n  file: \"" + c.path("snake.bas").toUtf8() + "\"\n"));
        QVERIFY(l.text.endsWith("keys:\n  - type: RUN\n"));   // it is in RUN already
    }
    void presetOfCode() {
        const Launch started = plan("disk", 0, "PC-1600");
        QVERIFY(!started.text.contains("address:"));
        QVERIFY(!started.text.contains("CALL"));
        const Launch big = plan("disk", 1, "PC-1600");
        QVERIFY2(big.possible(), qPrintable(big.refusal));
        QCOMPARE(big.name, "disk-big.pc1600");
        QVERIFY(big.text.contains("slot-1: { name: CE-1600M }\nslot-2: { name: CE-1600M }\n"));
        QVERIFY(big.text.contains("  - key: mode\n  - type: NEW 1\n"));
        QVERIFY(big.text.contains("  address: 0xC100\n"));
        QVERIFY(big.text.endsWith("  - key: mode\n  - type: CALL &C110\n"));
    }
    void startUp() {
        const QByteArray run = "      - type: RUN\n        mode: run\n";
        QVERIFY(steps(run, "PC-1500").text.endsWith("keys:\n  - type: NEW0\n  - key: mode\n  - type: RUN\n"));
        QVERIFY(steps(run, "PC-1403").text.endsWith("keys:\n  - key: enter\n  - key: basic\n  - type: RUN\n"));
        QVERIFY(steps(run, "PC-1360").text.contains("slot-1: { name: RAM card 32 KB }\n"));
        QVERIFY(steps("      - type: NEW\n        mode: pro\n", "PC-1401").text.endsWith("  - key: basic\n  - key: basic\n  - type: NEW\n"));
        QVERIFY(steps("      - type: NEW\n        mode: pro\n", "PC-1261").text.endsWith("  - key: pro\n  - type: NEW\n"));
    }
    void connects_data() {
        QTest::addColumn<QString>("machine");
        QTest::addColumn<QByteArray>("needs");
        QTest::addColumn<QByteArray>("has");       // in the preset, or empty:
        QTest::addColumn<QString>("why");
        const auto row = [](const char* name, const char* machine, const char* needs, const char* has, const char* why = "") {
            QTest::newRow(name) << machine << "      " + QByteArray(needs) + "\n" << QByteArray(has) << why;
        };
        row("smallest module", "PC-1500", "ram: 10", "slot-1: { name: CE-155 }\n");
        row("only by its name", "PC-1600", "slot-1-ram: 8", "slot-1: { name: CE-1600M }\n");
        row("named", "PC-1600", "slot-1: [CE-155]", "slot-1: { name: CE-155 }\n");
        row("both slots", "PC-1600", "ram: 112", "slot-1: { name: CE-1600M }\nslot-2: { name: CE-1601M }\n");
        row("size of the only module", "PC-1500", "ram: 36", "", "no module with 32.5 KB");
        row("size in all", "PC-1600", "ram: 113", "", "no module with 113 KB");
        row("second slot", "PC-1500", "slot-2-ram: 16", "", "no module with 16 KB");
        row("too small", "PC-1500", "slot-1: [CE-151]\n      slot-1-ram: 8", "", "The CE-151 has less than 8 KB");
        row("module of another", "PC-1500", "slot-1: [CE-1600M]", "", "no CE-1600M for the PC-1500");
        row("smallest card", "PC-1350", "ram: 6", "slot-1: { name: RAM card 8 KB }\n");
        row("largest card", "PC-1350", "slot-1-ram: 32", "", "no module with 32 KB");
        row("drive in a printer", "PC-1600", "disk-drive: [CE-1600F]", "CE-1600P");
        row("drive without it", "PC-1600", "printer: [CE-150]\n      disk-drive: [CE-1600F]", "", "The CE-1600F needs the CE-1600P, not the CE-150.");
        row("drive of its own", "PC-1403", "disk-drive: [CE-140F]", "CE-140F");
        row("no drive", "PC-1401", "disk-drive: [CE-140F]", "", "no CE-140F for the PC-1401");
        row("no interface", "PC-1403", "interface: [CE-158]", "", "no CE-158 for the PC-1403");
    }
    void connects() {
        QFETCH(QString, machine);
        QFETCH(QByteArray, needs);
        QFETCH(QByteArray, has);
        QFETCH(QString, why);
        const Launch l = steps("      - type: RUN\n        mode: run\n", machine, needs);
        QCOMPARE(l.possible(), why.isEmpty());
        QVERIFY2(l.text.contains(has), l.text);
        QVERIFY2(l.refusal.contains(why), qPrintable(l.refusal));
    }
    void twoSlots() {
        QVERIFY(preset::hasTwoSlots("PC-1600"));
        for (const char* m : {"PC-1500", "PC-1360", "PC-1246"}) QVERIFY(!preset::hasTwoSlots(m));
    }
    void refusals_data() {
        QTest::addColumn<QByteArray>("load");
        QTest::addColumn<QByteArray>("needs");
        QTest::addColumn<QString>("machine");
        QTest::addColumn<QString>("why");
        const QByteArray run = "      - type: RUN\n        mode: run\n";
        QTest::newRow("only by hand") << "      - note: Do it\n" + run << QByteArray() << "PC-1600" << "no file";
        QTest::newRow("file") << QByteArray("      - basic: gone.bas\n") << QByteArray() << "PC-1600" << "gone.bas is missing";
        QTest::newRow("bank") << QByteArray("      - machine-code: plain.bin\n        address: 0x1C100\n") << QByteArray() << "PC-1600" << "another bank";
        QTest::newRow("machine") << run << QByteArray() << "PC-1246" << "does not emulate the PC-1246";
        QTest::newRow("memory") << run << QByteArray("      ram: 500\n") << "PC-1600" << "500 KB";
        QTest::newRow("printer") << run << QByteArray("      printer: [CE-125]\n") << "PC-1600" << "CE-125";
    }
    void refusals() {
        QFETCH(QByteArray, load);
        QFETCH(QByteArray, needs);
        QFETCH(QString, machine);
        QFETCH(QString, why);
        const Launch l = steps(load, machine, needs);
        QVERIFY(!l.possible());
        QVERIFY(l.text.isEmpty());
        QVERIFY2(l.refusal.contains(why), qPrintable(l.refusal));
    }
    static QStringList byHand(const Launch& l) {
        QStringList s;
        for (const auto& h : l.byHand) s += h.text;
        return s;
    }
    void loadsWhatNeedsTheUser() {
        const QByteArray note = "      - note: Do it\n", run = "      - type: RUN\n        mode: run\n", basic = "      - basic: snake.bas\n";
        Launch l = steps(note + basic + run);
        QVERIFY2(l.possible(), qPrintable(l.refusal));
        QVERIFY(l.text.contains("snake.bas"));
        QVERIFY(!l.text.contains("RUN"));
        QCOMPARE(byHand(l), QStringList({"Do it", "RUN"}));
        QVERIFY(l.byHand[1].typed);
        // Code that would start itself, after a line that prepares the memory
        l = steps(note + "      - type: NEW 1\n        mode: pro\n      - machine-code: started.bin\n        address: 0xC000\n        start: 0xC000\n");
        QCOMPARE(l.files.size(), 1);
        QCOMPARE(l.files[0].second, QByteArray("code"));
        QVERIFY(l.text.contains("  file: \"" + l.files[0].first.toUtf8() + "\"\n  address: 0xC000\n"));
        QVERIFY(l.text.indexOf("NEW 1") < l.text.indexOf("program:"));
        QVERIFY(l.text.endsWith("\nkeys:\n  - key: mode\n"));   // back in RUN for the user
        QCOMPARE(byHand(l), QStringList({"Do it", "CALL &C000"}));
        // A second program would replace the first one before it ran
        l = steps(note + basic + run + basic);
        QCOMPARE(l.text.count("program:"), 1);
        QCOMPARE(byHand(l), QStringList({"Do it", "RUN", "Load snake.bas"}));
        // What comes before the user's step is done as ever
        l = steps(basic + run + note);
        QVERIFY(l.text.endsWith("  - type: RUN\n"));
        QCOMPARE(byHand(l), QStringList({"Do it"}));
    }
    void savesTheFile() {
        const Fixture own;
        CatalogFile f, now;
        QString error;
        QVERIFY2(CatalogFile::read(own.file(), &f, &error), qPrintable(error));
        QCOMPARE(f.text, own.read("test.catalog.yaml"));
        const QList<edits::Change> name{{"snake", {}, {"name"}, edits::text("Boa")}}, tagline{{"snake", {}, {"tagline"}, edits::text("Long")}};
        QVERIFY(!f.touched(name));
        // What somebody else wrote stays, and only the same key is a reason to ask
        own.write("test.catalog.yaml", Fixture::text().replace("tagline: Eat and grow", "tagline: Theirs"));
        QVERIFY(!f.touched(name));
        QVERIFY(f.touched(tagline));
        QVERIFY2(f.save(name, &now, &error), qPrintable(error));
        QCOMPARE(now.text, own.read("test.catalog.yaml"));
        QCOMPARE(now.catalog, own.catalog());
        QCOMPARE(now.catalog.find("snake")->name, "Boa");
        QCOMPARE(now.catalog.find("snake")->tagline, "Theirs");
        QVERIFY(!now.touched(tagline));
    }
    void namedPresetWins() {
        fx.write("x.pc1403", "format-version: 2\n");
        const QByteArray load = "      - note: Do it\n    presets: [x.pc1403]\n";
        const Launch l = steps(load, "PC-1403H");   // the same firmware family
        QVERIFY2(l.possible(), qPrintable(l.refusal));
        QCOMPARE(QFileInfo(l.file), QFileInfo(fx.at("x.pc1403")));
        QVERIFY(!steps(load, "PC-1600").possible());
    }
};

QTEST_GUILESS_MAIN(CatalogTest)
#include "CatalogTest.moc"
