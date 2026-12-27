#include "DetailPanel.hpp"

#include <QComboBox>
#include <QFile>
#include <QFileInfo>
#include <QGridLayout>
#include <QLineEdit>
#include <QMessageBox>
#include <QTimer>
#include <utility>
#include <QScrollArea>
#include <QScrollBar>
#include <QStackedWidget>
#include <QMimeData>
#include <QTextBrowser>
#include <QTextDocument>
#include <QTextDocumentFragment>
#include <QTextFrame>
#include <QUrl>

#include "ManualView.hpp"
#include "Markdown.hpp"
#include "Paths.hpp"
#include "SourceView.hpp"
#include "Text.hpp"
#include "TextFile.hpp"
#include "Theme.hpp"

static constexpr int kTextWidth = 560;

namespace {

class Instructions : public QTextBrowser {
protected:
    // Qt's own puts a line end before the text of a list, and offers it as HTML too.
    QMimeData* createMimeDataFromSelection() const override {
        auto* m = new QMimeData;
        m->setText(text::copied(textCursor().selection().toPlainText()));
        return m;
    }
};

// Rows that scroll, on the ground of the panel.
QScrollArea* rowsArea(QVBoxLayout*& rows) {
    auto* area = new QScrollArea;
    area->setObjectName("about");
    area->setWidgetResizable(true);
    area->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    auto* inside = new QWidget;
    inside->setObjectName("inside");
    inside->setAttribute(Qt::WA_StyledBackground);
    rows = new QVBoxLayout(inside);
    rows->setContentsMargins(0, 12, 10, 12);
    rows->setSpacing(12);
    area->setWidget(inside);
    return area;
}

// Names and what they are, below each other.
class Facts : public QWidget {
public:
    Facts() : grid_(new QGridLayout(this)) {
        grid_->setContentsMargins(0, 0, 0, 0);
        grid_->setHorizontalSpacing(12);
        grid_->setVerticalSpacing(5);
        grid_->setColumnMinimumWidth(0, 96);
        grid_->setColumnStretch(1, 1);
    }
    void add(const QString& key, const QString& value, Qt::TextFormat format = Qt::PlainText) {
        if (value.isEmpty()) return;
        const int row = grid_->rowCount();
        QLabel* text = label("", theme::body(13), value);
        text->setTextFormat(format);
        text->setTextInteractionFlags(Qt::TextBrowserInteraction);
        text->setOpenExternalLinks(true);
        grid_->addWidget(label("small", theme::body(13), key), row, 0, Qt::AlignTop);
        grid_->addWidget(text, row, 1);
    }

private:
    QGridLayout* grid_;
};

QString inWords(const Hardware& h) {
    QStringList s = h.phrases() + QStringList{h.other};
    s.removeAll(QString());
    return s.join("; ");
}

QString testedInWords(const Variant& v) {
    return v.tested.isEmpty() ? QString("Not yet started with these steps") : "Started with these steps on the " + v.tested.join(" and the ");
}

}  // namespace

DetailPanel::DetailPanel(QWidget* parent) : Panel({}, parent) {
    setAccessibleName("Program");
    auto* v = new QVBoxLayout(this);
    v->setContentsMargins(12, 20, 12, 12);
    v->setSpacing(0);

    auto* top = new QHBoxLayout;
    auto* names = new QVBoxLayout;
    names->setSpacing(2);
    name_ = label("name", theme::body(23, QFont::Bold));
    tagline_ = label("tagline", theme::body(14));
    names->addWidget(name_);
    names->addWidget(tagline_);
    back_ = button("Back to catalog");
    top->addLayout(names, 1);
    stars_ = new Stars;
    auto* right = new QVBoxLayout;
    right->setSpacing(3);
    right->addWidget(back_, 0, Qt::AlignRight);
    right->addWidget(stars_, 0, Qt::AlignRight);
    auto* edits = new QHBoxLayout;
    edits->setSpacing(6);
    edits->addStretch();
    edit_ = button("Edit");
    cancel_ = button("Cancel");
    save_ = button("Save", "save");
    for (QPushButton* b : {edit_, cancel_, save_}) edits->addWidget(b);
    right->addLayout(edits);
    right->addStretch();
    top->addSpacing(12);
    top->addLayout(right);
    v->addLayout(top);
    warning_ = label("warning", theme::body(13));
    v->addSpacing(8);
    v->addWidget(warning_);

    auto* tabs = new QHBoxLayout;
    tabs->setSpacing(0);
    const char* const titles[] = {"About", "Instructions", "Source", "Preset", "Manual", "Setup", "Raw YAML"};
    for (int i = 0; i < kTabs; ++i) {
        tabs_[i] = button(titles[i], "tab");
        tabs_[i]->setAutoExclusive(true);
        tabs->addWidget(tabs_[i]);
        connect(tabs_[i], &QPushButton::clicked, this, [this, i] {
            if (leave()) setTab(Tab(i));
            else tabs_[tab_]->setChecked(true);
        });
    }
    tabs->addStretch();
    v->addLayout(tabs);
    v->addWidget(rule());

    pages_ = new QStackedWidget;
    about_ = rowsArea(aboutRows_);
    setup_ = rowsArea(setupRows_);
    text_ = new class Instructions;
    text_->setObjectName("text");
    text_->setAccessibleName("Instructions");
    text_->setOpenExternalLinks(true);
    text_->document()->setDocumentMargin(0);
    source_ = new SourceView;
    manual_ = new ManualView;
    auto* help = new QWidget;
    auto* helpRows = new QVBoxLayout(help);
    helpRows->setContentsMargins(0, 12, 0, 12);
    helpBar_ = new QWidget;
    auto* bar = new QHBoxLayout(helpBar_);
    bar->setContentsMargins(0, 0, 0, 6);
    bar->setSpacing(10);
    helpFile_ = label("", theme::mono(13, QFont::DemiBold));
    auto* relink = button("Change link…");
    bar->addWidget(helpFile_);
    bar->addWidget(relink);
    bar->addStretch();
    noHelp_ = new QWidget;
    noHelpRows_ = new QVBoxLayout(noHelp_);
    noHelpRows_->setContentsMargins(0, 0, 0, 0);
    helpRows->addWidget(helpBar_);
    helpRows->addWidget(text_, 1);
    helpRows->addWidget(noHelp_, 1);
    auto* manual = new QWidget;
    auto* manualRows = new QVBoxLayout(manual);
    manualRows->setContentsMargins(0, 0, 0, 0);
    noManual_ = emptyState("No manual yet", {"A manual is a file on your disk or a web address."}, {{"Add a manual", [this] { emit editWanted(Form::Manual); }}});
    manualRows->addWidget(manual_, 1);
    manualRows->addWidget(noManual_, 1);
    auto* presets = new QWidget;
    auto* presetRows = new QVBoxLayout(presets);
    presetRows->setContentsMargins(0, 0, 0, 0);
    preset_ = new SourceView;
    noPreset_ = emptyState("No preset of its own", {"Launch makes one from the steps in Setup."}, {{"Add a preset in Setup", [this] {
        setTab(Setup);
        emit editWanted(Form::Setup);
    }}});
    presetRows->addWidget(preset_, 1);
    presetRows->addWidget(noPreset_, 1);
    connect(preset_, &SourceView::opened, this, &DetailPanel::showButtons);
    raw_ = new SourceView;
    for (QWidget* w : std::initializer_list<QWidget*>{about_, help, source_, presets, manual, setup_, raw_}) pages_->addWidget(w);
    connect(relink, &QPushButton::clicked, this, [this] { emit editWanted(Form::InstructionsLink); });
    connect(source_, &SourceView::linkWanted, this, [this] { emit editWanted(Form::SourceLink); });
    connect(source_, &SourceView::opened, this, &DetailPanel::showButtons);
    v->addWidget(pages_, 1);

    alert_ = new QWidget;
    auto* alertBox = new QVBoxLayout(alert_);
    alertBox->setContentsMargins(0, 0, 0, 10);
    auto* frame = new QFrame;
    frame->setObjectName("alert");
    alertBox->addWidget(frame);
    auto* alertRow = new QHBoxLayout(frame);
    alertRow->setContentsMargins(10, 6, 10, 6);
    unsaved_ = label("", theme::body(13));
    auto* again = button("Try again");
    alertRow->addWidget(unsaved_, 1);
    alertRow->addWidget(again);
    alert_->hide();
    v->addWidget(alert_);
    v->addWidget(rule());
    v->addSpacing(12);
    line_ = label("lcd", theme::mono(13));
    line_->setAccessibleName("How it is loaded");
    line_->setTextInteractionFlags(Qt::TextSelectableByMouse);
    v->addWidget(line_);
    foot_ = new QWidget;   // what a form has no use for
    v->addWidget(foot_);
    v = new QVBoxLayout(foot_);
    v->setContentsMargins(0, 0, 0, 0);
    v->setSpacing(0);
    notes_ = new QWidget;
    noteRows_ = new QGridLayout(notes_);
    noteRows_->setContentsMargins(0, 0, 0, 0);
    noteRows_->setHorizontalSpacing(6);
    noteRows_->setVerticalSpacing(1);
    noteRows_->setColumnStretch(1, 1);
    v->addSpacing(8);
    v->addWidget(notes_);
    v->addSpacing(8);

    auto* bottom = new QHBoxLayout;
    bottom->setSpacing(10);
    const auto field = [&](const QString& title, QComboBox*& box) {
        auto* w = new QWidget;
        auto* f = new QVBoxLayout(w);
        f->setContentsMargins(0, 0, 0, 0);
        f->setSpacing(3);
        f->addWidget(fieldName(title));
        box = new QComboBox;
        box->setAccessibleName(title);
        box->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
        box->setMinimumContentsLength(6);
        box->setMinimumWidth(84);   // the smallest reader has two of them
        f->addWidget(box);
        return w;
    };
    editionBox_ = field("Edition", edition_);
    bottom->addWidget(editionBox_, 3, Qt::AlignBottom);
    bottom->addWidget(field("Run on", runOn_), 3, Qt::AlignBottom);
    go_ = button("Launch", "primary");
    go_->setMinimumWidth(QFontMetrics(go_->font()).horizontalAdvance("START AGAIN") + 48);   // also beside two boxes
    bottom->addWidget(go_, 4, Qt::AlignBottom);
    v->addLayout(bottom);
    hint_ = label("small", theme::body(12));
    v->addSpacing(8);
    v->addWidget(hint_);
    v->addSpacing(10);
    parts_ = new PartsRow;
    v->addWidget(parts_);
    auto* last = new QHBoxLayout;
    last->setSpacing(10);
    note_ = new QLineEdit;
    note_->setAccessibleName("Note");
    note_->setTextMargins(4, 0, 0, 0);
    note_->setMinimumHeight(26);
    count_ = label("small", theme::body(12));
    count_->setWordWrap(false);
    last->addWidget(note_, 1);
    last->addWidget(count_);
    v->addSpacing(6);
    v->addLayout(last);

    for (QLabel* l : {name_, tagline_, warning_, hint_}) l->setTextInteractionFlags(Qt::TextSelectableByMouse);
    connect(back_, &QPushButton::clicked, this, &DetailPanel::back);
    connect(go_, &QPushButton::clicked, this, &DetailPanel::launched);
    connect(again, &QPushButton::clicked, this, [this] { emit refused_ ? saveWanted() : retried(); });
    connect(edit_, &QPushButton::clicked, this, [this] {
        static constexpr Form::Kind kinds[] = {Form::About, Form::Instructions, Form::Source, Form::Preset, Form::Manual, Form::Setup};
        emit editWanted(kinds[tab_]);
    });
    connect(cancel_, &QPushButton::clicked, this, &DetailPanel::end);
    connect(save_, &QPushButton::clicked, this, &DetailPanel::saveWanted);
    connect(stars_, &Stars::rated, this, [this](int n) {
        auto c = change(marks::Change::Rating);
        c.stars = n;
        emit marked(c);
    });
    connect(parts_, &PartsRow::changed, this, [this](Work::Part p, Work::State s) {
        auto c = change(marks::Change::State);
        c.part = p;
        c.state = s;
        emit marked(c);
    });
    connect(note_, &QLineEdit::editingFinished, this, &DetailPanel::commitNote);
    connect(edition_, &QComboBox::activated, this, [this] {
        commitNote();
        variant_ = edition_->currentData().toInt();
        showVariant();
    });
    connect(runOn_, &QComboBox::activated, this, [this] {
        problem_.clear();
        showLaunch();
    });
    setReader(false);
}

void DetailPanel::resizeEvent(QResizeEvent* e) {
    Panel::resizeEvent(e);
    const bool tight = width() < kTightTabs;
    for (QPushButton* t : tabs_) {
        if (t->property("tight").toBool() == tight) continue;
        theme::set(t, "tight", tight);
        const QString name = t->text();   // a button keeps its size until its text changes
        t->setText({});
        t->setText(name);
    }
}

QString DetailPanel::machine() const { return runOn_->currentText(); }

void DetailPanel::show(const Program* p, const QString& machine) {
    if (p && p == program_ && machine == filterMachine_) {   // only the list around it has changed
        setVisible(true);
        return showMarks();
    }
    program_ = p;
    filterMachine_ = machine;
    setVisible(p);
    if (!p) return;
    const QList<int> offered = p->variantsFor(machine);
    const bool other = p->id != id_;
    id_ = p->id;
    int same = -1;
    for (int i : offered)
        if (!other && p->variants[i].id == editionId_) same = i;
    variant_ = same >= 0 ? same : offered.first();
    edition_->clear();
    for (int i : offered) edition_->addItem(p->variants[i].name, i);
    editionBox_->setVisible(offered.size() > 1);
    // A look through the listings goes on; everything else starts with About.
    const QList<SourceFile> files = sources();
    if (other && (tab_ != Source || std::none_of(files.begin(), files.end(), [](const SourceFile& f) { return f.text; }))) tab_ = About;
    showVariant();
}

QList<SourceFile> DetailPanel::sources() const {
    QList<SourceFile> all;
    const auto& load = variant().load;
    for (int i = 0; i < load.size(); ++i) {
        const Step& s = load[i];
        if (s.kind != Step::Basic && s.kind != Step::Assembly && s.kind != Step::MachineCode) continue;
        QFile f(catalog_->path(s.text));
        const bool text = s.kind == Step::Assembly ||
                          (s.kind == Step::Basic && (!f.open(QIODevice::ReadOnly) || Listing::is(f.readAll())));   // a missing one says so
        all.append({i, s.kind, f.fileName(), text, {}});
    }
    if (const QStringList typed = variant().typedProgram(); !typed.isEmpty()) all.append({0, Step::Type, {}, true, typed});
    return all;
}

QString DetailPanel::instructionsFile() const { return variant().instructions.isEmpty() ? program_->instructions : variant().instructions; }

void DetailPanel::showVariant() {
    const Program& p = *program_;
    const Variant& v = variant();
    problem_.clear();
    name_->setText(p.name);
    tagline_->setText(p.tagline);
    warning_->setText("<b>Known problem:</b> " + v.knownProblem.toHtmlEscaped());
    warning_->setVisible(!v.knownProblem.isEmpty());
    edition_->setCurrentIndex(edition_->findData(variant_));
    const QString before = runOn_->currentText();
    runOn_->clear();
    runOn_->addItems(v.needs.machines);
    runOn_->setCurrentIndex(qMax(0, v.needs.machines.indexOf(v.runsOn(before) && filterMachine_.isEmpty() ? before : filterMachine_)));
    runOn_->setEnabled(v.needs.machines.size() > 1);

    const QList<SourceFile> files = sources();
    const bool text = std::any_of(files.begin(), files.end(), [](const SourceFile& f) { return f.text; });
    const QList<Document> papers = p.papers(v);
    // In the catalog something can be added to an empty one.
    const auto tab = [&](Tab t, bool on, const QString& why) {
        tabs_[t]->setEnabled(on || !reader_);
        tabs_[t]->setToolTip(on || !reader_ ? QString() : why);
        theme::set(tabs_[t], "weak", !on && !reader_);
    };
    tab(Instructions, !p.instructionsOf(v).isEmpty() || (reader_ && papers.isEmpty()), "The catalog has no instructions for this program");
    tab(Source, text, "There is no text to read");
    tab(Preset, !v.presets.isEmpty(), "This program has no preset of its own");
    tab(Manual, !papers.isEmpty(), "This program has no manual");
    tabs_[Manual]->setText(papers.size() > 1 ? QString("Manual (%1)").arg(papers.size()) : "Manual");

    fillAbout();
    fillInstructions();
    fillSetup();
    const auto shown = source_->current(), shownPreset = preset_->current();
    const bool samePlace = shownSource_ == p.id + '/' + v.id, again = shown && samePlace;
    shownSource_ = p.id + '/' + v.id;
    editionId_ = v.id;
    source_->show(files, !reader_, again ? shown->step : -1);
    QList<SourceFile> presets;
    for (int i = 0; i < v.presets.size(); ++i) presets.append({i, Step::Store, catalog_->path(v.presets[i]), true, {}, true});
    preset_->show(presets, false, samePlace && shownPreset ? shownPreset->step : 0);
    preset_->setVisible(!presets.isEmpty());
    noPreset_->setVisible(presets.isEmpty());
    manual_->show(*catalog_, papers);
    manual_->setVisible(!papers.isEmpty() || reader_);
    noManual_->setVisible(papers.isEmpty() && !reader_);

    setTab(tab_);
    showLaunch();
    note_->setModified(false);
    showMarks();
}

marks::Change DetailPanel::change(marks::Change::What what) const {
    marks::Change c;
    c.what = what;
    c.program = program_->id;
    if (what != marks::Change::Rating) c.variant = variant().id;
    return c;
}

void DetailPanel::showMarks() {
    if (!program_) return;
    const Variant& v = variant();
    stars_->setRating(program_->rating);
    parts_->show(v.work);
    count_->setText(!v.launched       ? "Never launched"
                    : v.launched == 1 ? "Launched once"
                    : v.launched == 2 ? "Launched twice"
                                      : QString("Launched %1 times").arg(v.launched));
    if (tab_ == Raw) fillRaw();
    if (note_->isModified()) return;   // being typed
    noteOf_ = change(marks::Change::Note);
    note_->setPlaceholderText(program_->single() ? "Note: what is still to do" : "Note for " + v.name);
    if (note_->text() != v.work.note) note_->setText(v.work.note);
}

void DetailPanel::commitNote() {
    if (!program_ || !note_->isModified()) return;
    note_->setModified(false);
    auto c = noteOf_;
    c.note = marks::line(note_->text());
    emit marked(c);
}

void DetailPanel::setUnsaved(const QString& what, const QString& why) {
    refused_ = false;
    alert_->setVisible(!why.isEmpty());
    unsaved_->setText("<b>" + what + " not saved.</b> " + why.toHtmlEscaped() + " Launching still works.");
}

void DetailPanel::setTab(Tab t) {
    if (reader_ && (t == About || t == Preset || t == Setup || t == Raw)) t = Instructions;
    if (!tabs_[t]->isEnabled()) t = t == Instructions && tabs_[Manual]->isEnabled() ? Manual : reader_ && tabs_[Instructions]->isEnabled() ? Instructions : reader_ ? Manual : About;
    tab_ = t;
    tabs_[t]->setChecked(true);
    pages_->setCurrentIndex(t);
    if (t == Raw) fillRaw();
    showButtons();
}

void DetailPanel::showButtons() {
    const bool on = !reader_ && !form_;
    edit_->setVisible(on);
    cancel_->setVisible(form_);
    save_->setVisible(form_);
    QString why;
    if (tab_ == Source) why = source_->readOnly();
    else if (tab_ == Raw) why = "Only to read. The other tabs edit it";
    else if (tab_ == Preset) why = variant_ >= 0 && program_ && variant().presets.isEmpty() ? "There is no preset file. Setup adds one" : preset_->readOnly();
    else if (tab_ == Instructions && program_ && !instructionsFile().isEmpty()) {
        const TextFile f = TextFile::read(catalog_->path(instructionsFile()));
        why = !f.there ? "The file is missing. Change link… names another one" : !f.utf8 ? "Only a UTF-8 file can be edited here" : "";
    }
    edit_->setEnabled(why.isEmpty());
    edit_->setToolTip(why);
}

// ── Editing ───────────────────────────────────────────────────────────────

void DetailPanel::begin(Form::Kind kind) {
    if (!program_ || form_ || reader_) return;
    form_ = Form::create(kind, {catalog_, program_, variant_, (kind == Form::Preset ? preset_ : source_)->current()});
    pages_->addWidget(form_);
    pages_->setCurrentWidget(form_);
    foot_->hide();
    connect(form_, &Form::changed, this, &DetailPanel::showLaunch);
    connect(form_, &Form::saveNow, this, &DetailPanel::saveWanted);
    showButtons();
    form_->takeFocus();
    emit editing(true);
}

void DetailPanel::end() {
    if (!form_) return;
    Form* old = form_;
    form_ = nullptr;
    old->disconnect(this);
    pages_->removeWidget(old);
    old->hide();
    old->deleteLater();   // one of its buttons may be what was clicked
    if (refused_) setUnsaved({});
    foot_->show();
    pages_->setCurrentIndex(tab_);
    showButtons();
    showLaunch();
    edit_->setFocus();
    if (std::exchange(stale_, false)) refresh();
    emit editing(false);
}

bool DetailPanel::leave() {
    if (!form_) return true;
    if (form_->dirty()) {
        QMessageBox box(QMessageBox::NoIcon, "Sharp Program Catalog", "Save the changes to " + program_->name + "?", QMessageBox::NoButton, this);
        box.setTextFormat(Qt::PlainText);
        box.setInformativeText("You are leaving the form. Without Save the changes are lost.");
        QPushButton* save = box.addButton("Save", QMessageBox::AcceptRole);
        QPushButton* lose = box.addButton("Don’t Save", QMessageBox::DestructiveRole);
        QPushButton* stay = box.addButton("Keep Editing", QMessageBox::RejectRole);
        box.setDefaultButton(save);
        box.setEscapeButton(stay);
        box.exec();
        if (box.clickedButton() == save) {
            emit saveWanted();
            return !form_;
        }
        if (box.clickedButton() != lose) return false;
    }
    end();
    return true;
}

void DetailPanel::setRefused(const QString& what, const QString& why) {
    refused_ = true;
    alert_->show();
    unsaved_->setText("<b>" + what.toHtmlEscaped() + " not saved.</b> " + why.toHtmlEscaped() + " Your text stays here.");
}

void DetailPanel::setReader(bool on) {
    commitNote();
    reader_ = on;
    back_->setVisible(on);
    stars_->setBrief(on);
    for (const Tab t : {About, Preset, Setup, Raw}) tabs_[t]->setVisible(!on);
    tab_ = on ? Instructions : About;
    if (program_) showVariant();
}

void DetailPanel::takeFocus() {
    text_->setFocus();
}

void DetailPanel::setEmulator(bool installed, bool running) {
    installed_ = installed;
    running_ = running;
    if (program_) showLaunch();
}

void DetailPanel::setProblem(const QString& text) {
    problem_ = text;
    if (program_) showLaunch();
}

void DetailPanel::refresh() {
    if (form_) stale_ = true;   // what was typed stays
    else if (program_) showVariant();
}

void DetailPanel::showLaunch() {
    if (!program_) return;
    Variant v = variant();
    if (form_) form_->draft(&v);
    const QString machine = v.runsOn(this->machine()) || v.needs.machines.isEmpty() ? this->machine() : v.needs.machines.first();
    launch_ = preset::plan(*catalog_, *program_, v, machine);
    const QString arrow = QString::fromUtf8(" \u2192 ");
    line_->setTextFormat(Qt::PlainText);
    line_->setText((QStringList{QStringList(QStringList{machine} + v.needs.phrases()).join(", ")} + launch_.loaded).join(arrow));
    clearLayout(noteRows_);
    // Each step is a text of its own, so that a triple click takes just that.
    const auto& steps = launch_.byHand;
    if (!steps.isEmpty()) noteRows_->addWidget(label("", theme::body(13, QFont::Bold), "You do:"), 0, 0, 1, 2);
    for (int i = 0; i < steps.size(); ++i) {
        QLabel* text = label("step", steps[i].typed ? theme::mono(13) : theme::body(13), steps[i].text);
        text->setTextFormat(Qt::PlainText);
        text->setTextInteractionFlags(Qt::TextSelectableByMouse);
        noteRows_->addWidget(label("", text->font(), QString("%1.").arg(i + 1)), i + 1, 0, Qt::AlignTop | Qt::AlignRight);
        noteRows_->addWidget(text, i + 1, 1);
    }
    notes_->setVisible(!steps.isEmpty());
    go_->setText(reader_ && running_ ? "Start again" : "Launch");
    go_->setEnabled(installed_ && launch_.possible());
    const bool left = std::any_of(launch_.byHand.begin(), launch_.byHand.end(), [](const Launch::ByHand& h) { return h.typed; });
    const QString then = left ? " The program is only loaded: you start it." : "";
    hint_->setText(!launch_.possible() ? launch_.refusal
                   : !installed_       ? "Calc-U-1600 is not installed."
                   : !problem_.isEmpty() ? problem_
                   : running_ ? "Uses the Calc-U-1600 that is open. Its current machine is replaced." + then
                              : "Starts Calc-U-1600 in its own window." + then);
}

// Text in lines of a readable length. A layout asks for its height in the whole width of the page; told that, the page
// would be too low, and its pictures would be cut off.
class Paragraphs : public QLabel {
public:
    explicit Paragraphs(const QString& text) : QLabel(text) {
        setFont(theme::body(14));
        setWordWrap(true);
        setMaximumWidth(kTextWidth);
    }
    int heightForWidth(int w) const override { return QLabel::heightForWidth(qMin(w, kTextWidth)); }
};

static QLabel* paragraphs(const QString& markdown) {
    QLabel* l = new Paragraphs(markdown);
    l->setTextFormat(Qt::MarkdownText);
    l->setTextInteractionFlags(Qt::TextBrowserInteraction);
    l->setOpenExternalLinks(true);
    return l;
}

void DetailPanel::fillAbout() {
    clearLayout(aboutRows_);
    const Program& p = *program_;
    const Variant& v = variant();
    QList<QWidget*> papers;
    for (const Picture& x : p.pictures(v)) {
        const QString file = catalog_->path(x.file);
        auto* w = new QWidget;
        auto* rows = new QVBoxLayout(w);
        rows->setContentsMargins(0, 0, 0, 0);
        rows->setSpacing(4);
        const bool there = PictureView::there(file);
        if (there) rows->addWidget(new PictureView(file, x.caption, 380, v.needs.machines));
        rows->addWidget(label("small", theme::body(12), there ? x.caption : QString("The picture %1 is missing.").arg(paths::name(file))));
        if (v.outputs.isEmpty() && p.outputs.isEmpty()) aboutRows_->addWidget(w);
        else papers += w;
    }
    // Pictures of prints follow the text; those of the display come first.
    const qsizetype first = (v.screenshots + p.screenshots).size();
    for (qsizetype i = 0; i < papers.size() && i < first; ++i) aboutRows_->addWidget(papers[i]);
    for (const QString& t : {p.abstract, p.details, v.details})
        for (const QString& one : t.split("\n\n", Qt::SkipEmptyParts)) aboutRows_->addWidget(paragraphs(one));
    const QList<int> offered = p.variantsFor(filterMachine_);
    if (offered.size() > 1) {
        auto* box = new QWidget;
        auto* rows = new QVBoxLayout(box);
        rows->setContentsMargins(0, 0, 0, 0);
        rows->setSpacing(6);
        rows->addWidget(fieldName("Editions"));
        for (int i : offered) {
            const Variant& x = p.variants[i];
            const QStringList needs = x.needs.phrases();
            auto* c = new EditionCard(x.name, x.tagline, x.needs.machines.size() > 1 || needs.isEmpty() ? x.needs.machines.join(", ") : needs.join(", "));
            c->setChecked(i == variant_);
            connect(c, &QAbstractButton::clicked, this, [this, i] {
                commitNote();
                const int at = about_->verticalScrollBar()->value();
                variant_ = i;
                showVariant();
                about_->verticalScrollBar()->setValue(at);
            });
            rows->addWidget(c);
        }
        aboutRows_->addWidget(box);
    }
    for (qsizetype i = first; i < papers.size(); ++i) aboutRows_->addWidget(papers[i]);

    aboutRows_->addWidget(rule());
    auto* facts = new Facts;
    const auto fact = [facts](const QString& key, const QString& value, Qt::TextFormat format = Qt::PlainText) { facts->add(key, value, format); };
    QStringList files;
    for (const Step& s : v.load)
        if (s.isFile()) {
            const QFileInfo f(catalog_->path(s.text));
            files += paths::name(s.text) + ", " + (f.isFile() ? text::size(f.size()) : "missing");
        }
    fact("Machine", v.needs.machines.join(", "));
    const QString needs = inWords(v.needs);
    fact("Needs", needs.isEmpty() ? "Nothing else" : needs);
    fact("Can also use", inWords(v.optional));
    QStringList types;
    if (v.basic()) types += v.typedProgram().isEmpty() ? "BASIC" : "BASIC, typed by Launch";
    if (v.code()) types += "Machine code";
    fact("Type", !v.hasProgram() ? "Preset only" : types.join(", "));
    fact("Category", catalog_->heading(p.category));
    fact("Author", v.authors.join(", "));
    fact("Language", text::languages(v.language, ", "));
    fact(files.size() > 1 ? "Files" : "File", files.join("; "));
    if (const QUrl u(v.source); u.scheme() == "http" || u.scheme() == "https") {
        QString host = u.host();
        if (host.startsWith("www.")) host.remove(0, 4);
        fact("From", QString("<a href=\"%1\">%2</a>").arg(u.toString(QUrl::FullyEncoded).toHtmlEscaped(), host.toHtmlEscaped()), Qt::RichText);
    } else fact("From", v.source);
    fact("Rights", v.rights);
    fact("Tested", testedInWords(v));
    aboutRows_->addWidget(facts);
    aboutRows_->addStretch();
}

void DetailPanel::fillSetup() {
    clearLayout(setupRows_);
    const Variant& v = variant();
    auto* facts = new Facts;
    const QString needs = inWords(v.needs);
    facts->add("Machine", v.needs.machines.join(", "));
    facts->add("Needs", needs.isEmpty() ? "Nothing else" : needs);
    facts->add("Can also use", inWords(v.optional));
    facts->add("Presets", v.presets.join(", "));
    facts->add("Tested", testedInWords(v));
    setupRows_->addWidget(facts);
    setupRows_->addWidget(rule());
    auto* steps = new QWidget;
    auto* grid = new QGridLayout(steps);
    grid->setContentsMargins(0, 0, 0, 0);
    grid->setHorizontalSpacing(12);
    grid->setVerticalSpacing(6);
    grid->setColumnStretch(2, 1);
    for (int i = 0; i < v.load.size(); ++i) {
        const Step& s = v.load[i];
        QStringList more;
        if (s.kind == Step::Type) more += "in " + s.mode.toUpper();
        if (s.kind == Step::Store) more += "as " + s.as;
        if (s.address) more += "at " + edits::hex(s.address) + (s.start ? ", starts at " + edits::hex(s.start) : ", not started");
        if (!s.machine.isEmpty()) more += "for " + s.machine;
        for (const QString& m : {s.mem, s.mem1, s.mem2})
            if (!m.isEmpty()) more += "module " + m;
        if (!s.defines.isEmpty()) more += "with " + edits::shown(s.defines);
        QLabel* number = label("small", theme::body(13), QString::number(i + 1));
        QLabel* kind = label("", theme::body(13), stepName(s.kind));
        for (QLabel* l : {number, kind}) l->setWordWrap(false);
        auto* what = label("", s.kind == Step::Note ? theme::body(13) : theme::mono(13), s.text);
        what->setTextFormat(Qt::PlainText);
        what->setTextInteractionFlags(Qt::TextSelectableByMouse);
        auto* words = new QVBoxLayout;
        words->setSpacing(0);
        words->addWidget(what);
        if (!more.isEmpty()) words->addWidget(label("small", theme::body(12), more.join(", ")));
        grid->addWidget(number, i, 0, Qt::AlignTop | Qt::AlignRight);
        grid->addWidget(kind, i, 1, Qt::AlignTop);
        grid->addLayout(words, i, 2);
    }
    setupRows_->addWidget(steps);
    setupRows_->addStretch();
}

void DetailPanel::fillRaw() {
    if (!program_) return;
    QFile f(catalog_->file);
    int first = 1;
    const QByteArray text = f.open(QIODevice::ReadOnly) ? edits::entryText(f.readAll(), program_->id, &first) : QByteArray();
    const Listing l = text.isEmpty() ? Listing() : Listing::yaml(text, first);
    raw_->show(paths::name(catalog_->file), l.lines.isEmpty() ? "This program is no longer in the file" : text::count(l.lines.size(), "line", "lines"), l);
}

void DetailPanel::fillInstructions() {
    const QString named = instructionsFile();
    helpBar_->setVisible(!reader_ && !named.isEmpty());
    helpFile_->setText(paths::name(named));
    text_->setVisible(reader_ || !named.isEmpty());
    noHelp_->setVisible(!reader_ && named.isEmpty());
    clearLayout(noHelpRows_);
    if (named.isEmpty())
        noHelpRows_->addWidget(emptyState("No instructions yet", {}, {{"Write instructions", [this] { emit editWanted(Form::Instructions); }},
                                                                     {"Link a file…", [this] { emit editWanted(Form::InstructionsLink); }}}));
    QPalette pal = text_->palette();
    pal.setColor(QPalette::Text, theme::colours().fg);
    text_->setPalette(pal);
    QTextDocument* d = text_->document();
    const Program& p = *program_;
    const Variant& v = variant();
    QStringList files;
    for (const QString& f : p.instructionsOf(v)) files += catalog_->path(f);
    QString missing;
    if (files.isEmpty()) {
        QStringList all{"The catalog has no instructions for this program. This is what it says about it:", p.abstract, p.details, v.details};
        all.removeAll(QString());
        markdown::show(all.join("\n\n"), {}, d);
    } else if (!markdown::show(files, d, &missing)) markdown::show("The file " + missing + " is missing.", {}, d);
    d->setDocumentMargin(0);
    QTextFrameFormat page = d->rootFrame()->frameFormat();
    page.setRightMargin(14);   // the Mac's scroll bar lies over the text
    d->rootFrame()->setFrameFormat(page);
    text_->moveCursor(QTextCursor::Start);
}
