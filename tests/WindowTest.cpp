// The window, with a stand-in for the emulator. With CATALOG_SHOTS=<folder> and CATALOG_FILE=<catalog> it also
// saves pictures of a real catalog in the window, to compare with the design.
#include <QClipboard>
#include <QComboBox>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QSettings>
#include <QStandardPaths>
#include <QTextBrowser>
#include <QTextBlock>
#include <QTextTable>
#include <memory>

#include "DetailPanel.hpp"
#include "Emulator.hpp"
#include "Fixture.hpp"
#include "MainWindow.hpp"
#include "ProgramList.hpp"
#include "SourceView.hpp"
#include "Theme.hpp"

class FakeEmulator : public Emulator {
public:
    bool here = true, runs = false;
    QStringList opened;
    bool installed() const override { return here; }
    bool running() const override { return runs; }
    void open(const QString& p) override {
        opened += p;
        set(true);
    }
    void set(bool on) {
        runs = on;
        emit changed();
    }
};

class WindowTest : public QObject {
    Q_OBJECT
    std::unique_ptr<Fixture> fx;
    std::unique_ptr<MainWindow> w;
    FakeEmulator* emulator = nullptr;

    QPushButton* button(const QString& text) const {
        for (auto* b : w->findChildren<QPushButton*>())
            if (b->text() == text && b->isVisible()) return b;
        return nullptr;
    }
    bool says(const QString& text) const {
        for (auto* l : w->findChildren<QLabel*>())
            if (l->isVisible() && l->text().contains(text)) return true;
        return false;
    }

private slots:
    void initTestCase() {
        QStandardPaths::setTestModeEnabled(true);
        theme::apply(*qApp);
    }
    void init() {
        fx = std::make_unique<Fixture>();
        QSettings::setDefaultFormat(QSettings::IniFormat);
        QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, fx->at("settings"));
        emulator = new FakeEmulator;
        w = std::make_unique<MainWindow>(emulator);
        w->show();
        QString error;
        QVERIFY2(w->open(fx->file(), &error), qPrintable(error));
    }
    void cleanup() { w.reset(); }

    void opensAndKeeps() {
        QCOMPARE(w->programs()->rowCount(), 3);
        QCOMPARE(QSettings().value("catalogs/last").toString(), w->catalog().file);
        fx->write("bad.catalog.yaml", Fixture::text() + "wrong: 1\n");
        QString error;
        QVERIFY(!w->open(fx->at("bad.catalog.yaml"), &error));
        QVERIFY2(error.startsWith("line ") && error.contains("wrong"), qPrintable(error));
        QCOMPARE(w->programs()->rowCount(), 3);
        w->select("snake");
        QVERIFY(w->open(fx->file(), &error));   // Reload keeps the place
        QCOMPARE(w->detail()->program()->id, "snake");
    }
    void searches() {
        auto* search = w->findChild<QLineEdit*>();
        search->setText("grow");
        QCOMPARE(w->programs()->rowCount(), 1);
        search->setText("nothing like it");
        QVERIFY(says("No program matches"));
        button("Clear search and filters")->click();
        QCOMPARE(w->programs()->rowCount(), 3);
        QVERIFY(search->text().isEmpty());
    }
    void showsAProgram() {
        w->select("byhand");
        QVERIFY(says("Known problem:"));
        QVERIFY(says("Insert the disk"));
        QVERIFY(button("Launch")->isEnabled());
        QVERIFY(!button("Instructions")->isEnabled());
        w->select("disk");
        QVERIFY(!button("Source")->isEnabled());
        QVERIFY(button("Manual")->isEnabled());
        QVERIFY(button("Launch")->isEnabled());
    }
    void showsInstructions() {
        w->select("snake");
        button("Instructions")->click();
        auto* text = w->findChild<QTextBrowser*>();
        QVERIFY(text->isVisible());
        const QString s = text->toPlainText();
        QVERIFY(!s.contains("Snake"));   // the title is above already
        QVERIFY(s.contains("graph TD"));
        QStringList links;
        for (QTextBlock b = text->document()->begin(); b.isValid(); b = b.next()) {
            for (auto i = b.begin(); !i.atEnd(); ++i)
                if (i.fragment().charFormat().isAnchor()) links += i.fragment().charFormat().anchorHref();
        }
        QCOMPARE(links, QStringList({"https://example.org"}));
        auto* table = text->document()->findChild<QTextTable*>();
        QVERIFY(table);
        QCOMPARE(table->cellAt(1, 0).firstCursorPosition().block().text().trimmed(), "A");
    }
    void showsTheListing() {
        w->select("snake");
        button("Source")->click();
        ListingEdit* l = w->detail()->source()->listing();
        QVERIFY(l->isVisible());
        QCOMPARE(l->find("goto"), 2);
        QVERIFY(l->goTo("40"));
        QCOMPARE(l->markedLine(), "40");
        QVERIFY(!l->goTo("41"));
        l->goTo("10");
        // A click on the 40 of GOTO 40
        QTextCursor c(l->document()->findBlockByNumber(1));
        c.movePosition(QTextCursor::NextCharacter, QTextCursor::MoveAnchor, 6);
        QTest::mouseClick(l->viewport(), Qt::LeftButton, {}, l->cursorRect(c).center());
        QCOMPARE(l->markedLine(), "40");
    }
    void launches() {
        w->select("snake");
        const QSize before = w->size();
        QVERIFY(says("Starts Calc-U-1600 in its own window."));
        QVERIFY(says("Calc-U-1600 is not running"));
        button("Launch")->click();
        QCOMPARE(emulator->opened.size(), 1);
        QVERIFY(QFile::exists(emulator->opened[0]));
        QVERIFY(w->reading());
        QCOMPARE(w->width(), MainWindow::kReaderWidth);
        QCOMPARE(w->windowTitle(), "Snake");
        QCOMPARE(w->detail()->tab(), DetailPanel::Instructions);
        QVERIFY(!button("About"));
        QVERIFY(says("Uses the Calc-U-1600 that is open."));
        button("Start again")->click();
        QCOMPARE(emulator->opened.size(), 2);
        emulator->set(false);   // the user quits it
        QVERIFY(w->reading());
        QVERIFY(button("Launch"));
        button("Back to catalog")->click();
        QVERIFY(!w->reading());
        QCOMPARE(w->size(), before);
        QVERIFY(button("About"));
    }
    void copiesAStep() {
        fx->write("steps.catalog.yaml", Fixture::text().replace("      - note: Insert the disk\n",
                  "      - note: Insert the disk\n      - type: OPEN 1\n        mode: run\n      - type: RUN\n        mode: run\n"));
        QString error;
        QVERIFY2(w->open(fx->at("steps.catalog.yaml"), &error), qPrintable(error));
        w->select("byhand");
        QCoreApplication::processEvents();
        auto* notes = w->findChild<QLabel*>("notes");
        QVERIFY(notes->isVisible());
        const QPoint at(40, notes->height() * 5 / 8);   // the third of four lines
        QTest::mouseDClick(notes, Qt::LeftButton, {}, at);
        QTest::mouseClick(notes, Qt::LeftButton, {}, at);
        QCOMPARE(notes->selectedText().trimmed(), "OPEN 1");
        QTest::keySequence(notes, QKeySequence::Copy);
        QCOMPARE(QGuiApplication::clipboard()->text().trimmed(), "OPEN 1");
    }
    void theReaderHasRoomForTheButton() {
        w->select("disk");   // with editions
        button("Launch")->click();
        auto* b = button("Start again");
        QVERIFY(b);
        QCOMPARE(w->width(), MainWindow::kReaderWidth);
        QVERIFY(b->width() >= QFontMetrics(b->font()).horizontalAdvance("START AGAIN") + 20);
        QVERIFY(b->geometry().right() < w->detail()->width() - 10);
    }
    void withoutTheEmulator() {
        emulator->here = false;
        emulator->set(false);
        w->select("snake");
        QVERIFY(!button("Launch")->isEnabled());
        QVERIFY(says("Calc-U-1600 is not installed."));
    }
    void tellsWhatWentWrong() {
        w->select("snake");
        button("Launch")->click();
        emit emulator->failed("no");
        QVERIFY(says("Calc-U-1600 could not be started: no"));
    }
    // With CATALOG_LAUNCH=1: the installed Calc-U-1600 is started, gets a second program and quits by hand or
    // by whoever runs this test. It replaces the machine of one that is open.
    void reallyLaunches() {
        if (!qEnvironmentVariableIsSet("CATALOG_LAUNCH")) QSKIP("CATALOG_LAUNCH is not set");
        w = std::make_unique<MainWindow>(Emulator::create(nullptr));
        w->show();
        QString error;
        QVERIFY2(w->open(qEnvironmentVariable("CATALOG_FILE"), &error), qPrintable(error));
        w->select("tetris");
        QVERIFY(button("Launch"));
        button("Launch")->click();
        QTRY_VERIFY_WITH_TIMEOUT(button("Start again"), 20000);
        QTest::qWait(4000);
        button("Back to catalog")->click();
        w->select("filex");
        button("Launch")->click();
        QTest::qWait(4000);
        QVERIFY(says("Uses the Calc-U-1600 that is open."));
        QTRY_VERIFY_WITH_TIMEOUT(button("Launch"), 20000);   // it has quit
        QVERIFY(w->reading());
    }
    void shots() {
        const QString folder = qEnvironmentVariable("CATALOG_SHOTS"), file = qEnvironmentVariable("CATALOG_FILE");
        if (folder.isEmpty() || file.isEmpty()) QSKIP("CATALOG_SHOTS and CATALOG_FILE are not set");
        QVERIFY(QDir().mkpath(folder));
        QString error;
        QVERIFY2(w->open(file, &error), qPrintable(error));
        for (const bool dark : {false, true}) {
            theme::setDark(*qApp, dark);
            QTest::qWait(50);
            const auto shot = [&](const QString& name) {
                QTest::qWait(150);
                QVERIFY(w->grab().save(QDir(folder).filePath(name + (dark ? "-dark.png" : ".png"))));
            };
            Filter games;
            games.category = "games";
            w->setFilter(games);
            w->select("tetris");
            shot("tetris-about");
            w->detail()->setTab(DetailPanel::Instructions);
            shot("tetris-instructions");
            w->detail()->setTab(DetailPanel::Source);
            shot("tetris-source");
            w->setWall(true);
            shot("wall");
            w->setWall(false);
            w->setFilter({});
            w->select("filex");
            shot("filex-about");
            w->select("tcall");
            w->detail()->setTab(DetailPanel::Manual);
            shot("tcall-manual");
            Filter none;
            none.search = "zzz";
            w->setFilter(none);
            shot("none");
            w->setFilter({});
            w->select("tetris");
            button("Launch")->click();
            shot("reader");
            button("Back to catalog")->click();
            w->select("diskwork");
            shot("by-hand");
            button("Launch")->click();
            shot("reader-by-hand");
            button("Back to catalog")->click();
            w->select("filex");
            button("Launch")->click();
            shot("reader-editions");
            button("Back to catalog")->click();
            emulator->set(false);
        }
    }
};

QTEST_MAIN(WindowTest)
#include "WindowTest.moc"
