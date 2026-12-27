#include "DetailPanel.hpp"

#include <QComboBox>
#include <QFile>
#include <QFileInfo>
#include <QGridLayout>
#include <QLineEdit>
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
    right->addStretch();
    top->addSpacing(12);
    top->addLayout(right);
    v->addLayout(top);
    warning_ = label("warning", theme::body(13));
    v->addSpacing(8);
    v->addWidget(warning_);

    auto* tabs = new QHBoxLayout;
    tabs->setSpacing(0);
    const char* const titles[] = {"About", "Instructions", "Source", "Manual"};
    for (int i = 0; i < 4; ++i) {
        tabs_[i] = button(titles[i], "tab");
        tabs_[i]->setAutoExclusive(true);
        tabs->addWidget(tabs_[i]);
        connect(tabs_[i], &QPushButton::clicked, this, [this, i] { setTab(Tab(i)); });
    }
    tabs->addStretch();
    v->addLayout(tabs);
    v->addWidget(rule());

    pages_ = new QStackedWidget;
    about_ = new QScrollArea;
    about_->setObjectName("about");
    about_->setWidgetResizable(true);
    about_->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    auto* inside = new QWidget;
    inside->setObjectName("inside");
    inside->setAttribute(Qt::WA_StyledBackground);
    aboutRows_ = new QVBoxLayout(inside);
    aboutRows_->setContentsMargins(0, 12, 10, 12);
    aboutRows_->setSpacing(12);
    about_->setWidget(inside);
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
    helpRows->addWidget(text_);
    for (QWidget* w : std::initializer_list<QWidget*>{about_, help, source_, manual_}) pages_->addWidget(w);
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
    connect(again, &QPushButton::clicked, this, &DetailPanel::retried);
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

QString DetailPanel::machine() const { return runOn_->currentText(); }

void DetailPanel::show(const Program* p, const QString& machine) {
    const bool other = p != program_;
    if (p && !other && machine == filterMachine_) {   // only the list around it has changed
        setVisible(true);
        return showMarks();
    }
    program_ = p;
    filterMachine_ = machine;
    setVisible(p);
    if (!p) return;
    const QList<int> offered = p->variantsFor(machine);
    if (other || !offered.contains(variant_)) variant_ = offered.first();
    edition_->clear();
    for (int i : offered) edition_->addItem(p->variants[i].name, i);
    editionBox_->setVisible(offered.size() > 1);
    // A look through the listings goes on; everything else starts with About.
    if (other && tab_ != Source) tab_ = About;
    showVariant();
}

QStringList DetailPanel::listings() const {
    QStringList all;
    for (const Step& s : variant().load) {
        if (s.kind != Step::Basic) continue;
        QFile f(catalog_->path(s.text));
        if (!f.open(QIODevice::ReadOnly) || Listing::is(f.readAll())) all += f.fileName();   // a missing one says so
    }
    return all;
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

    const bool basic = std::any_of(v.load.begin(), v.load.end(), [](const Step& s) { return s.kind == Step::Basic; });
    const QStringList files = listings();
    const QList<Document> papers = p.papers(v);
    const auto tab = [&](Tab t, bool on, const QString& why) {
        tabs_[t]->setEnabled(on);
        tabs_[t]->setToolTip(on ? QString() : why);
    };
    tab(Instructions, !p.instructionsOf(v).isEmpty() || (reader_ && papers.isEmpty()), "The catalog has no instructions for this program");
    tab(Source, !files.isEmpty(), basic ? "Tokenized BASIC: there is no listing" : "Machine code: there is no BASIC listing");
    tab(Manual, !papers.isEmpty(), "This program has no manual");
    tabs_[Manual]->setText(papers.size() > 1 ? QString("Manual (%1)").arg(papers.size()) : "Manual");

    fillAbout();
    fillInstructions();
    source_->show(files);
    manual_->show(*catalog_, papers);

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
    alert_->setVisible(!why.isEmpty());
    unsaved_->setText("<b>" + what + " not saved.</b> " + why.toHtmlEscaped() + " Launching still works.");
}

void DetailPanel::setTab(Tab t) {
    if (reader_ && t == About) t = Instructions;
    if (!tabs_[t]->isEnabled()) t = t == Instructions && tabs_[Manual]->isEnabled() ? Manual : reader_ && tabs_[Instructions]->isEnabled() ? Instructions : reader_ ? Manual : About;
    tab_ = t;
    tabs_[t]->setChecked(true);
    pages_->setCurrentIndex(t);
}

void DetailPanel::setReader(bool on) {
    commitNote();
    reader_ = on;
    back_->setVisible(on);
    stars_->setBrief(on);
    tabs_[About]->setVisible(!on);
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
    if (program_) showVariant();
}

void DetailPanel::showLaunch() {
    const Variant& v = variant();
    launch_ = preset::plan(*catalog_, *program_, v, machine());
    const QString arrow = QString::fromUtf8(" \u2192 ");
    line_->setTextFormat(Qt::PlainText);
    line_->setText((QStringList{QStringList(QStringList{machine()} + v.needs.phrases()).join(", ")} + launch_.loaded).join(arrow));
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

static QLabel* paragraphs(const QString& markdown) {
    QLabel* l = label("", theme::body(14), markdown);
    l->setTextFormat(Qt::MarkdownText);
    l->setTextInteractionFlags(Qt::TextBrowserInteraction);
    l->setOpenExternalLinks(true);
    l->setMaximumWidth(kTextWidth);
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
        if (there) rows->addWidget(new PictureView(file, x.caption, 380));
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
    auto* facts = new QWidget;
    auto* grid = new QGridLayout(facts);
    grid->setContentsMargins(0, 0, 0, 0);
    grid->setHorizontalSpacing(12);
    grid->setVerticalSpacing(5);
    grid->setColumnMinimumWidth(0, 96);
    grid->setColumnStretch(1, 1);
    const auto fact = [&](const QString& key, const QString& value, Qt::TextFormat format = Qt::PlainText) {
        if (value.isEmpty()) return;
        const int row = grid->rowCount();
        QLabel* text = label("", theme::body(13), value);
        text->setTextFormat(format);
        text->setTextInteractionFlags(Qt::TextBrowserInteraction);
        text->setOpenExternalLinks(true);
        grid->addWidget(label("small", theme::body(13), key), row, 0, Qt::AlignTop);
        grid->addWidget(text, row, 1);
    };
    const auto hardware = [](const Hardware& h) {
        QStringList s = h.phrases() + QStringList{h.other};
        s.removeAll(QString());
        return s.join("; ");
    };
    QStringList files;
    for (const Step& s : v.load)
        if (s.isFile()) {
            const QFileInfo f(catalog_->path(s.text));
            files += paths::name(s.text) + ", " + (f.isFile() ? text::size(f.size()) : "missing");
        }
    fact("Machine", v.needs.machines.join(", "));
    const QString needs = hardware(v.needs);
    fact("Needs", needs.isEmpty() ? "Nothing else" : needs);
    fact("Can also use", hardware(v.optional));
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
    fact("Tested", v.tested.isEmpty() ? "Not yet started with these steps" : "Started with these steps on the " + v.tested.join(" and the "));
    aboutRows_->addWidget(facts);
    aboutRows_->addStretch();
}

void DetailPanel::fillInstructions() {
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
