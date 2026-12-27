#include "DetailPanel.hpp"

#include <QComboBox>
#include <QGridLayout>
#include <QLineEdit>
#include <QMessageBox>
#include <QStackedWidget>
#include <utility>

#include "Settings.hpp"
#include "SourceView.hpp"
#include "Text.hpp"
#include "Theme.hpp"

DetailPanel::DetailPanel(const Settings& settings, QWidget* parent) : Panel({}, parent), settings_(settings) {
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
    pages_ = new QStackedWidget;
    const QList<Page*> all = allPages();
    for (int i = 0; i < kTabs; ++i) {
        Page* page = tabbed_[i] = all[i];
        pages_->addWidget(page);
        connect(page, &Page::opened, this, &DetailPanel::showButtons);
        connect(page, &Page::editWanted, this, [this](Form::Kind kind) {
            if (kind == Form::Setup) setTab(Setup);   // also from another tab
            emit editWanted(kind);
        });
        connect(page, &Page::editionChosen, this, [this](int variant) {
            commitNote();
            variant_ = variant;
            showVariant();
        });
        tabs_[i] = button(page->name, "tab");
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
        box = choice(title, 6);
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
        if (const auto kind = tabbed_[tab_]->form) emit editWanted(*kind);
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
    int same = -1;
    for (int i : offered)
        if (!other && p->variants[i].id == editionId_) same = i;
    variant_ = same >= 0 ? same : offered.first();
    edition_->clear();
    for (int i : offered) edition_->addItem(p->variants[i].name, i);
    editionBox_->setVisible(offered.size() > 1);
    showVariant();
}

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

    for (int i = 0; i < kTabs; ++i) {
        Page* page = tabbed_[i];
        page->setPlace({catalog_, program_, variant_, filterMachine_, reader_});
        // In the catalog something can be added to an empty one.
        const bool on = page->there() || !reader_;
        tabs_[i]->setEnabled(on);
        tabs_[i]->setToolTip(on ? QString() : page->none());
        tabs_[i]->setText(page->title());
        theme::set(tabs_[i], "weak", !page->there() && !reader_);
    }
    // A look through the listings goes on; everything else starts with About.
    if (id_ != p.id && (tab_ != Source || !tabbed_[Source]->there())) tab_ = About;
    id_ = p.id;
    editionId_ = v.id;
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
    const int launches = settings_.launches(catalog_->id, program_->id, v.id);
    count_->setText(!launches       ? "Never launched"
                    : launches == 1 ? "Launched once"
                    : launches == 2 ? "Launched twice"
                                    : QString("Launched %1 times").arg(launches));
    tabbed_[Raw]->outdate();   // they are in the file
    if (tab_ == Raw) tabbed_[Raw]->open();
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
    if (reader_ && !tabbed_[t]->forReader) t = Instructions;
    if (!tabs_[t]->isEnabled()) t = tabs_[Instructions]->isEnabled() ? Instructions : Manual;   // only in the reader
    tab_ = t;
    tabs_[t]->setChecked(true);
    if (program_) tabbed_[t]->open();
    pages_->setCurrentIndex(t);
    showButtons();
}

void DetailPanel::showButtons() {
    const bool on = !reader_ && !form_;
    edit_->setVisible(on);
    cancel_->setVisible(form_);
    save_->setVisible(form_);
    const QString why = on && program_ ? tabbed_[tab_]->readOnly() : QString();
    edit_->setEnabled(why.isEmpty());
    edit_->setToolTip(why);
    emit buttonsChanged();
}

// ── Editing ───────────────────────────────────────────────────────────────

void DetailPanel::begin(Form::Kind kind) {
    if (!program_ || form_ || reader_) return;
    std::optional<SourceFile> source;
    if (kind == Form::Source || kind == Form::SourceLink || kind == Form::Preset) {
        Page* files = tabbed_[kind == Form::Preset ? Preset : Source];
        files->open();
        source = files->view()->current();
    }
    form_ = Form::create(kind, {catalog_, program_, variant_, source});
    pages_->addWidget(form_);
    pages_->setCurrentWidget(form_);
    foot_->hide();
    if (kind == Form::Setup || kind == Form::SourceLink) connect(form_, &Form::changed, this, &DetailPanel::showLaunch);   // the others change no step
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
        QMessageBox box(QMessageBox::NoIcon, text::kTitle, "Save the changes to " + program_->name + "?", QMessageBox::NoButton, this);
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
    for (int i = 0; i < kTabs; ++i) tabs_[i]->setVisible(!on || tabbed_[i]->forReader);
    tab_ = on ? Instructions : About;
    if (program_) showVariant();
}

void DetailPanel::takeFocus() {
    tabbed_[Instructions]->setFocus();
}

void DetailPanel::setEmulators(const QHash<Product, Running>& all) {
    emulators_ = all;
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
    const QString chosen = runOn_->currentText(), machine = v.runsOn(chosen) || v.needs.machines.isEmpty() ? chosen : v.needs.machines.first();
    launch_ = preset::plan(*catalog_, *program_, v, machine);
    const Running emulator = emulators_.value(launch_.product);
    const QString called = nameOf(launch_.product);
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
    go_->setText(reader_ && emulator.running ? "Start again" : "Launch");
    go_->setEnabled(emulator.installed && launch_.possible());
    const bool left = std::any_of(launch_.byHand.begin(), launch_.byHand.end(), [](const Launch::ByHand& h) { return h.typed; });
    const QString then = left ? " The program is only loaded: you start it." : "";
    hint_->setText(!launch_.possible() ? launch_.refusal
                   : !emulator.installed ? called + " is not installed."
                   : !problem_.isEmpty() ? problem_
                   : emulator.running    ? "Uses the " + called + " that is open. Its current machine is replaced." + then
                              : "Starts " + called + " in its own window." + then);
    emit buttonsChanged();
}
