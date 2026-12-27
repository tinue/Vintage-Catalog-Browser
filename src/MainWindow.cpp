#include "MainWindow.hpp"

#include <QApplication>
#include <QCloseEvent>
#include <QFile>
#include <QDir>
#include <QFileDialog>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QItemSelectionModel>
#include <QLineEdit>
#include <QMenuBar>
#include <QMessageBox>
#include <QSaveFile>
#include <QScreen>
#include <QScrollBar>
#include <QSettings>
#include <QStackedWidget>
#include <QStandardPaths>
#include <QStatusBar>
#include <QTimer>

#include "DetailPanel.hpp"
#include "Edits.hpp"
#include "Emulator.hpp"
#include "FilterPanel.hpp"
#include "Paths.hpp"
#include "Pictures.hpp"
#include "ProgramList.hpp"
#include "Text.hpp"
#include "Theme.hpp"

static constexpr auto kTitle = "Sharp Program Catalog";
static constexpr QSize kSmallest{1020, 640}, kSmallestReader{400, 480};

MainWindow::MainWindow(Emulator* emulator, QWidget* parent) : QMainWindow(parent), emulator_(emulator) {
    emulator_->setParent(this);
    setWindowTitle(kTitle);
    auto* central = new QWidget;
    central->setObjectName("central");
    auto* all = new QVBoxLayout(central);
    all->setContentsMargins(0, 0, 0, 0);
    all->setSpacing(0);

    band_ = new QWidget;
    band_->setObjectName("band");
    band_->setAttribute(Qt::WA_StyledBackground);
    band_->setFixedHeight(52);
    auto* top = new QHBoxLayout(band_);
    top->setContentsMargins(14, 0, 14, 0);
    top->setSpacing(0);
    search_ = new QLineEdit;
    search_->setAccessibleName("Search the catalog");
    search_->setPlaceholderText("Search name, purpose, author or file");
    search_->setClearButtonEnabled(true);
    search_->setTextMargins(4, 0, 0, 0);
    search_->setMaximumWidth(380);
    search_->setMinimumHeight(28);
    asList_ = button("List", "left");
    asWall_ = button("Displays", "right");
    title_ = label("", theme::body(12));
    title_->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
    top->addWidget(search_, 1);
    top->addSpacing(14);
    top->addWidget(asList_);
    top->addWidget(asWall_);
    top->addWidget(title_, 1);
    all->addWidget(band_);

    pages_ = new QStackedWidget;
    auto* empty = new QWidget;
    auto* middle = new QVBoxLayout(empty);
    middle->setAlignment(Qt::AlignCenter);
    middle->setSpacing(12);
    auto* say = label("", theme::body(14), "Open a program catalog, a file named *.catalog.yaml.");
    say->setAlignment(Qt::AlignCenter);
    middle->addWidget(say);
    auto* first = button("Open Catalog…");
    middle->addWidget(first, 0, Qt::AlignCenter);
    connect(first, &QPushButton::clicked, this, &MainWindow::choose);
    pages_->addWidget(empty);

    auto* browse = new QWidget;
    auto* columns = new QHBoxLayout(browse);
    columns->setContentsMargins(12, 9, 12, 12);
    columns->setSpacing(12);
    filterPanel_ = new FilterPanel;
    columns->addWidget(filterPanel_);

    listPanel_ = new Panel;
    listPanel_->setMinimumWidth(340);
    listPanel_->setMaximumWidth(430);
    auto* listRows = new QVBoxLayout(listPanel_);
    listRows->setContentsMargins(12, 14, 12, 12);
    model_ = new ProgramModel(this);
    list_ = new ProgramList(ProgramList::Rows);
    list_->setModel(model_);
    listRows->addWidget(list_, 1);
    noneBox_ = new QWidget;
    auto* noneRows = new QVBoxLayout(noneBox_);
    noneRows->setAlignment(Qt::AlignTop);
    none_ = label("", theme::body(13, QFont::Bold));
    noneHint_ = label("", theme::body(13), "Give a program 5 stars and it appears here.");
    noneClear_ = button("Clear search and filters");
    noneRows->addWidget(none_);
    noneRows->addWidget(noneHint_);
    noneRows->addWidget(noneClear_, 0, Qt::AlignLeft);
    listRows->addWidget(noneBox_, 1);
    columns->addWidget(listPanel_, 3);

    wallPanel_ = new Panel;
    auto* wallRows = new QVBoxLayout(wallPanel_);
    wallRows->setContentsMargins(12, 14, 12, 12);
    wallModel_ = new ProgramModel(this);
    wallView_ = new ProgramList(ProgramList::Wall);
    wallView_->setModel(wallModel_);
    rest_ = label("small", theme::body(13));
    wallRows->addWidget(wallView_, 1);
    wallRows->addWidget(rest_);
    columns->addWidget(wallPanel_, 1);

    detail_ = new DetailPanel;
    columns->addWidget(detail_, 5);
    pages_->addWidget(browse);
    all->addWidget(pages_, 1);
    setCentralWidget(central);

    file_ = label("", theme::mono(12));
    file_->setWordWrap(false);
    dot_ = new Dot;
    state_ = label("", theme::body(12));
    state_->setWordWrap(false);
    statusBar()->setSizeGripEnabled(false);
    statusBar()->addWidget(file_);
    statusBar()->addPermanentWidget(dot_);
    statusBar()->addPermanentWidget(state_);

    buildMenu();
    connect(search_, &QLineEdit::textChanged, this, [this](const QString& s) {
        Filter f = filter_;
        f.search = s;
        setFilter(f);
    });
    connect(asList_, &QPushButton::clicked, this, [this] { setWall(false); });
    connect(asWall_, &QPushButton::clicked, this, [this] { setWall(true); });
    connect(filterPanel_, &FilterPanel::changed, this, &MainWindow::setFilter);
    connect(filterPanel_, &FilterPanel::cleared, this, [this] { setFilter({}); });
    connect(noneClear_, &QPushButton::clicked, this, [this] { setFilter({}); });
    connect(list_->selectionModel(), &QItemSelectionModel::currentChanged, this, [this](const QModelIndex& i) {
        if (const Program* p = model_->at(i.row()); p && i.isValid() && p->id != selected_) {
            if (!detail_->form()) return select(p->id);
            // Not in the middle of the click: a question may come up.
            QTimer::singleShot(0, this, [this, id = p->id] { select(id); });
        }
    });
    const auto fromWall = [this](const QModelIndex& i) {
        if (const Program* p = wallModel_->at(i.row())) {
            select(p->id);   // the wall is only there without a form
            setWall(false);
        }
    };
    connect(wallView_, &QListView::clicked, this, fromWall);
    connect(wallView_, &QListView::activated, this, fromWall);
    connect(detail_, &DetailPanel::launched, this, &MainWindow::launch);
    connect(detail_, &DetailPanel::back, this, [this] { setReading(false); });
    connect(detail_, &DetailPanel::editWanted, this, &MainWindow::edit);
    connect(detail_, &DetailPanel::saveWanted, this, &MainWindow::save);
    connect(detail_, &DetailPanel::editing, save_, &QAction::setEnabled);
    connect(detail_, &DetailPanel::marked, this, &MainWindow::mark);
    connect(detail_, &DetailPanel::retried, this, [this] { if (unsaved_) mark(marks::Change(*unsaved_)); });
    connect(emulator_, &Emulator::opened, this, [this](const QString& preset) {
        if (const auto it = launches_.constFind(preset); it != launches_.cend()) mark(marks::Change(*it));
    });
    connect(emulator_, &Emulator::changed, this, &MainWindow::showEmulator);
    connect(emulator_, &Emulator::failed, detail_, [this](const QString& why) { detail_->setProblem("Calc-U-1600 could not be started: " + why); });

    setMinimumSize(kSmallest);
    resize(1360, 880);
    band_->setEnabled(false);
    setWall(false);
    showEmulator();
}

void MainWindow::buildMenu() {
    QMenu* file = menuBar()->addMenu("&File");
    QAction* open = file->addAction("&Open Catalog…", QKeySequence::Open, this, &MainWindow::choose);
    open->setMenuRole(QAction::NoRole);
    recent_ = file->addMenu("Open &Recent");
    reload_ = file->addAction("&Reload", QKeySequence("Ctrl+R"), this, [this] { openOrTell(catalog_.file); });
    reload_->setEnabled(false);
    save_ = file->addAction("&Save", QKeySequence::Save, this, &MainWindow::save);
    save_->setEnabled(false);
    file->addSeparator();
    file->addAction("&Quit", QKeySequence::Quit, qApp, &QApplication::closeAllWindows)->setMenuRole(QAction::QuitRole);
    QMenu* view = menuBar()->addMenu("&View");
    view->addAction("&Find", QKeySequence::Find, this, [this] {
        if (reading_) return;
        search_->setFocus();
        search_->selectAll();
    });
    view->addAction("As &List", QKeySequence("Ctrl+1"), this, [this] { if (!reading_) setWall(false); });
    view->addAction("As &Displays", QKeySequence("Ctrl+2"), this, [this] { if (!reading_) setWall(true); });
    showRecent();
}

void MainWindow::showRecent() {
    recent_->clear();
    const QStringList files = QSettings().value("catalogs/recent").toStringList();
    for (const QString& f : files) recent_->addAction(paths::shown(f), this, [this, f] { openOrTell(f); });
    recent_->setEnabled(!files.isEmpty());
}

void MainWindow::choose() {
    const QString folder = catalog_.file.isEmpty() ? QDir::homePath() : QFileInfo(catalog_.file).path();
    const QString file = QFileDialog::getOpenFileName(this, "Open Catalog", folder, "Program catalogs (*.catalog.yaml);;YAML files (*.yaml *.yml)");
    if (!file.isEmpty()) openOrTell(file);
}

void MainWindow::openOrTell(const QString& file) {
    QString error;
    if (open(file, &error)) return;
    QMessageBox box(QMessageBox::Warning, kTitle, QString("%1 could not be opened.").arg(paths::name(file)), QMessageBox::Ok, this);
    box.setInformativeText(paths::shown(file) + "\n" + error);
    box.exec();
}

bool MainWindow::open(const QString& file, QString* error) {
    detail_->commitNote();
    if (!detail_->leave()) return true;   // the user stays with the form: nothing to complain about
    Catalog c;
    if (!Catalog::read(file, &c, error)) return false;
    const bool same = c.file == catalog_.file;
    if (!same) {
        if (reading_) setReading(false);
        filter_ = {};
        selected_.clear();
        launches_.clear();
        unsaved_.reset();
        detail_->setUnsaved({});
    }
    // Nothing may point into the old one while it goes.
    detail_->setCatalog(nullptr);
    model_->show(nullptr, {}, {});
    wallModel_->show(nullptr, {}, {});
    pictures::forget();
    catalog_ = std::move(c);
    detail_->setCatalog(&catalog_);
    filterPanel_->setCatalog(&catalog_);
    title_->setText(catalog_.name + QString::fromUtf8(" · ") + text::count(catalog_.programs.size(), "program", "programs"));
    file_->setText(paths::shown(catalog_.file));
    pages_->setCurrentIndex(1);
    band_->setEnabled(true);
    reload_->setEnabled(true);
    if (reading_ && !catalog_.find(selected_)) setReading(false);
    showPrograms();

    QSettings s;
    QStringList recent = s.value("catalogs/recent").toStringList();
    recent.removeAll(catalog_.file);
    recent.prepend(catalog_.file);
    s.setValue("catalogs/recent", recent.mid(0, 10));
    s.setValue("catalogs/last", catalog_.file);
    // Not now: one of its actions may be what was chosen.
    QTimer::singleShot(0, this, &MainWindow::showRecent);
    return true;
}

void MainWindow::restore() {
    QSettings s;
    restoreGeometry(s.value("window/geometry").toByteArray());
    const QString last = s.value("catalogs/last").toString();
    if (!last.isEmpty()) QTimer::singleShot(0, this, [this, last] { openOrTell(last); });
}

void MainWindow::setFilter(const Filter& f) {
    // For another machine other editions are shown.
    if (f.machine != filter_.machine && !detail_->leave()) return filterPanel_->show(filter_);
    filter_ = f;
    showPrograms();
}

void MainWindow::showPrograms() {
    if (search_->text() != filter_.search) {
        const QSignalBlocker quiet(search_);
        search_->setText(filter_.search);
    }
    filterPanel_->show(filter_);
    const QList<const Program*> found = filter_.apply(catalog_);
    QList<const Program*> displays;
    for (const Program* p : found)
        if (!ProgramModel::displayOf(catalog_, *p, filter_.machine).isEmpty()) displays += p;
    {
        const QSignalBlocker quiet(list_->selectionModel());
        model_->show(&catalog_, found, filter_.machine);
    }
    wallModel_->show(&catalog_, displays, filter_.machine);
    list_->reset();
    listPanel_->setTitle(text::count(found.size(), "program", "programs"));
    wallPanel_->setTitle(text::count(displays.size(), "display", "displays"));
    const qsizetype rest = found.size() - displays.size();
    rest_->setText(text::count(rest, "more program has", "more programs have") +
                   QString(" no picture of the display. The list shows all %1.").arg(found.size()));
    rest_->setVisible(rest > 0);
    list_->setVisible(!found.isEmpty());
    noneBox_->setVisible(found.isEmpty());
    showNone(filter_.category == Filter::kFavorites &&
             std::none_of(catalog_.programs.cbegin(), catalog_.programs.cend(), [](const Program& p) { return p.rating == 5; }));
    // The chosen program stays, also when the filter leaves it out.
    if (!catalog_.find(selected_)) selected_ = found.isEmpty() ? QString() : found.first()->id;
    select(selected_);
}

// `favorites`: the reason is that there are none at all.
void MainWindow::showNone(bool favorites) {
    none_->setText(favorites                  ? "No favorites yet"
                   : filter_.search.isEmpty() ? "No program matches these filters."
                                              : QString::fromUtf8("No program matches “%1” with these filters.").arg(filter_.search));
    noneHint_->setVisible(favorites);
    noneClear_->setText(favorites ? "Show all programs" : "Clear search and filters");
}

void MainWindow::mark(const marks::Change& c) {
    static const char* const names[] = {"Rating", "Launch count", "", "Note"};
    Catalog now;
    QString error;
    if (!marks::save(catalog_.file, c, &now, &error)) {
        unsaved_ = c;
        detail_->setUnsaved(c.what == marks::Change::State ? mark::part(c.part) + " status" : QString(names[c.what]), error);
        return;
    }
    unsaved_.reset();
    detail_->setUnsaved({});
    bool same;   // but for this mark
    {
        Catalog expected = catalog_;
        same = marks::apply(expected, c) && expected == now;
    }
    if (same) {
        marks::apply(catalog_, c);
        return showChanged();
    }
    if (detail_->form()) {   // the rest is read when the form is closed
        marks::apply(catalog_, c);
        return showChanged();
    }
    // Somebody else has changed the file too.
    if (!open(catalog_.file, &error)) detail_->setUnsaved("Catalog", error);
}

// After a mark: the list only moves if other programs pass the filter now.
void MainWindow::showChanged() {
    if (filter_.apply(catalog_) == model_->programs()) {
        filterPanel_->show(filter_);
        list_->viewport()->update();
        detail_->showMarks();
        return;
    }
    const int at = list_->verticalScrollBar()->value();
    showPrograms();
    list_->verticalScrollBar()->setValue(at);
}

// ── Editing ───────────────────────────────────────────────────────────────

static std::optional<QByteArray> contents(const QString& file) {
    QFile f(file);
    if (!f.open(QIODevice::ReadOnly)) return {};
    return f.readAll();
}

void MainWindow::edit(Form::Kind kind) {
    detail_->commitNote();
    if (!detail_->program()) return;
    // The form starts with what the file says now.
    const QString id = detail_->program()->id;
    Catalog now;
    QString error;
    if (!Catalog::read(catalog_.file, &now, &error) || (now != catalog_ && !open(catalog_.file, &error))) {
        QMessageBox box(QMessageBox::Warning, kTitle, "The catalog file can't be edited now.", QMessageBox::Ok, this);
        box.setInformativeText(error);
        box.exec();
        return;
    }
    if (!detail_->program() || detail_->program()->id != id) return;   // it is no longer in the file
    edited_ = contents(catalog_.file).value_or(QByteArray());
    detail_->begin(kind);
}

bool MainWindow::replaceChanged(const QString& what) {
    QMessageBox box(QMessageBox::Warning, kTitle, what + " has changed on the disk.", QMessageBox::NoButton, this);
    box.setTextFormat(Qt::PlainText);
    box.setInformativeText("Somebody has changed it since you began to edit. If you replace it, that change is lost.");
    QPushButton* replace = box.addButton("Replace", QMessageBox::DestructiveRole);
    QPushButton* stay = box.addButton("Keep Editing", QMessageBox::RejectRole);
    box.setDefaultButton(stay);
    box.setEscapeButton(stay);
    box.exec();
    return box.clickedButton() == replace;
}

void MainWindow::save() {
    Form* form = detail_->form();
    if (!form || !form->complete()) return;
    const Form::Result r = form->result();
    // The catalog before the text file, as far as questions go
    const auto now = contents(catalog_.file);
    if (!r.changes.isEmpty() && now && !edits::untouched(edited_, *now, r.changes) && !replaceChanged("The entry in the catalog")) return;
    if (!r.file.isEmpty()) {
        const QString name = paths::name(r.file);
        const auto there = contents(r.file);
        if (!r.fresh && there && *there != r.was && *there != r.data && !replaceChanged(name)) return;
        if (r.fresh && QFileInfo::exists(r.file)) return detail_->setRefused(name, "There is a file with this name already.");
        if (!edits::write(r.file, r.data)) return detail_->setRefused(name, "The file can't be written.");
    }
    QStringList made;   // the next try makes them again
    if (r.fresh) made += r.file;
    const auto undo = [&made] { for (const QString& f : made) QFile::remove(f); };
    for (const auto& [file, data] : r.pictures) {
        if (QDir().mkpath(QFileInfo(file).path()) && edits::write(file, data)) {
            made += file;
            continue;
        }
        undo();
        return detail_->setRefused(paths::name(file), "The file can't be written.");
    }
    Catalog result;
    QString error;
    if (!r.changes.isEmpty() && !edits::save(catalog_.file, r.changes, &result, &error)) {
        undo();
        return detail_->setRefused("Changes", error);
    }
    detail_->end();
    const int at = list_->verticalScrollBar()->value();
    if (!open(catalog_.file, &error)) return detail_->setUnsaved("Catalog", error);
    list_->verticalScrollBar()->setValue(at);
}

void MainWindow::select(QString id) {
    if (id != selected_ && !detail_->leave()) return showSelected();
    detail_->commitNote();
    selected_ = id;
    detail_->show(catalog_.find(id), filter_.machine);
    showSelected();
    list_->viewport()->update();
    setWall(wall_);
}

void MainWindow::showSelected() {
    const QSignalBlocker quiet(list_->selectionModel());
    const int row = model_->rowOf(selected_);
    if (row < 0) list_->selectionModel()->clear();
    else if (list_->currentIndex().row() != row) {
        list_->selectionModel()->setCurrentIndex(model_->index(row), QItemSelectionModel::ClearAndSelect);
        list_->scrollTo(model_->index(row));
    }
    list_->viewport()->update();
}

void MainWindow::setWall(bool on) {
    if (on && !wall_ && !detail_->leave()) on = false;
    wall_ = on;
    asList_->setChecked(!on);
    asWall_->setChecked(on);
    const bool browse = !reading_;
    band_->setVisible(browse);
    statusBar()->setVisible(browse);
    filterPanel_->setVisible(browse);
    listPanel_->setVisible(browse && !on);
    wallPanel_->setVisible(browse && on);
    detail_->setVisible(detail_->program() && (reading_ || !on));
    if (browse && !on && list_->currentIndex().isValid())
        QTimer::singleShot(0, list_, [this] { list_->scrollTo(list_->currentIndex()); });
}

void MainWindow::showEmulator() {
    const bool runs = emulator_->running();
    dot_->setOn(runs);
    state_->setText(runs ? "Calc-U-1600 is running" : "Calc-U-1600 is not running");
    detail_->setEmulator(emulator_->installed(), runs);
}

void MainWindow::launch() {
    detail_->commitNote();
    const Launch l = detail_->launch();
    if (!l.possible()) return;
    QString file = l.file;
    if (file.isEmpty()) {
        const QDir folder(QStandardPaths::writableLocation(QStandardPaths::CacheLocation) + "/presets");
        file = folder.filePath(l.name);
        folder.mkpath(".");
        for (const auto& [name, data] : l.files + QList<QPair<QString, QByteArray>>{{l.name, l.text}}) {
            QSaveFile f(folder.filePath(name));
            if (f.open(QIODevice::WriteOnly) && f.write(data) == data.size() && f.commit()) continue;
            detail_->setProblem("The preset could not be written: " + f.errorString());
            return;
        }
    }
    if (!reading_) setReading(true);
    detail_->setProblem({});
    launches_[file] = detail_->change(marks::Change::Launch);
    emulator_->open(file);
}

void MainWindow::setReading(bool on) {
    if (reading_ == on) return;
    reading_ = on;
    const bool whole = isFullScreen();   // there it stays as large as it is
    if (on) browsing_ = whole ? QByteArray() : saveGeometry();
    detail_->setReader(on);
    setWall(on ? wall_ : false);
    setWindowTitle(on ? detail_->program()->name : kTitle);
    centralWidget()->setFocus();   // not the stars, where a digit would rate
    if (on) detail_->takeFocus();
    else list_->setFocus();
    if (on) {
        setMinimumSize(kSmallestReader);
        if (whole) return;
        const QRect room = screen()->availableGeometry();
        const int titleBar = frameGeometry().height() - height();
        const int high = qMin(height(), room.height() - titleBar);
        if (isMaximized()) showNormal();
        const int above = qBound(room.top(), frameGeometry().top(), room.bottom() + 1 - high - titleBar);
        resize(kReaderWidth, high);
        move(room.right() + 1 - kReaderWidth - 12, above);
    } else {
        setMinimumSize(kSmallest);
        if (!browsing_.isEmpty()) restoreGeometry(browsing_);
        browsing_.clear();
    }
}

void MainWindow::changeEvent(QEvent* e) {
    QMainWindow::changeEvent(e);
    // Light or dark: pictures and instructions carry their colours.
    if (e->type() == QEvent::PaletteChange && detail_ && detail_->program()) {
        pictures::forget();
        QTimer::singleShot(0, detail_, &DetailPanel::refresh);
    }
}

void MainWindow::closeEvent(QCloseEvent* e) {
    if (!detail_->leave()) return e->ignore();
    detail_->commitNote();
    QSettings().setValue("window/geometry", browsing_.isEmpty() ? saveGeometry() : browsing_);
    QMainWindow::closeEvent(e);
}
