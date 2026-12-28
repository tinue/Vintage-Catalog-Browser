// The window, with a stand-in for the emulator. With CATALOG_SHOTS=<folder> and CATALOG_FILE=<catalog> it also
// saves pictures of a real catalog in the window, to compare with the design.
#include <QCheckBox>
#include <QClipboard>
#include <QComboBox>
#include <QMenu>
#include <QMenuBar>
#include <QRegularExpression>
#include <QLabel>
#include <QMimeData>
#include <QLineEdit>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QStandardPaths>
#include <QTextBrowser>
#include <QTextBlock>
#include <QTextTable>
#include <QTimer>
#include <memory>

#include "AboutDialog.hpp"
#include "DetailPanel.hpp"
#include "Emulator.hpp"
#include "Fixture.hpp"
#include "MainWindow.hpp"
#include "Pictures.hpp"
#include "ProgramList.hpp"
#include "SourceView.hpp"
#include "Theme.hpp"
#include "Widgets.hpp"

class FakeEmulator : public Emulator {
public:
    bool here = true, works = true;
    QHash<Product, bool> runs;
    QStringList presets;
    QList<Product> products;   // each preset's
    bool installed(Product p) const override { return here || p == Product::CalcU59; }
    bool running(Product p) const override { return runs.value(p); }
    void open(Product to, const QString& p) override {
        presets += p;
        products += to;
        set(true, to);
        if (works) emit opened(p);
    }
    void set(bool on, Product p = Product::CalcU1600) {
        runs[p] = on;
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

    QByteArray onDisk() const { return fx->read("test.catalog.yaml"); }
    void choose(Work::Part p, Work::State s) const { w->findChild<PartsRow*>()->part(p)->menu()->actions()[s]->trigger(); }
    void chooseEdition(const QString& name) const {
        for (auto* c : w->findChildren<EditionCard*>())
            if (c->text() == name) c->click();
    }
    QLineEdit* note() const {
        for (auto* e : w->findChildren<QLineEdit*>())
            if (e->accessibleName() == "Note") return e;
        return nullptr;
    }

    template <class T> T* named(const QString& name, int which = 0) const {
        for (auto* e : w->findChildren<T*>())
            if (e->accessibleName() == name && e->isVisible() && !which--) return e;
        qFatal("There is no %s", qPrintable(name));
    }
    QLineEdit* field(const QString& name) const { return named<QLineEdit>(name); }
    QPlainTextEdit* area(const QString& name) const { return named<QPlainTextEdit>(name); }
    QPushButton* byName(const QString& name, int which) const { return named<QPushButton>(name, which); }
    QCheckBox* check(const QString& text) const {
        for (auto* b : w->findChildren<QCheckBox*>())
            if (b->text() == text && b->isVisible()) return b;
        qFatal("There is no %s", qPrintable(text));
    }
    QAction* item(const QString& menu, const QString& text) const {
        const auto plain = [](QString s) { return s.remove('&'); };
        for (QAction* m : w->menuBar()->actions())
            if (plain(m->text()) == menu)
                for (QAction* a : m->menu()->actions())
                    if (plain(a->text()) == text) return a;
        qFatal("There is no %s > %s", qPrintable(menu), qPrintable(text));
    }
    // Presses this button of the question that comes up next.
    void answer(const QString& with) const {
        QTimer::singleShot(0, w.get(), [with] {
            auto* box = qobject_cast<QMessageBox*>(QApplication::activeModalWidget());
            if (!box) qFatal("No question for %s", qPrintable(with));
            for (auto* b : box->buttons())
                if (b->text() == with) return b->click();
            qFatal("The question has no %s", qPrintable(with));
        });
    }

private slots:
    void initTestCase() {
        QStandardPaths::setTestModeEnabled(true);
        theme::apply(*qApp);
    }
    void init() {
        fx = std::make_unique<Fixture>();
        emulator = new FakeEmulator;
        w = std::make_unique<MainWindow>(emulator, fx->at("settings.ini"));
        w->show();
        QString error;
        QVERIFY2(w->open(fx->file(), &error), qPrintable(error));
    }
    void cleanup() { w.reset(); }

    void opensAndKeeps() {
        QCOMPARE(w->programs()->rowCount(), 3);
        QCOMPARE(Settings(fx->at("settings.ini")).last(), w->catalog().file);
        fx->write("bad.catalog.yaml", Fixture::text() + "wrong: 1\n");
        QString error;
        QVERIFY(!w->open(fx->at("bad.catalog.yaml"), &error));
        QVERIFY2(error.startsWith("line ") && error.contains("wrong"), qPrintable(error));
        QCOMPARE(w->programs()->rowCount(), 3);
        w->select("snake");
        QVERIFY(w->open(fx->file(), &error));   // Reload keeps the place
        QCOMPARE(w->detail()->program()->id, "snake");
    }
    void offersWhatCanBeDone() {
        w->select("snake");
        QVERIFY(item("File", "Reload")->isEnabled());
        QVERIFY(item("Program", "Launch")->isEnabled());
        QVERIFY(!item("Program", "Back to Catalog")->isEnabled());
        QVERIFY(!item("Program", "Cancel Editing")->isEnabled());
        QVERIFY(!item("Edit", "Clear Search and Filters")->isEnabled());
        for (const char* tab : {"About", "Setup"}) QCOMPARE(item("View", tab)->menuRole(), QAction::NoRole);
        item("View", "Source")->trigger();
        QCOMPARE(w->detail()->tab(), DetailPanel::Source);
        QVERIFY(item("View", "Source")->isChecked());

        item("Program", "Edit This Tab")->trigger();
        QVERIFY(w->detail()->form());
        QVERIFY(!item("Program", "Launch")->isEnabled());
        QVERIFY(item("File", "Save")->isEnabled());
        item("Program", "Cancel Editing")->trigger();
        QVERIFY(!w->detail()->form());

        item("Program", "Rating")->menu()->actions().at(4)->trigger();
        QCOMPARE(w->detail()->program()->rating, 4);

        item("View", "As Displays")->trigger();
        QVERIFY(!item("Program", "Launch")->isEnabled());
        QVERIFY(!item("View", "Source")->isEnabled());
        item("View", "As List")->trigger();
        Filter f;
        f.search = "grow";
        w->setFilter(f);
        item("Edit", "Clear Search and Filters")->trigger();
        QCOMPARE(w->filter(), Filter{});

        item("Program", "Launch")->trigger();
        QVERIFY(w->reading());
        QVERIFY(!item("Edit", "Find")->isEnabled());
        QVERIFY(!item("View", "Setup")->isEnabled());
        item("Program", "Back to Catalog")->trigger();
        QVERIFY(!w->reading());
    }
    void editsFromTheMenu() {
        w->activateWindow();
        auto* search = w->findChild<QLineEdit*>();
        search->setText("grow");
        search->setFocus();
        QTRY_COMPARE(QApplication::focusWidget(), search);
        item("Edit", "Select All")->trigger();
        item("Edit", "Cut")->trigger();
        QCOMPARE(search->text(), "");
        item("Edit", "Paste")->trigger();
        QCOMPARE(search->text(), "grow");
        item("Edit", "Undo")->trigger();
        QCOMPARE(search->text(), "");
        // With the screenshot form the key is for the form, wherever the focus is.
        copyScreen({2102, 425}, {156, 32}, {0, 0});
        w->select("snake");
        w->detail()->begin(Form::About);
        const auto pictures = [this] { return w->detail()->form()->result().pictures.size(); };
        const auto before = pictures();
        field("Name")->setFocus();
        item("Edit", "Paste")->trigger();
        QCOMPARE(pictures(), before + 1);
        w->detail()->end();
    }
    void forgetsTheRecentOnes() {
        QMenu* recent = item("File", "Open Recent")->menu();
        QTRY_VERIFY(recent->isEnabled());
        recent->actions().last()->trigger();
        QTRY_VERIFY(!recent->isEnabled());
        QVERIFY(!w->catalog().file.isEmpty());
    }
    void tellsItsVersion() {
        const QRegularExpression form(R"(^\d+\.\d+\.\d+ \((unknown|(pre-)?[0-9a-f]+(-dirty)?)\)$)");
        QVERIFY2(form.match(AboutDialog::version()).hasMatch(), qPrintable(AboutDialog::version()));
        QCOMPARE(item("Help", "About Vintage Catalog Browser")->menuRole(), QAction::AboutRole);
        AboutDialog about;
        about.show();
        QVERIFY(std::ranges::any_of(about.findChildren<QLabel*>(), [](QLabel* l) { return l->text().contains(AboutDialog::version()); }));
        for (auto* b : about.findChildren<QPushButton*>())
            if (b->text() == "Copy") b->click();
        QCOMPARE(QApplication::clipboard()->text(), AboutDialog::support());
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
        QTRY_VERIFY(says("Insert the disk"));
        QVERIFY(button("Launch")->isEnabled());
        w->select("disk");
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
        QCOMPARE(emulator->presets.size(), 1);
        QVERIFY(QFile::exists(emulator->presets[0]));
        QVERIFY(w->reading());
        QCOMPARE(w->width(), MainWindow::kReaderWidth);
        QCOMPARE(w->windowTitle(), "Snake");
        QCOMPARE(w->detail()->tab(), DetailPanel::Instructions);
        QVERIFY(!button("About"));
        QVERIFY(says("Uses the Calc-U-1600 that is open."));
        button("Start again")->click();
        QCOMPARE(emulator->presets.size(), 2);
        emulator->set(false);   // the user quits it
        QVERIFY(w->reading());
        QVERIFY(button("Launch"));
        button("Back to catalog")->click();
        QVERIFY(!w->reading());
        QCOMPARE(w->size(), before);
        QVERIFY(button("About"));
    }
    // ── Editing ──
    void editsAbout() {
        w->select("snake");
        button("Edit")->click();
        QVERIFY(!button("Launch"));
        field("Name")->setText("Boa");
        field("Tagline")->setText("Ends with a dot.");
        area("Description")->setPlainText("New text.");
        button("Save")->click();
        QVERIFY(says("No full stop at the end."));
        QCOMPARE(onDisk(), Fixture::text());
        field("Tagline")->setText("Eat, grow");
        QVERIFY(!says("No full stop at the end."));   // it follows what is typed
        field("Language")->setText("English, Klingon");
        button("Save")->click();
        QTRY_VERIFY(says("Klingon"));
        field("Language")->setText("English, German");
        QTest::keySequence(w.get(), QKeySequence::Save);
        QVERIFY(!w->detail()->form());
        QCOMPARE(onDisk(), Fixture::text().replace("name: Snake", "name: Boa").replace("tagline: Eat and grow", "tagline: Eat, grow")
                               .replace("      First paragraph.\n\n      Second paragraph.\n", "      New text.\n").replace("language: [en]", "language: [en, de]"));
        QVERIFY(says("Boa"));
        QCOMPARE(w->detail()->program()->id, "snake");
        QVERIFY(button("Launch"));
    }
    void editsWhereItIsFrom() {
        w->select("snake");
        button("Edit")->click();
        field("Homepage")->setText("github.com/ann/snake");
        field("Download")->setText("https://github.com/ann/snake/releases");
        field("From")->setText("A magazine, page 25");
        button("Save")->click();
        QVERIFY(says("A web address"));
        QCOMPARE(onDisk(), Fixture::text());
        field("Homepage")->setText("https://www.example.org/a&b");
        button("Save")->click();
        QVERIFY(!w->detail()->form());
        QVERIFY(onDisk().contains("    homepage: https://www.example.org/a&b\n    download: https://github.com/ann/snake/releases\n"
                                  "    source: A magazine, page 25\n    requires:\n"));
        QTRY_VERIFY(says("<a href=\"https://www.example.org/a&amp;b\""));
        QVERIFY(says(">github.com</a>"));
        QVERIFY(says("A magazine, page 25"));
    }
    void editsVersionAndYear() {
        w->select("snake");
        button("Edit")->click();
        field("Version")->setText("1.10");
        field("Year")->setText("93");
        button("Save")->click();
        QVERIFY(says("A year with four digits."));
        QCOMPARE(onDisk(), Fixture::text());
        field("Year")->setText("1993");
        button("Save")->click();
        QVERIFY(!w->detail()->form());
        QCOMPARE(onDisk(), Fixture::text().replace("    authors: [Ann]\n", "    authors: [Ann]\n    version: '1.10'\n    year: 1993\n"));
        QTRY_VERIFY(says("1.10") && says("1993"));
        button("Edit")->click();
        field("Version")->clear();
        field("Year")->clear();
        button("Save")->click();
        QCOMPARE(onDisk(), Fixture::text());
    }
    void editsAnEdition() {
        w->select("disk");
        chooseEdition("Big");
        button("Edit")->click();
        QVERIFY(says("Only Big"));
        field("Tagline of the edition")->setText("For large disks");
        field("Known problem")->setText("Slow");
        button("Save")->click();
        QVERIFY(onDisk().contains("        name: Big\n        tagline: For large disks\n        requires:\n"));
        QVERIFY(onDisk().contains("        known-problem: Slow\n        load:\n"));
        QCOMPARE(w->detail()->variant().id, "big");   // still that one
    }
    // What Copy Screen of the emulator gives: the display in its real size, and its text.
    static void copyScreen(QSize size, QSize dots, QPoint on) {
        QImage i(size, QImage::Format_Grayscale8);
        i.fill(255);
        const double w = double(size.width()) / dots.width(), h = double(size.height()) / dots.height();
        for (int y = int(on.y() * h) + 1; y < int((on.y() + 1) * h) - 1; ++y)
            for (int x = int(on.x() * w) + 1; x < int((on.x() + 1) * w) - 1; ++x) i.scanLine(y)[x] = 0;
        auto* m = new QMimeData;
        m->setImageData(i);
        m->setText("READY");
        QApplication::clipboard()->setMimeData(m);
    }
    void drawsADisplay() {
        QImage one(624, 128, QImage::Format_RGB32);
        one.fill(0xe1e1e1);
        for (int y = 0; y < 4; ++y)
            for (int x = 0; x < 4; ++x) one.setPixel(x, y, 0x1e1e1e);
        const auto shown = pictures::shown(one);
        QVERIFY(shown.glass);
        QCOMPARE(pictures::displaySize(*shown.glass, 4 * 164 + 3, 1), QSizeF(4 * 164, 4 * 40));
        QCOMPARE(pictures::displaySize(*shown.glass, 164, 2), QSizeF(164, 40));
        QImage out(8 * 164, 8 * 40, QImage::Format_RGB32);
        out.fill(Qt::red);
        QPainter p(&out);
        pictures::paintDisplay(p, out.rect(), shown, 0);
        p.end();
        const QRgb glass = qRgb(159, 180, 152), ink = qRgb(0x20, 0x28, 0x18);
        QCOMPARE(out.pixel(31, 32), glass);   // the border, four dots wide
        QCOMPARE(out.pixel(32, 32), ink);
        QCOMPARE(out.pixel(37, 37), ink);
        QCOMPARE(out.pixel(39, 32), glass);   // the gap to the next dot
        QCOMPARE(out.pixel(8 * 164 - 1, 8 * 40 - 1), glass);
        const auto low = pictures::shown(one.copy(0, 0, 624, 28));
        QVERIFY(low.glass && low.glass != shown.glass);
        QCOMPARE(low.glass->background, QColor(150, 158, 142));
        QVERIFY(!pictures::shown(one.copy(0, 0, 600, 100)).glass);
        // Two displays with the same dots; the machine tells them apart. There are gaps between the characters.
        const auto two = pictures::shown(one.copy(0, 0, 480, 56));
        QCOMPARE(two.glass->machines, QStringList{"PC-1475"});
        QCOMPARE(pictures::on(two, {"PC-1600", "PC-1261"}).glass->machines, QStringList{"PC-1261"});
        QCOMPARE(pictures::on(two, {"PC-1262"}).glass, two.glass);
        // Characters every 6 dots: 23 x 6 + 5 dots across, and the border
        QCOMPARE(pictures::displaySize(*two.glass, 151 * 8, 1).width(), 151.0 * 8);
    }
    // A display is as high as it has to be, however wide the window is and whatever else is on the page.
    void showsWholeDisplays() {
        QImage i(624, 128, QImage::Format_RGB32);
        i.fill(0xe1e1e1);
        i.setPixel(0, 0, 0);
        i.save(fx->at("two.png"));
        fx->write("test.catalog.yaml", Fixture::text().replace("      - { file: snake.png, caption: The title }\n",
            "      - { file: snake.png, caption: The title }\n      - { file: two.png, caption: Another }\n")
            .replace("      Second paragraph.\n", ("      " + QByteArray("Many words. ").repeated(18) + "\n\n").repeated(14)));
        QString error;
        QVERIFY2(w->open(fx->file(), &error), qPrintable(error));
        w->select("snake");
        for (const QSize size : {QSize(1700, 1000), QSize(1700, 700), QSize(1360, 880), w->minimumSize()}) {
            w->resize(size);
            QTest::qWait(50);
            const auto all = w->detail()->findChildren<PictureView*>();
            QCOMPARE(all.size(), 2);
            for (auto* v : all) QVERIFY2(v->height() >= v->heightForWidth(v->width()), qPrintable(QString("%1 x %2, not %3 high, window %4").arg(v->width()).arg(v->height()).arg(v->heightForWidth(v->width())).arg(size.width())));
        }
    }
    void pastesAScreenshot() {
        w->select("snake");
        button("Edit")->click();
        QApplication::clipboard()->setText("Boa");
        button("Paste screenshot")->click();
        QVERIFY(says("There is no picture on the clipboard."));
        field("Name")->selectAll();
        QTest::keySequence(field("Name"), QKeySequence::Paste);   // text is still pasted as text
        QCOMPARE(field("Name")->text(), "Boa");
        field("Name")->setText("Snake");
        QVERIFY(!w->detail()->form()->dirty());
        copyScreen({2102, 425}, {156, 32}, {155, 31});
        QTest::keySequence(field("Name"), QKeySequence::Paste);
        QCOMPARE(field("Name")->text(), "Snake");
        QVERIFY(w->detail()->form()->dirty());
        QTRY_VERIFY(says("snake-2.png (new)"));   // there is a snake.png
        QTRY_VERIFY(named<QLineEdit>("Caption", 1)->hasFocus());
        button("Save")->click();
        QVERIFY(says("It needs a caption."));
        QVERIFY(!QFile::exists(fx->at("snake-2.png")));
        named<QLineEdit>("Caption", 1)->setText("Game over");
        byName("Move up", 1)->click();
        QTest::qWait(10);
        button("Save")->click();
        QVERIFY(!w->detail()->form());
        QVERIFY2(onDisk().contains("    screenshots:\n      - file: snake-2.png\n        caption: Game over\n      - "), onDisk());
        const QImage saved(fx->at("snake-2.png"));
        QCOMPARE(saved.size(), QSize(624, 128));
        for (int y = 0; y < 128; ++y)
            for (int x = 0; x < 624; ++x) QCOMPARE(qGray(saved.pixel(x, y)), x >= 620 && y >= 124 ? 30 : 225);
        QTRY_VERIFY(says("Game over"));
        // Out again; the file stays
        button("Edit")->click();
        QTRY_VERIFY(says("snake-2.png"));
        byName("Remove from the catalog", 0)->click();
        button("Save")->click();
        QCOMPARE(onDisk(), Fixture::text());
        QVERIFY(QFile::exists(fx->at("snake-2.png")));
    }
    void pastesForAnEdition() {
        w->select("disk");
        button("Edit")->click();
        copyScreen({2457, 118}, {156, 7}, {0, 0});
        QTest::keySequence(area("Description"), QKeySequence::Paste);
        QTRY_VERIFY(says("started.png (new)"));
        field("Caption")->setText("Files");
        // It can't be written: nothing is left behind
        fx->write("img", "in the way");
        button("Save")->click();
        QVERIFY(says("The file can't be written."));
        QCOMPARE(onDisk(), Fixture::text());
        QVERIFY(QFile::remove(fx->at("img")));
        button("Save")->click();
        QVERIFY2(onDisk().contains("        name: Small\n        screenshots:\n          - file: img/started.png\n            caption: Files\n"), onDisk());
        QCOMPARE(QImage(fx->at("img/started.png")).size(), QSize(624, 28));
        // Another picture stays as it is. With text beside it, a text field takes the text.
        QImage photo(200, 100, QImage::Format_RGB32);
        photo.fill(Qt::red);
        auto* m = new QMimeData;
        m->setImageData(photo);
        m->setText("cells");
        QApplication::clipboard()->setMimeData(m);
        button("Edit")->click();
        field("Name")->selectAll();
        QTest::keySequence(field("Name"), QKeySequence::Paste);
        QCOMPARE(field("Name")->text(), "cells");
        field("Name")->setText("Disk Tool");
        button("Paste screenshot")->click();
        QTRY_VERIFY(says("started-2.png (new)"));
        named<QLineEdit>("Caption", 1)->setText("A photo");
        button("Save")->click();
        QCOMPARE(QImage(fx->at("img/started-2.png")).pixel(5, 5), qRgb(255, 0, 0));
    }
    void writesInstructions() {
        w->select("byhand");
        button("Instructions")->click();
        QTRY_VERIFY(says("No instructions yet"));
        button("Write instructions")->click();
        QCOMPARE(field("New file")->text(), "snake.md");   // beside snake.bas
        area("Instructions")->setPlainText("# By Hand\n\nInsert it.");
        button("Save")->click();
        QVERIFY(says("There is a file with this name already."));
        field("New file")->setText("byhand.md");
        button("Save")->click();
        QCOMPARE(fx->read("byhand.md"), "# By Hand\n\nInsert it.\n");
        QVERIFY(onDisk().contains("    instructions: byhand.md\n    category: tools\n"));
        QCOMPARE(w->detail()->tab(), DetailPanel::Instructions);
        QVERIFY(w->findChild<QTextBrowser*>()->toPlainText().contains("Insert it."));
        // Its text, then another file, then none
        button("Edit")->click();
        area("Instructions")->setPlainText("# By Hand\n\nTurn it.\n");
        button("Save")->click();
        QCOMPARE(fx->read("byhand.md"), "# By Hand\n\nTurn it.\n");
        button("Change link…")->click();
        field("File")->setText("none.md");
        button("Save")->click();
        QVERIFY(says("There is no such file."));
        field("File")->setText("snake.md");
        button("Save")->click();
        QVERIFY(onDisk().contains("    instructions: snake.md\n    category: tools\n"));
        button("Change link…")->click();
        button("Remove link")->click();
        QCOMPARE(onDisk(), Fixture::text());
        QTRY_VERIFY(says("No instructions yet"));
        QVERIFY(QFile::exists(fx->at("snake.md")));
    }
    void editsTheSource() {
        w->select("snake");
        button("Source")->click();
        button("Edit")->click();
        QVERIFY(says("2 editions use this file"));
        auto* text = area("Source");
        text->setPlainText(text->toPlainText().replace("REM snake", "REM boa"));
        button("Save")->click();
        QCOMPARE(fx->read("snake.bas"), "10 REM boa\r\n20 GOTO 40\r\n30 PRINT \"GOTO 10\"\r\n40 GOSUB 10,30:END\r\n\x1a");
        QCOMPARE(onDisk(), Fixture::text());
        QCOMPARE(w->detail()->tab(), DetailPanel::Source);
        QVERIFY(w->detail()->source()->listing()->toPlainText().contains("REM boa"));
        // Somebody else has changed it too
        button("Edit")->click();
        area("Source")->setPlainText("10 END\n");
        fx->write("snake.bas", "10 STOP\n");
        answer("Keep Editing");
        button("Save")->click();
        QCOMPARE(fx->read("snake.bas"), "10 STOP\n");
        QVERIFY(w->detail()->form());
        answer("Replace");
        button("Save")->click();
        QVERIFY(fx->read("snake.bas").startsWith("10 END"));
        // Not UTF-8: hands off
        fx->write("snake.bas", "10 PRINT \"\x81\"\n");
        w->select("byhand");
        w->select("snake");
        QVERIFY(!button("Edit")->isEnabled());
    }
    void showsTypedPrograms() {
        fx->write("test.catalog.yaml", Fixture::text().replace("      - basic: snake.bas\n      - note: Insert the disk\n",
            "      - type: 10 PRINT 1\n        mode: pro\n      - type: 20 GOTO 10\n        mode: pro\n"));
        QString error;
        QVERIFY2(w->open(fx->file(), &error), qPrintable(error));
        auto* kind = named<QComboBox>("Type of program");
        QCOMPARE(kind->itemText(1), "With a program (3)");
        QCOMPARE(kind->itemText(5), "Preset only (0)");
        w->select("byhand");
        QTRY_VERIFY(says("BASIC, typed by Launch"));
        button("Source")->click();
        QCOMPARE(w->detail()->source()->listing()->toPlainText(), "PRINT 1\nGOTO 10");
        QVERIFY(says("Typed by Launch"));
        QVERIFY(!button("Edit")->isEnabled());
        QVERIFY(!button("Change link…"));
        kind->setCurrentIndex(5);
        emit kind->activated(5);
        QCOMPARE(w->findChild<ProgramList*>("programs")->model()->rowCount(), 0);
        QCOMPARE(kind->currentText(), "Preset only (0)");
    }
    void linksTheSource() {
        fx->write("small.asm", "  .machine pc1600\nstart: ld a,1 ; one\n");
        w->select("disk");
        button("Source")->click();
        QTRY_VERIFY(says("When you have disassembled it"));
        QVERIFY(!button("Edit")->isEnabled());
        button("Change link…")->click();
        field("File")->setText("small.asm");
        QVERIFY(says("This source has no .entry"));
        QVERIFY(says("small.asm"));   // also in the line of what is loaded
        button("Save")->click();
        QVERIFY2(onDisk().contains("        load:\n          - assembly: small.asm\n      - id: big"), onDisk());
        QCOMPARE(w->detail()->source()->listing()->toPlainText(), "  .machine pc1600\nstart: ld a,1 ; one");
        QVERIFY(button("Edit")->isEnabled());
        // A form could not keep such a byte
        fx->write("small.asm", QByteArray("  nop\0\n", 7));
        w->select("snake");
        w->select("disk");
        button("Source")->click();
        QVERIFY(!button("Edit")->isEnabled());
        // Back to code: its header has the address
        button("Change link…")->click();
        field("File")->setText("started.bin");
        QCOMPARE(field("Start address")->text(), "0xC000");
        field("Load address")->setText("&c000");
        button("Save")->click();
        QVERIFY2(onDisk().contains("          - machine-code: started.bin\n            address: 0xC000\n            start: 0xC000\n"), onDisk());
    }
    void addsAManual() {
        w->select("snake");
        button("Manual")->click();
        QTRY_VERIFY(says("No manual yet"));
        button("Add a manual")->click();
        field("File or web address")->setText("https://");
        button("Save")->click();
        QVERIFY(says("or a web address."));
        field("File or web address")->setText("https://example.org/snake.pdf");
        field("Language")->setText("German");
        button("Save")->click();
        QVERIFY(onDisk().contains("    documents:\n      - url: https://example.org/snake.pdf\n        title: Manual\n        language: [de]\n"));
        QVERIFY(button("Open in browser"));
        w->select("disk");
        button("Manual")->click();
        button("Edit")->click();
        for (auto* b : w->findChildren<QComboBox*>())
            if (b->isVisible() && b->accessibleName() == "For") {
                b->setCurrentIndex(1);
                emit b->activated(1);
            }
        button("Save")->click();   // from the program to the edition
        QVERIFY2(onDisk().contains("        name: Small\n        documents:\n          - file: disk.pdf\n            title: Manual\n            language: [de]\n        load:"), onDisk());
    }
    void editsTheSetup() {
        w->select("snake");
        button("Setup")->click();
        QTRY_VERIFY(says("Load BASIC"));
        button("Edit")->click();
        QVERIFY(check("the emulator")->isChecked());
        button("Add a step")->click();
        QVERIFY(!check("the emulator")->isChecked());
        QVERIFY(says("Cleared, because steps or presets have changed."));
        button("Save")->click();
        QTRY_VERIFY(says("What should be typed?"));
        field("Step 3")->setText("CLOAD");
        QVERIFY(says("CLOAD"));   // the line of what is loaded follows
        byName("Move up", 2)->click();
        field("Memory, needs")->setText("much");
        button("Save")->click();
        QVERIFY(w->detail()->form());
        field("Memory, needs")->setText("48 KB");
        field("Printer, can also use")->setText("CE-150, CE-1600P");
        button("Save")->click();
        QVERIFY(!w->detail()->form());
        QVERIFY2(onDisk().contains("      machines: [PC-1600]\n      ram: 48\n    optional:\n      printer: [CE-150, CE-1600P]\n    load:\n      - basic: snake.bas\n"
                                   "      - type: CLOAD\n        mode: run\n      - type: RUN\n        mode: run\n  - id: disk\n"), onDisk());
    }
    void showsAndEditsThePreset() {
        w->select("snake");
        button("Preset")->click();
        QTRY_VERIFY(says("No preset of its own"));
        QVERIFY(!button("Edit")->isEnabled());
        fx->write("a.pc1600", "# One\r\nfamily: PC-1600\r\nkeys:   # typed\r\n");
        fx->write("b.pc1600", "family: PC-1600\n");
        button("Add a preset in Setup")->click();
        QCOMPARE(w->detail()->tab(), DetailPanel::Setup);
        QVERIFY(check("the emulator")->isChecked());
        button("Add a preset")->click();
        QTRY_VERIFY(!w->detail()->findChildren<QLineEdit*>().isEmpty());
        QTest::qWait(10);
        field("Preset")->setText("a.pc1600");
        QVERIFY(!check("the emulator")->isChecked());   // another preset is another thing to start
        button("Add a preset")->click();
        QTest::qWait(10);
        named<QLineEdit>("Preset", 1)->setText("b.pc1600");
        button("Save")->click();
        QVERIFY2(onDisk().contains("    presets:\n      - a.pc1600\n      - b.pc1600\n    load:\n"), onDisk());
        button("Preset")->click();
        QCOMPARE(w->detail()->preset()->listing()->toPlainText(), "# One\nfamily: PC-1600\nkeys:   # typed");
        const QByteArray catalog = onDisk();
        button("Edit")->click();
        area("Preset")->setPlainText("# Two\nfamily: PC-1600\n");
        button("Save")->click();
        QCOMPARE(fx->read("a.pc1600"), "# Two\r\nfamily: PC-1600\r\n");
        QCOMPARE(onDisk(), catalog);
        QCOMPARE(w->detail()->tab(), DetailPanel::Preset);
        QVERIFY(w->detail()->preset()->listing()->toPlainText().startsWith("# Two"));
        // The other one stays chosen after it was edited
        auto* files = named<QComboBox>("Source to show");
        files->setCurrentIndex(1);
        emit files->activated(1);
        button("Edit")->click();
        area("Preset")->setPlainText("family: PC-1500\n");
        button("Save")->click();
        QCOMPARE(fx->read("b.pc1600"), "family: PC-1500\n");
        QCOMPARE(files->currentIndex(), 1);
        QFile::remove(fx->at("b.pc1600"));
        w->select("byhand");
        w->select("snake");
        button("Preset")->click();
        files->setCurrentIndex(1);
        emit files->activated(1);
        QVERIFY(!button("Edit")->isEnabled());
        button("Launch")->click();
        QVERIFY(!button("Preset"));   // the reader has none
    }
    void showsTheRelatedFiles() {
        fx->write("a.pc1600", "family: PC-1600\nslot-1: { file: card.module.yaml }\n");
        fx->write("card.module.yaml", "format: memory-module   # a card\n\nformat-version: 1\n");
        fx->write("card.img", QByteArray("a\0b", 3));
        w->select("snake");
        button("Setup")->click();
        button("Edit")->click();
        const auto add = [&](const char* what, const char* name, int i, const char* file) {
            button(what)->click();
            QTest::qWait(10);
            named<QLineEdit>(name, i)->setText(file);
        };
        add("Add a related file", "Related file", 0, "none.yaml");
        QVERIFY(check("the emulator")->isChecked());   // Launch does not use the list
        button("Save")->click();
        QVERIFY(says("There is no such file."));
        field("Related file")->setText("card.module.yaml");
        add("Add a related file", "Related file", 1, "card.img");
        add("Add a preset", "Preset", 0, "a.pc1600");
        button("Save")->click();
        QVERIFY2(onDisk().contains("    presets:\n      - a.pc1600\n    files:\n      - card.module.yaml\n      - card.img\n"), onDisk());
        QTRY_VERIFY(says("card.module.yaml, card.img"));
        button("Preset")->click();
        QVERIFY(button("Edit")->isEnabled());
        for (auto* c : w->findChildren<QComboBox*>()) QVERIFY(!c->isVisible() || c->accessibleName() != "Source to show");   // the preset only
        button("About")->click();
        QTRY_VERIFY(says("2 files"));
        button("Related Files")->click();
        auto* files = named<QComboBox>("Source to show");
        const auto show = [&](int i) {
            files->setCurrentIndex(i);
            emit files->activated(i);
        };
        QCOMPARE(files->count(), 2);
        auto* listing = w->detail()->related()->listing();
        QCOMPARE(listing->toPlainText(), "format: memory-module   # a card\n\nformat-version: 1");
        QVERIFY(listing->isReadOnly());
        QVERIFY(!button("Edit")->isEnabled());
        show(1);
        QTRY_VERIFY(says("Not a text file"));
        QVERIFY(!button("Edit")->isEnabled());
        // A missing one says so
        QFile::remove(fx->at("card.module.yaml"));
        show(0);
        QVERIFY(says("The file is missing"));
        QVERIFY(!button("Edit")->isEnabled());
        w->select("disk");
        button("Related Files")->click();
        QTRY_VERIFY(says("No related files"));
    }
    void showsTheSourceFilesThatTheCatalogNames() {
        w->select("snake");
        button("Setup")->click();
        button("Edit")->click();
        for (int i = 0; i < 2; ++i) {
            button("Add a source file")->click();
            QTest::qWait(10);
            named<QLineEdit>("Source file", i)->setText(i ? "extra.bas" : "started.bin");
        }
        fx->write("extra.bas", "10 END\n");
        QVERIFY(check("the emulator")->isChecked());   // Launch does not use the list
        button("Save")->click();
        QVERIFY2(onDisk().contains("    source-files:\n      - started.bin\n      - extra.bas\n    load:\n"), onDisk());
        button("About")->click();
        QTRY_VERIFY(says("started.bin, "));
        QVERIFY(says("extra.bas, "));
        QVERIFY(!says("snake.bas, "));   // a step loads it, but the list alone counts
        // The first one is shown, also without text
        button("Source")->click();
        QTRY_VERIFY(says("Machine code, "));
        QVERIFY(!button("Edit")->isEnabled());
        QVERIFY(!button("Change link…"));
        auto* files = named<QComboBox>("Source to show");
        QCOMPARE(files->count(), 2);
        files->setCurrentIndex(1);
        emit files->activated(1);
        button("Edit")->click();
        area("Source")->setPlainText("10 STOP\n");
        button("Save")->click();
        QCOMPARE(fx->read("extra.bas"), "10 STOP\n");
    }
    void theSmallestWindowShowsTheTabs() {
        w->select("disk");
        w->resize(w->minimumSize());
        QTest::qWait(20);
        int end = 0;
        for (const char* name : {"About", "Instructions", "Source", "Preset", "Related Files", "Manual", "Setup", "Raw YAML"}) {
            auto* b = button(name);
            QVERIFY2(b && b->width() >= b->fontMetrics().horizontalAdvance(b->text()) + 6, name);
            QVERIFY(b->x() >= end);
            end = b->x() + b->width();
        }
        QVERIFY(end <= w->detail()->width() - 12);
    }
    void showsTheRawEntry() {
        w->select("disk");
        button("Raw YAML")->click();
        int first = 0;
        const QByteArray text = edits::entryText(Fixture::text(), "disk", &first);
        auto* shown = w->detail()->raw()->listing();
        QCOMPARE(shown->toPlainText() + '\n', QString(text));
        QVERIFY(shown->isReadOnly());
        QVERIFY(!button("Edit")->isEnabled());
        // A mark is written into the entry, and seen here at once
        QTest::keyClick(w->findChild<Stars*>(), Qt::Key_4);
        QVERIFY(onDisk().contains("    rating: 4\n"));
        QVERIFY(shown->toPlainText().contains("    rating: 4\n"));
        // Also one that is made on another tab
        button("About")->click();
        QTest::keyClick(w->findChild<Stars*>(), Qt::Key_5);
        button("Raw YAML")->click();
        QVERIFY(shown->toPlainText().contains("    rating: 5\n"));
        w->select("byhand");
        w->detail()->setTab(DetailPanel::Raw);
        QVERIFY(shown->toPlainText().startsWith("  - id: byhand"));
        button("Launch")->click();
        QVERIFY(!button("Raw YAML"));
    }
    void testedComesBack() {
        w->select("snake");
        button("Setup")->click();
        button("Edit")->click();
        field("Step 2")->setText("RUN 10");
        QVERIFY(!check("the emulator")->isChecked());
        field("Step 2")->setText("RUN");
        QVERIFY(check("the emulator")->isChecked());
        QVERIFY(!w->detail()->form()->dirty());
    }
    void asksBeforeLeaving() {
        w->select("snake");
        button("Edit")->click();
        w->select("disk");   // nothing changed: no question
        QCOMPARE(w->detail()->program()->id, "disk");
        w->select("snake");
        button("Edit")->click();
        field("Name")->setText("Boa");
        answer("Keep Editing");
        w->select("disk");
        QCOMPARE(w->detail()->program()->id, "snake");
        QCOMPARE(w->programs()->at(w->findChild<ProgramList*>()->currentIndex().row())->id, "snake");
        answer("Keep Editing");
        button("Setup")->click();
        QVERIFY(button("About")->isChecked());
        answer("Keep Editing");
        w->setWall(true);
        QVERIFY(field("Name")->isVisible());
        answer("Keep Editing");
        QVERIFY(!w->close());
        Filter f;
        f.search = "disk";   // the program stays, and so does the form
        w->setFilter(f);
        QCOMPARE(field("Name")->text(), "Boa");
        f.machine = "PC-1500";
        answer("Keep Editing");
        w->setFilter(f);
        QVERIFY(w->filter().machine.isEmpty());
        answer("Don’t Save");
        w->select("disk");
        QCOMPARE(w->detail()->program()->id, "disk");
        QCOMPARE(onDisk(), Fixture::text());
        w->setFilter({});
        w->select("snake");
        button("Edit")->click();
        field("Name")->setText("Boa");
        answer("Save");
        w->select("disk");
        QCOMPARE(w->detail()->program()->id, "disk");
        QVERIFY(onDisk().contains("name: Boa"));
        w->select("snake");
        button("Edit")->click();
        field("Name")->setText("Cobra");
        button("Cancel")->click();
        QVERIFY(says("Boa"));
        QVERIFY(onDisk().contains("name: Boa"));
    }
    void keepsTheFormIfItCannotSave() {
        w->select("snake");
        button("Edit")->click();
        field("Name")->setText("Boa");
        QFile::setPermissions(fx->file(), QFile::ReadOwner);
        button("Save")->click();
        QVERIFY(says("Changes not saved."));
        QVERIFY(says("Your text stays here."));
        QCOMPARE(field("Name")->text(), "Boa");
        QFile::setPermissions(fx->file(), QFile::ReadOwner | QFile::WriteOwner);
        button("Try again")->click();
        QVERIFY(!says("not saved."));
        QVERIFY(onDisk().contains("name: Boa"));
    }
    void editsBesideOthers() {
        w->select("snake");
        fx->write("test.catalog.yaml", Fixture::text().replace("Eat and grow", "Meanwhile"));
        button("Edit")->click();   // starts with what the file says now
        QCOMPARE(field("Tagline")->text(), "Meanwhile");
        field("Name")->setText("Boa");
        fx->write("test.catalog.yaml", Fixture::text().replace("Copies files.", "Copies all files."));
        button("Save")->click();   // another key: no question
        QVERIFY(onDisk().contains("name: Boa") && onDisk().contains("Copies all files."));
        button("Edit")->click();
        field("Name")->setText("Cobra");
        fx->write("test.catalog.yaml", Fixture::text().replace("name: Snake", "name: Viper"));
        answer("Keep Editing");
        button("Save")->click();
        QVERIFY(onDisk().contains("name: Viper"));
        answer("Replace");
        button("Save")->click();
        QVERIFY(onDisk().contains("name: Cobra"));
    }
    void theReaderDoesNotEdit() {
        w->select("byhand");
        button("Launch")->click();
        QVERIFY(!button("Edit") && !button("Setup") && !button("Change link…"));
        QTRY_VERIFY(says("Insert the disk"));
    }
    void copiesAStep() {
        fx->write("steps.catalog.yaml", Fixture::text().replace("      - note: Insert the disk\n",
                  "      - note: Insert the disk\n      - type: OPEN 1\n        mode: run\n      - type: RUN\n        mode: run\n"));
        QString error;
        QVERIFY2(w->open(fx->at("steps.catalog.yaml"), &error), qPrintable(error));
        w->select("byhand");
        QCoreApplication::processEvents();
        QLabel* step = nullptr;
        for (auto* l : w->findChildren<QLabel*>("step"))
            if (l->isVisible() && l->text() == "OPEN 1") step = l;
        QVERIFY(step);
        const auto copy = [](QWidget* at) {
            QGuiApplication::clipboard()->clear();
            QTest::keySequence(at, QKeySequence::Copy);
            return QGuiApplication::clipboard()->text();   // exactly: a line end would be typed as ENTER
        };
        const QPoint at(8, step->height() / 2);
        QTest::mouseDClick(step, Qt::LeftButton, {}, at);
        QCOMPARE(copy(step), "OPEN");
        QTest::mouseClick(step, Qt::LeftButton, {}, at);
        QCOMPARE(copy(step), "OPEN 1");
    }
    void copiesFromInstructionsAndListing() {
        fx->write("snake.md", "# Snake\n\nText.\n\n- `LIST 10`\n- other\n\nPress `F1`\n\n```\nCODE 1\nCODE 2\n```\n");
        w->select("snake");
        button("Instructions")->click();
        auto* text = w->findChild<QTextBrowser*>();
        const auto copy = [&](const QString& what) {
            QTextCursor c = text->document()->find(what);
            // As a triple click does it, with the line end
            c.movePosition(QTextCursor::StartOfBlock);
            c.movePosition(QTextCursor::EndOfBlock, QTextCursor::KeepAnchor);
            c.movePosition(QTextCursor::NextCharacter, QTextCursor::KeepAnchor);
            text->setTextCursor(c);
            text->copy();
            return QGuiApplication::clipboard()->text();
        };
        QCOMPARE(copy("LIST 10"), "LIST 10");
        QCOMPARE(copy("CODE 1"), "CODE 1");
        QCOMPARE(copy("Press"), "Press  F1 ");
        QCOMPARE(QGuiApplication::clipboard()->mimeData()->formats(), QStringList({"text/plain"}));
        button("Source")->click();
        ListingEdit* l = w->detail()->source()->listing();
        QTextCursor c(l->document()->findBlockByNumber(1));
        c.select(QTextCursor::BlockUnderCursor);
        l->setTextCursor(c);
        l->copy();
        QCOMPARE(QGuiApplication::clipboard()->text(), "GOTO 40");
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
    void rates() {
        w->select("snake");
        auto* stars = w->findChild<Stars*>();
        QTest::mouseClick(stars, Qt::LeftButton, {}, stars->star(4).center());
        QCOMPARE(stars->rating(), 4);
        QVERIFY(onDisk().contains("    rating: 4\n"));
        QTest::keyClick(stars, Qt::Key_Right);
        QCOMPARE(w->catalog().find("snake")->rating, 5);
        Filter f;
        f.category = Filter::kFavorites;
        w->setFilter(f);
        QCOMPARE(w->programs()->rowCount(), 1);
        QTest::mouseClick(stars, Qt::LeftButton, {}, stars->star(5).center());   // the same one: away with it
        QCOMPARE(onDisk(), Fixture::text());
        QCOMPARE(w->programs()->rowCount(), 0);
        QCOMPARE(w->detail()->program()->id, "snake");   // it stays
        QVERIFY(says("No favorites yet"));
        button("Show all programs")->click();
        QCOMPARE(w->programs()->rowCount(), 3);
    }
    void tracksTheWork() {
        w->select("disk");
        choose(Work::Documentation, Work::Todo);
        QVERIFY(onDisk().contains("        work:\n          documentation: todo\n        load:\n"));
        QCOMPARE(w->catalog().find("disk")->status(), Program::Todo);
        QTest::keyClicks(note(), "Explain it");
        w->select("snake");   // without Enter
        QVERIFY(onDisk().contains("          note: Explain it\n"));
        QVERIFY(note()->text().isEmpty());
        w->select("disk");
        QCOMPARE(note()->text(), "Explain it");
        Filter f;
        f.status = Program::Todo;
        w->setFilter(f);
        QCOMPARE(w->programs()->rowCount(), 1);
        choose(Work::Documentation, Work::Fixed);
        QCOMPARE(w->programs()->rowCount(), 0);
    }
    void keepsTheNoteOfAnEdition() {
        w->select("disk");
        QTest::keyClicks(note(), "For small");
        chooseEdition("Big");
        QCOMPARE(w->catalog().find("disk")->variants[0].work.note, "For small");
        QVERIFY(w->catalog().find("disk")->variants[1].work.note.isEmpty());
        QVERIFY(note()->text().isEmpty());
    }
    void countsLaunches() {
        w->select("snake");
        QVERIFY(says("Never launched"));
        button("Launch")->click();
        QVERIFY(says("Launched once"));
        QVERIFY(!w->findChild<Stars*>()->hasFocus());
        button("Start again")->click();
        QVERIFY(says("Launched twice"));
        QCOMPARE(onDisk(), Fixture::text());   // the catalog is left alone
        emulator->works = false;
        button("Start again")->click();
        QVERIFY(says("Launched twice"));
        // The next time, and only for this program
        emulator = new FakeEmulator;
        w = std::make_unique<MainWindow>(emulator, fx->at("settings.ini"));
        w->show();
        QString error;
        QVERIFY2(w->open(fx->file(), &error), qPrintable(error));
        w->select("snake");
        QVERIFY(says("Launched twice"));
        Filter f;
        f.neverLaunched = true;
        w->setFilter(f);
        QCOMPARE(w->programs()->rowCount(), 2);
        // Another catalog has a program with the same ID
        fx->write("other.catalog.yaml", Fixture::text().replace("catalog-id: test", "catalog-id: other"));
        QVERIFY2(w->open(fx->at("other.catalog.yaml"), &error), qPrintable(error));
        w->select("snake");
        QVERIFY(says("Never launched"));
    }
    void tellsWhatIsNotSaved() {
        w->select("snake");
        QFile::setPermissions(fx->file(), QFile::ReadOwner);
        choose(Work::Launch, Work::Ok);
        QVERIFY(says("Launch status not saved."));
        QVERIFY(says("The catalog file can't be written."));
        QCOMPARE(w->catalog().find("snake")->status(), Program::New);
        QTest::keyClicks(note(), "Kept");
        QTest::keyClick(note(), Qt::Key_Return);
        QVERIFY(says("Note not saved."));
        QCOMPARE(note()->text(), "Kept");
        button("Launch")->click();
        QCOMPARE(emulator->presets.size(), 1);
        QVERIFY(says("Launched once"));
        QVERIFY(says("Note not saved."));
        QFile::setPermissions(fx->file(), QFile::ReadOwner | QFile::WriteOwner);
        button("Try again")->click();
        QVERIFY(!says("not saved."));
        QVERIFY(onDisk().contains("      note: Kept\n"));
    }
    void keepsWhatOthersWrote() {
        w->select("snake");
        fx->write("test.catalog.yaml", Fixture::text().replace("tagline: Eat and grow", "tagline: Written meanwhile"));
        choose(Work::Program, Work::Ok);
        QVERIFY(onDisk().contains("tagline: Written meanwhile"));
        QVERIFY(onDisk().contains("      program: ok\n"));
        QVERIFY(says("Written meanwhile"));
        QCOMPARE(w->detail()->program()->id, "snake");
    }
    void theSmallestReaderShowsTheButton() {
        w->select("disk");
        button("Launch")->click();
        w->resize(400, 480);
        QCoreApplication::processEvents();
        QCOMPARE(w->size(), QSize(400, 480));
        QVERIFY(button("Start again")->geometry().right() < w->detail()->width() - 10);
    }
    void withoutTheEmulator() {
        emulator->here = false;
        emulator->set(false);
        w->select("snake");
        QVERIFY(!button("Launch")->isEnabled());
        QVERIFY(says("Calc-U-1600 is not installed."));
    }
    void launchesCalculators() {
        fx->write("test.catalog.yaml", Fixture::text() + Fixture::calculator());
        fx->write("sum.ti59", "format-version: 2\nmodel: TI-59\n");
        QString error;
        QVERIFY2(w->open(fx->file(), &error), qPrintable(error));
        emulator->here = false;   // Calc-U-1600 only
        emulator->set(true);
        w->select("sum");
        QVERIFY(says("Calc-U-59 is not running"));
        QVERIFY(says("Starts Calc-U-59 in its own window."));
        QVERIFY(says("sum.ti59"));
        QTRY_VERIFY(says("Keystroke program"));
        QVERIFY(says("ML module; PC-100C"));
        button("Launch")->click();
        QCOMPARE(emulator->products, QList<Product>{Product::CalcU59});
        QCOMPARE(emulator->presets, QStringList{fx->at("sum.ti59")});
        QVERIFY(says("Uses the Calc-U-59 that is open."));
        QVERIFY(says("Launched once") || w->reading());
        button("Back to catalog")->click();
        w->select("snake");
        QVERIFY(says("Calc-U-1600 is running"));
        QVERIFY(says("Calc-U-1600 is not installed."));
    }
    void editsTheSetupOfACalculator() {
        const QByteArray text = Fixture::text() + Fixture::calculator();
        fx->write("test.catalog.yaml", text);
        fx->write("sum.ti59", "model: TI-59\n");
        fx->write("sum.ti58", "model: TI-58\n");
        QString error;
        QVERIFY2(w->open(fx->file(), &error), qPrintable(error));
        w->select("sum");
        button("Setup")->click();
        button("Edit")->click();
        QVERIFY(says("Module") && !says("Disk drive") && !button("Add a step"));
        field("Printer, needs")->clear();
        field("Printer, can also use")->setText("PC-100C");
        button("Save")->click();
        QVERIFY(!w->detail()->form());
        QCOMPARE(onDisk(), QByteArray(text).replace("      printer: [PC-100C]\n", "    optional:\n      printer: [PC-100C]\n"));
        // Without its preset there is nothing left
        button("Edit")->click();
        named<QPushButton>("Remove the preset")->click();
        button("Save")->click();
        QVERIFY(w->detail()->form());
        QVERIFY(says("At least one step, or a preset."));
        button("Cancel")->click();
    }
    void tellsWhatWentWrong() {
        w->select("snake");
        button("Launch")->click();
        emit emulator->failed(Product::CalcU1600, "no");
        QVERIFY(says("Calc-U-1600 could not be started: no"));
    }
    // With CATALOG_LAUNCH=1: the installed Calc-U-1600 is started, gets a second program and quits by hand or
    // by whoever runs this test. It replaces the machine of one that is open.
    void reallyLaunches() {
        if (!qEnvironmentVariableIsSet("CATALOG_LAUNCH")) QSKIP("CATALOG_LAUNCH is not set");
        w = std::make_unique<MainWindow>(Emulator::create(nullptr), fx->at("settings.ini"));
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
        const QString look = qEnvironmentVariable("CATALOG_LOOK");   // light or dark: only that one
        for (const bool dark : {false, true}) {
            if (look == (dark ? "light" : "dark")) continue;
            theme::setDark(*qApp, dark);
            QTest::qWait(50);
            const auto shot = [&](const QString& name) {
                QTest::qWait(150);
                QVERIFY(w->grab().save(QDir(folder).filePath(name + (dark ? "-dark.png" : ".png"))));
            };
            // CATALOG_SHOW: the IDs of some programs, for another catalog than the big one
            if (const QString ids = qEnvironmentVariable("CATALOG_SHOW"); !ids.isEmpty()) {
                for (const QString& id : ids.split(',')) {
                    w->select(id);
                    w->detail()->setTab(DetailPanel::About);
                    shot(id + "-about");
                    w->detail()->setTab(DetailPanel::Source);
                    shot(id + "-source");
                    w->detail()->setTab(DetailPanel::Related);
                    shot(id + "-related");
                    w->detail()->setTab(DetailPanel::Setup);
                    w->detail()->begin(Form::Setup);
                    shot(id + "-setup");
                    w->detail()->end();
                }
                continue;
            }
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
            // The forms; none is saved
            const auto form = [&](const QString& name, const QString& id, DetailPanel::Tab tab, Form::Kind kind) {
                w->select(id);
                w->detail()->setTab(tab);
                shot(name + "-view");
                w->detail()->begin(kind);
                QVERIFY(w->detail()->form());
                shot(name);
                w->detail()->form()->complete();
                shot(name + "-checked");
                w->detail()->end();
            };
            form("edit-about", "tetris", DetailPanel::About, Form::About);
            form("edit-editions", "filex", DetailPanel::About, Form::About);
            copyScreen({2102, 425}, {156, 32}, {10, 10});
            w->select("tetris");
            w->detail()->begin(Form::About);
            QTest::keySequence(field("Name"), QKeySequence::Paste);
            shot("edit-about-pasted");
            w->detail()->end();
            form("edit-help", "tetris", DetailPanel::Instructions, Form::Instructions);
            form("edit-help-new", "filex", DetailPanel::Instructions, Form::Instructions);
            form("edit-help-link", "tetris", DetailPanel::Instructions, Form::InstructionsLink);
            form("edit-source", "tetris", DetailPanel::Source, Form::Source);
            form("edit-link", "filex", DetailPanel::Source, Form::SourceLink);
            form("edit-manual", "tcall", DetailPanel::Manual, Form::Manual);
            form("edit-manual-new", "tetris", DetailPanel::Manual, Form::Manual);
            form("edit-setup", "filex", DetailPanel::Setup, Form::Setup);
            form("edit-setup-calendar", "calendar", DetailPanel::Setup, Form::Setup);
            {
                const QSize before = w->size();
                w->resize(w->minimumSize());
                form("edit-setup-smallest", "filex", DetailPanel::Setup, Form::Setup);
                form("edit-about-smallest", "filex", DetailPanel::About, Form::About);
                w->resize(before);
            }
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
            w->resize(400, 480);
            shot("reader-smallest");
            w->resize(MainWindow::kReaderWidth, 832);
            w->detail()->setUnsaved("Rating", "The catalog file can't be written.");
            auto* part = w->findChild<PartsRow*>()->part(Work::Documentation);
            part->click();
            shot("reader-not-saved");
            QVERIFY(part->menu()->grab().save(QDir(folder).filePath(dark ? "menu-dark.png" : "menu.png")));
            part->menu()->close();
            w->detail()->setUnsaved({});
            button("Back to catalog")->click();
            emulator->set(false);
            w->select("tetris");
            const QSize before = w->size();
            w->resize(w->minimumSize());
            shot("smallest");
            AboutDialog about;
            about.show();
            QTest::qWait(50);
            QVERIFY(about.grab().save(QDir(folder).filePath(dark ? "about-dark.png" : "about.png")));
            w->resize(before);
        }
    }
};

QTEST_MAIN(WindowTest)
#include "WindowTest.moc"
