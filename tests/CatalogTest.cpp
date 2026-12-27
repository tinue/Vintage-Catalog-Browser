// What needs no window: the catalog, the filter, listings, paths and presets.
#include "Filter.hpp"
#include "Fixture.hpp"
#include "Listing.hpp"
#include "Paths.hpp"
#include "Preset.hpp"

class CatalogTest : public QObject {
    Q_OBJECT
    Fixture fx;
    Catalog c = fx.catalog();

    Launch plan(const QString& id, int variant, const QString& machine) const {
        const Program* p = c.find(id);
        return preset::plan(c, *p, p->variants[variant], machine);
    }
    // A catalog with one program that has these steps.
    Launch steps(const QByteArray& load, const QString& machine = "PC-1600", const QByteArray& needs = {}) const {
        Catalog one;
        QString error;
        const QByteArray text = "format: sharp-program-catalog\nformat-version: 1\ncatalog-name: T\ncategories:\n  a: A\nprograms:\n  - id: x\n    name: X\n    tagline: x\n    abstract: x\n"
                                "    category: a\n    requires:\n      machines: [" + machine.toUtf8() + "]\n" + needs + "    load:\n" + load;
        if (!Catalog::parse(text, fx.file(), &one, &error)) qFatal("%s", qPrintable(error));
        return preset::plan(one, one.programs[0], one.programs[0].variants[0], machine);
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
        const auto ids = [&](const Filter& f) {
            QStringList s;
            for (const Program* p : f.apply(c)) s += p->id;
            return s;
        };
        QCOMPARE(ids({}), QStringList({"byhand", "disk", "snake"}));
        Filter f;
        f.search = "eat";
        QCOMPARE(ids(f), QStringList({"snake"}));
        f = {};
        f.category = "tools";
        QCOMPARE(f.perCategory(c).value(""), 3);
        QCOMPARE(f.perCategory(c).value("games"), 1);
        QCOMPARE(f.perMachine(c).value("PC-1500"), 1);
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
    void listing() {
        QFile f(fx.at("snake.bas"));
        QVERIFY(f.open(QIODevice::ReadOnly));
        const QByteArray data = f.readAll();
        QVERIFY(Listing::is(data));
        const Listing l = Listing::read(data);
        QVERIFY(l.utf8);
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
        QVERIFY(!Listing::read("10 PRINT \"\x81\"").utf8);
        QVERIFY(!Listing::is(QByteArray("\xff\x10\x00\x00", 4)));
    }
    void header() {
        QVERIFY(preset::header(Fixture::code("00c000")).starts);
        QVERIFY(!preset::header(Fixture::code("ffffff")).starts);
        QVERIFY(!preset::header(Fixture::code("000000")).starts);
        QVERIFY(preset::header(Fixture::code("ffff00")).there);
        QVERIFY(!preset::header("code").there);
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
