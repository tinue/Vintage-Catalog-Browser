#include "MainWindow.hpp"

#include <QActionGroup>
#include <QApplication>
#include <QCloseEvent>
#include <QDesktopServices>
#include <QFile>
#include <QDir>
#include <QFileDialog>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QItemSelectionModel>
#include <QKeyEvent>
#include <QLineEdit>
#include <QMenuBar>
#include <QMessageBox>
#include <QScreen>
#include <QScrollBar>
#include <QStackedWidget>
#include <QStandardPaths>
#include <QStatusBar>
#include <QTimer>

#include "AboutDialog.hpp"
#include "DetailPanel.hpp"
#include "Emulator.hpp"
#include "FilterPanel.hpp"
#include "Links.hpp"
#include "Paths.hpp"
#include "Pictures.hpp"
#include "ProgramList.hpp"
#include "Text.hpp"
#include "TextFile.hpp"
#include "Theme.hpp"

static constexpr QSize kSmallest{1020, 640}, kSmallestReader{400, 480};

MainWindow::MainWindow(Emulator* emulator, const QString& settings, QWidget* parent)
    : QMainWindow(parent), emulator_(emulator), settings_(settings) {
    emulator_->setParent(this);
    setWindowTitle(text::kTitle);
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

    detail_ = new DetailPanel(settings_);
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
    connect(detail_, &DetailPanel::buttonsChanged, this, &MainWindow::showActions);
    connect(detail_, &DetailPanel::buttonsChanged, this, &MainWindow::showState);
    connect(detail_, &DetailPanel::marked, this, &MainWindow::mark);
    connect(detail_, &DetailPanel::retried, this, [this] { if (unsaved_) mark(marks::Change(*unsaved_)); });
    connect(emulator_, &Emulator::opened, this, [this](const QString& preset) {
        const auto it = launches_.constFind(preset);
        if (it == launches_.cend()) return;
        if (!settings_.countLaunch(it->catalog, it->program, it->variant))
            detail_->setProblem("The launch was not counted: " + paths::shown(settings_.path()) + " can't be written.");
        showChanged();
    });
    connect(emulator_, &Emulator::changed, this, &MainWindow::showEmulators);
    connect(emulator_, &Emulator::failed, detail_, [this](Product p, const QString& why) { detail_->setProblem(nameOf(p) + " could not be started: " + why); });

    setMinimumSize(kSmallest);
    resize(1360, 880);
    band_->setEnabled(false);
    setWall(false);
    showEmulators();
}

void MainWindow::buildMenu() {
    // Without NoRole, macOS moves items that are called About or Setup into the application's menu.
    const auto add = [this](QMenu* menu, const QString& text, const QKeySequence& key, auto slot) {
        QAction* a = menu->addAction(text, key, this, slot);
        a->setMenuRole(QAction::NoRole);
        return a;
    };
    const auto press = [&](QMenu* menu, const QString& text, const QKeySequence& key, QPushButton* b) {
        QAction* a = add(menu, text, key, [b] { b->click(); });
        pressed_.append({a, b});
        return a;
    };
    const auto web = [&](QMenu* menu, const QString& text, const char* url) {
        return add(menu, text, {}, [url] { QDesktopServices::openUrl(QUrl(url)); });
    };

    QMenu* file = menuBar()->addMenu("&File");
    add(file, "&Open Catalog…", QKeySequence::Open, &MainWindow::choose);
    recent_ = file->addMenu("Open &Recent");
    reload_ = add(file, "Re&load", QKeySequence("Ctrl+R"), [this] { openOrTell(open_.catalog.file); });
    folder_ = add(file, "Open Catalog &Folder", {}, [this] {
        QDesktopServices::openUrl(QUrl::fromLocalFile(QFileInfo(open_.catalog.file).path()));
    });
    file->addSeparator();
    save_ = add(file, "&Save", QKeySequence::Save, &MainWindow::save);
    save_->setEnabled(false);
    file->addSeparator();
    file->addAction("&Quit", QKeySequence::Quit, qApp, &QApplication::closeAllWindows)->setMenuRole(QAction::QuitRole);

    // These go as keys to where the user is: each text, and the form that takes a screenshot, knows what they mean there.
    QMenu* edit = menuBar()->addMenu("&Edit");
    const auto key = [&](const QString& text, QKeySequence::StandardKey k) {
        QAction* a = edit->addAction(text, k);
        connect(a, &QAction::triggered, this, [a, k] {
            QWidget* to = QApplication::focusWidget();
            const QKeySequence keys(k);
            if (!to || keys.isEmpty()) return;
            QKeyEvent e(QEvent::KeyPress, keys[0].key(), keys[0].keyboardModifiers());
            a->setEnabled(false);   // else Qt finds this shortcut again, without end
            QApplication::sendEvent(to, &e);
            a->setEnabled(true);
        });
    };
    key("&Undo", QKeySequence::Undo);
    key("&Redo", QKeySequence::Redo);
    edit->addSeparator();
    key("Cu&t", QKeySequence::Cut);
    key("&Copy", QKeySequence::Copy);
    key("&Paste", QKeySequence::Paste);
    key("Select &All", QKeySequence::SelectAll);
    edit->addSeparator();
    find_ = add(edit, "&Find", QKeySequence::Find, [this] {
        search_->setFocus();
        search_->selectAll();
    });
    clear_ = add(edit, "Clear &Search and Filters", {}, [this] { setFilter({}); });

    QMenu* view = menuBar()->addMenu("&View");
    const auto choice = [this](const QList<QAction*>& of) {
        auto* group = new QActionGroup(this);
        for (QAction* a : of) {
            a->setCheckable(true);
            group->addAction(a);
        }
    };
    viewList_ = add(view, "As &List", QKeySequence("Ctrl+1"), [this] { setWall(false); });
    viewWall_ = add(view, "As &Displays", QKeySequence("Ctrl+2"), [this] { setWall(true); });
    choice({viewList_, viewWall_});
    view->addSeparator();
    QList<QAction*> tabs;
    for (int i = 0; i < DetailPanel::kTabs; ++i) {
        QPushButton* b = detail_->tabButton(DetailPanel::Tab(i));
        tabs += press(view, b->text(), {}, b);
    }
    choice(tabs);

    QMenu* program = menuBar()->addMenu("&Program");
    press(program, "&Launch", QKeySequence("Ctrl+Return"), detail_->launchButton());
    press(program, "&Back to Catalog", {}, detail_->backButton());
    program->addSeparator();
    press(program, "&Edit This Tab", QKeySequence("Ctrl+E"), detail_->editButton());
    press(program, "&Cancel Editing", {}, detail_->cancelButton());
    program->addSeparator();
    rating_ = program->addMenu("&Rating");
    for (int n = 0; n <= 5; ++n)
        add(rating_, n ? QString(n, QChar(0x2605)) : "Not Rated", {}, [this, n] {
            auto c = detail_->change(marks::Change::Rating);
            c.stars = n;
            mark(c);
        });
    choice(rating_->actions());
    connect(rating_, &QMenu::aboutToShow, this, [this] {
        if (const Program* p = detail_->program()) rating_->actions().at(p->rating)->setChecked(true);
    });

#ifdef Q_OS_MACOS
    QMenu* window = menuBar()->addMenu("&Window");
    add(window, "&Minimize", QKeySequence("Ctrl+M"), [this] { showMinimized(); });
    add(window, "&Zoom", {}, [this] { isMaximized() ? showNormal() : showMaximized(); });
#endif

    QMenu* help = menuBar()->addMenu("&Help");
    web(help, "Vintage Catalog Browser &Help", links::kHelp)->setShortcut(QKeySequence::HelpContents);
    web(help, "Catalog &Format", links::kFormat);
    web(help, "&Report a Problem", links::kIssues);
    help->addSeparator();
    add(help, "&About Vintage Catalog Browser", {}, [this] { AboutDialog(this).exec(); })->setMenuRole(QAction::AboutRole);
    add(help, "About &Qt", {}, [] { QApplication::aboutQt(); })->setMenuRole(QAction::AboutQtRole);
    showRecent();
}

void MainWindow::showActions() {
    const bool open = !open_.catalog.file.isEmpty(), browse = open && !reading_;
    reload_->setEnabled(open);
    folder_->setEnabled(open);
    find_->setEnabled(browse);
    clear_->setEnabled(browse && filter_ != Filter{});
    viewList_->setEnabled(browse);
    viewWall_->setEnabled(browse);
    (wall_ ? viewWall_ : viewList_)->setChecked(true);
    const bool shown = detail_->program() && !detail_->isHidden();
    for (const auto& [action, button] : std::as_const(pressed_)) {
        action->setEnabled(shown && button->isVisibleTo(detail_) && button->isEnabled());
        if (action->isCheckable()) action->setChecked(button->isChecked());
    }
    rating_->setEnabled(shown);
}

void MainWindow::showRecent() {
    recent_->clear();
    const QStringList files = settings_.recent();
    for (const QString& f : files) recent_->addAction(paths::shown(f), this, [this, f] { openOrTell(f); });
    recent_->setEnabled(!files.isEmpty());
    if (files.isEmpty()) return;
    recent_->addSeparator();
    recent_->addAction("&Clear Menu", this, [this] {
        settings_.forgetRecent();
        QTimer::singleShot(0, this, &MainWindow::showRecent);   // not while its own action runs
    });
}

void MainWindow::choose() {
    const QString folder = open_.catalog.file.isEmpty() ? QDir::homePath() : QFileInfo(open_.catalog.file).path();
    const QString file = QFileDialog::getOpenFileName(this, "Open Catalog", folder, "Program catalogs (*.catalog.yaml);;YAML files (*.yaml *.yml)");
    if (!file.isEmpty()) openOrTell(file);
}

void MainWindow::openOrTell(const QString& file) {
    QString error;
    if (open(file, &error)) return;
    warn(QString("%1 could not be opened.").arg(paths::name(file)), paths::shown(file) + "\n" + error);
}

void MainWindow::warn(const QString& what, const QString& why) {
    QMessageBox box(QMessageBox::Warning, text::kTitle, what, QMessageBox::Ok, this);
    box.setInformativeText(why);
    box.exec();
}

bool MainWindow::open(const QString& file, QString* error) {
    detail_->commitNote();
    if (!detail_->leave()) return true;   // the user stays with the form: nothing to complain about
    CatalogFile f;
    if (!CatalogFile::read(file, &f, error)) return false;
    take(std::move(f));
    return true;
}

void MainWindow::take(CatalogFile f) {
    const bool same = f.catalog.file == open_.catalog.file;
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
    open_ = std::move(f);
    detail_->setCatalog(&open_.catalog);
    filterPanel_->setCatalog(&open_.catalog);
    title_->setText(open_.catalog.name + QString::fromUtf8(" · ") + text::count(open_.catalog.programs.size(), "program", "programs"));
    file_->setText(paths::shown(open_.catalog.file));
    pages_->setCurrentIndex(1);
    band_->setEnabled(true);
    if (reading_ && !open_.catalog.find(selected_)) setReading(false);
    showPrograms();

    settings_.opened(open_.catalog.file);
    // Not now: one of its actions may be what was chosen.
    QTimer::singleShot(0, this, &MainWindow::showRecent);
}

void MainWindow::restore() {
    restoreGeometry(settings_.geometry());
    const QString last = settings_.last();
    if (!last.isEmpty()) QTimer::singleShot(0, this, [this, last] { openOrTell(last); });
}

void MainWindow::setFilter(const Filter& f) {
    // For another machine other editions are shown.
    if (f.machine != filter_.machine && !detail_->leave()) return filterPanel_->show(filter_, settings_.launched(open_.catalog.id));
    filter_ = f;
    showPrograms();
}

void MainWindow::showPrograms() {
    if (search_->text() != filter_.search) {
        const QSignalBlocker quiet(search_);
        search_->setText(filter_.search);
    }
    filterPanel_->show(filter_, settings_.launched(open_.catalog.id));
    const QList<const Program*> found = filter_.apply(open_.catalog, settings_.launched(open_.catalog.id));
    QList<const Program*> displays;
    for (const Program* p : found)
        if (!ProgramModel::displayOf(open_.catalog, *p, filter_.machine).isEmpty()) displays += p;
    {
        const QSignalBlocker quiet(list_->selectionModel());
        model_->show(&open_.catalog, found, filter_.machine);
    }
    wallModel_->show(&open_.catalog, displays, filter_.machine);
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
             std::none_of(open_.catalog.programs.cbegin(), open_.catalog.programs.cend(), [](const Program& p) { return p.favorite(); }));
    // The chosen program stays, also when the filter leaves it out.
    if (!open_.catalog.find(selected_)) selected_ = found.isEmpty() ? QString() : found.first()->id;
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
    static const char* const names[] = {"Rating", "", "Note"};
    CatalogFile now;
    QString error;
    if (!open_.save(marks::changes(c), &now, &error)) {
        unsaved_ = c;
        detail_->setUnsaved(c.what == marks::Change::State ? mark::part(c.part) + " status" : QString(names[c.what]), error);
        return;
    }
    unsaved_.reset();
    detail_->setUnsaved({});
    bool same;   // but for this mark
    {
        Catalog expected = open_.catalog;
        same = marks::apply(expected, c) && expected == now.catalog;
    }
    if (same || detail_->form()) {   // the rest is read when the form is closed
        marks::apply(open_.catalog, c);
        if (same) open_.text = now.text;   // else the form still has to ask about what the others did
        return showChanged();
    }
    // Somebody else has changed the file too.
    if (!open(open_.catalog.file, &error)) detail_->setUnsaved("Catalog", error);
}

// After a mark: the list only moves if other programs pass the filter now.
void MainWindow::showChanged() {
    if (filter_.apply(open_.catalog, settings_.launched(open_.catalog.id)) == model_->programs()) {
        filterPanel_->show(filter_, settings_.launched(open_.catalog.id));
        list_->viewport()->update();
        detail_->showMarks();
        return;
    }
    const int at = list_->verticalScrollBar()->value();
    showPrograms();
    list_->verticalScrollBar()->setValue(at);
}

// ── Editing ───────────────────────────────────────────────────────────────

void MainWindow::edit(Form::Kind kind) {
    detail_->commitNote();
    if (!detail_->program()) return;
    // The form starts with what the file says now.
    const QString id = detail_->program()->id;
    CatalogFile now;
    QString error;
    if (!CatalogFile::read(open_.catalog.file, &now, &error)) return warn("The catalog file can't be edited now.", error);
    if (now.catalog == open_.catalog) open_.text = now.text;   // only its layout can be another one
    else take(std::move(now));
    if (!detail_->program() || detail_->program()->id != id) return;   // it is no longer in the file
    detail_->begin(kind);
}

bool MainWindow::replaceChanged(const QString& what) {
    QMessageBox box(QMessageBox::Warning, text::kTitle, what + " has changed on the disk.", QMessageBox::NoButton, this);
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
    if (!r.changes.isEmpty() && open_.touched(r.changes) && !replaceChanged("The entry in the catalog")) return;
    if (!r.file.isEmpty()) {
        const QString name = paths::name(r.file);
        const auto there = files::read(r.file);
        if (!r.fresh && there && *there != r.was && *there != r.data && !replaceChanged(name)) return;
        if (r.fresh && QFileInfo::exists(r.file)) return detail_->setRefused(name, "There is a file with this name already.");
        if (!files::write(r.file, r.data)) return detail_->setRefused(name, "The file can't be written.");
    }
    QStringList made;   // the next try makes them again
    if (r.fresh) made += r.file;
    const auto undo = [&made] { for (const QString& f : made) QFile::remove(f); };
    for (const auto& [file, data] : r.pictures) {
        if (QDir().mkpath(QFileInfo(file).path()) && files::write(file, data)) {
            made += file;
            continue;
        }
        undo();
        return detail_->setRefused(paths::name(file), "The file can't be written.");
    }
    CatalogFile result;
    QString error;
    if (!r.changes.isEmpty() && !open_.save(r.changes, &result, &error)) {
        undo();
        return detail_->setRefused("Changes", error);
    }
    detail_->end();
    const int at = list_->verticalScrollBar()->value();
    if (!r.changes.isEmpty()) take(std::move(result));
    else if (!open(open_.catalog.file, &error)) return detail_->setUnsaved("Catalog", error);
    list_->verticalScrollBar()->setValue(at);
}

void MainWindow::select(QString id) {
    if (id != selected_ && !detail_->leave()) return showSelected();
    detail_->commitNote();
    selected_ = id;
    detail_->show(open_.catalog.find(id), filter_.machine);
    showSelected();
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
    showActions();
}

void MainWindow::showEmulators() {
    QHash<Product, DetailPanel::Running> all;
    for (const Product p : kProducts) all[p] = {emulator_->installed(p), emulator_->running(p)};
    detail_->setEmulators(all);
    showState();
}

void MainWindow::showState() {
    const Product p = detail_->launch().product;
    const bool runs = emulator_->running(p);
    dot_->setOn(runs);
    state_->setText(nameOf(p) + (runs ? " is running" : " is not running"));
}

void MainWindow::launch() {
    detail_->commitNote();
    const Launch l = detail_->launch();
    if (!l.possible()) return;
    QString file, error;
    if (!preset::write(l, QStandardPaths::writableLocation(QStandardPaths::CacheLocation) + "/presets", &file, &error))
        return detail_->setProblem("The preset could not be written: " + error);
    if (!reading_) setReading(true);
    detail_->setProblem({});
    launches_[file] = {open_.catalog.id, detail_->program()->id, detail_->variant().id};
    emulator_->open(l.product, file);
}

void MainWindow::setReading(bool on) {
    if (reading_ == on) return;
    reading_ = on;
    const bool whole = isFullScreen();   // there it stays as large as it is
    if (on) browsing_ = whole ? QByteArray() : saveGeometry();
    detail_->setReader(on);
    setWall(on ? wall_ : false);
    setWindowTitle(on ? detail_->program()->name : text::kTitle);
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
    // Light or dark: the instructions carry their colours.
    if (e->type() == QEvent::PaletteChange && detail_ && detail_->program()) QTimer::singleShot(0, detail_, &DetailPanel::refresh);
}

void MainWindow::closeEvent(QCloseEvent* e) {
    if (!detail_->leave()) return e->ignore();
    detail_->commitNote();
    settings_.setGeometry(browsing_.isEmpty() ? saveGeometry() : browsing_);
    QMainWindow::closeEvent(e);
}
