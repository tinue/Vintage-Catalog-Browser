#include "Page.hpp"

#include <QFileInfo>
#include <QGridLayout>
#include <QMimeData>
#include <QScrollArea>
#include <QScrollBar>
#include <QTextBrowser>
#include <QTextDocument>
#include <QTextDocumentFragment>
#include <QTextFrame>
#include <QUrl>

#include "Format.hpp"
#include "ManualView.hpp"
#include "Markdown.hpp"
#include "Paths.hpp"
#include "SourceView.hpp"
#include "Text.hpp"
#include "TextFile.hpp"
#include "Theme.hpp"
#include "Widgets.hpp"

static constexpr int kTextWidth = 560;

void Page::setPlace(const Place& p) {
    again_ = again_ && p.program->id == id_ && p.edition().id == editionId_;
    place_ = p;
    id_ = p.program->id;
    editionId_ = p.edition().id;
    there_ = look();
    stale_ = true;
}

void Page::open() {
    if (!stale_) return;
    stale_ = false;
    fill(again_);
    again_ = true;
}

namespace {

QVBoxLayout* whole(QWidget* w) {
    auto* v = new QVBoxLayout(w);
    v->setContentsMargins(0, 0, 0, 0);
    return v;
}

class InstructionsText : public QTextBrowser {
protected:
    // Qt's own puts a line end before the text of a list, and offers it as HTML too.
    QMimeData* createMimeDataFromSelection() const override {
        auto* m = new QMimeData;
        m->setText(text::copied(textCursor().selection().toPlainText()));
        return m;
    }
};

QScrollArea* rowsArea(QVBoxLayout*& rows) {
    rows = new QVBoxLayout;
    rows->setContentsMargins(0, 12, 10, 12);
    rows->setSpacing(12);
    return scrollArea(rows);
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
    // A web address becomes a link that shows its host; anything else stays text.
    void addSource(const QString& key, const QString& value) {
        if (!format::isUrl(value)) return add(key, value);
        const QUrl u(value);
        QString host = u.host();
        if (host.startsWith("www.")) host.remove(0, 4);
        const QString to = u.toString(QUrl::FullyEncoded).toHtmlEscaped();
        add(key, QString("<a href=\"%1\" title=\"%1\">%2</a>").arg(to, host.toHtmlEscaped()), Qt::RichText);
    }

private:
    QGridLayout* grid_;
};

QString inWords(const Hardware& h) {
    QStringList s = h.phrases() + QStringList{h.other};
    s.removeAll(QString());
    return s.join("; ");
}

void addHardware(Facts* facts, const Variant& v) {
    const QString needs = inWords(v.needs);
    facts->add("Machine", v.needs.machines.join(", "));
    facts->add("Needs", needs.isEmpty() ? "Nothing else" : needs);
    facts->add("Can also use", inWords(v.optional));
}

QString testedInWords(const Variant& v) {
    return v.tested.isEmpty() ? QString("Not yet started like this") : "Started like this on the " + v.tested.join(" and the ");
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

QLabel* paragraphs(const QString& markdown) {
    QLabel* l = new Paragraphs(markdown);
    l->setTextFormat(Qt::MarkdownText);
    l->setTextInteractionFlags(Qt::TextBrowserInteraction);
    l->setOpenExternalLinks(true);
    return l;
}

class AboutPage : public Page {
public:
    AboutPage() : Page("About", Form::About, false), area_(rowsArea(rows_)) { whole(this)->addWidget(area_); }

protected:
    void fill(bool) override {
        clearLayout(rows_);
        const Program& p = program();
        const Variant& v = edition();
        QList<QWidget*> pictures;
        for (const Picture& x : p.pictures(v)) {
            const QString file = place_.catalog->path(x.file);
            auto* w = new QWidget;
            auto* rows = new QVBoxLayout(w);
            rows->setContentsMargins(0, 0, 0, 0);
            rows->setSpacing(4);
            const bool there = PictureView::there(file);
            if (there) rows->addWidget(new PictureView(file, x.caption, 380, v.needs.machines));
            rows->addWidget(label("small", theme::body(12), there ? x.caption : QString("The picture %1 is missing.").arg(paths::name(file))));
            pictures += w;
        }
        // Pictures of prints follow the text; those of the display come first.
        const qsizetype first = (v.screenshots + p.screenshots).size();
        for (qsizetype i = 0; i < first; ++i) rows_->addWidget(pictures[i]);
        for (const QString& t : {p.abstract, p.details, v.details})
            for (const QString& one : t.split("\n\n", Qt::SkipEmptyParts)) rows_->addWidget(paragraphs(one));
        const QList<int> offered = p.variantsFor(place_.machine);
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
                c->setChecked(i == place_.variant);
                connect(c, &QAbstractButton::clicked, this, [this, i] {
                    const int at = area_->verticalScrollBar()->value();
                    emit editionChosen(i);
                    area_->verticalScrollBar()->setValue(at);
                });
                rows->addWidget(c);
            }
            rows_->addWidget(box);
        }
        for (qsizetype i = first; i < pictures.size(); ++i) rows_->addWidget(pictures[i]);

        rows_->addWidget(rule());
        auto* facts = new Facts;
        QStringList files;
        for (const QString& s : v.sources()) {
            const QFileInfo f(place_.catalog->path(s));
            files += paths::name(s) + ", " + (f.isFile() ? text::size(f.size()) : "missing");
        }
        addHardware(facts, v);
        QStringList types;
        if (v.basic()) types += v.typedProgram().isEmpty() ? "BASIC" : "BASIC, typed by Launch";
        if (v.code()) types += "Machine code";
        if (v.keystrokes()) types += "Keystroke program";
        facts->add("Type", !v.hasProgram() ? "Preset only" : types.join(", "));
        facts->add("Category", place_.catalog->heading(p.category));
        facts->add("Author", v.authors.join(", "));
        facts->add("Version", v.version);
        facts->add("Year", v.year ? QString::number(v.year) : QString());
        facts->add("Language", text::languages(v.language, ", "));
        facts->add("Source", files.join("; "));
        facts->add("Related files", v.files.isEmpty() ? QString() : text::count(v.files.size(), "file", "files"));
        facts->addSource("Homepage", v.homepage);
        facts->addSource("Download", v.download);
        facts->addSource("From", v.source);
        facts->add("Rights", v.rights);
        facts->add("Tested", testedInWords(v));
        rows_->addWidget(facts);
        rows_->addStretch();
    }

private:
    QVBoxLayout* rows_;
    QScrollArea* area_;
};

class InstructionsPage : public Page {
public:
    InstructionsPage() : Page("Instructions", Form::Instructions, true) {
        text_ = new InstructionsText;
        text_->setObjectName("text");
        text_->setAccessibleName("Instructions");
        text_->setOpenExternalLinks(true);
        text_->document()->setDocumentMargin(0);
        setFocusProxy(text_);
        bar_ = new QWidget;
        auto* bar = new QHBoxLayout(bar_);
        bar->setContentsMargins(0, 0, 0, 6);
        bar->setSpacing(10);
        name_ = label("", theme::mono(13, QFont::DemiBold));
        auto* relink = button("Change link…");
        connect(relink, &QPushButton::clicked, this, [this] { emit editWanted(Form::InstructionsLink); });
        bar->addWidget(name_);
        bar->addWidget(relink);
        bar->addStretch();
        none_ = new QWidget;
        noneRows_ = whole(none_);
        auto* rows = new QVBoxLayout(this);
        rows->setContentsMargins(0, 12, 0, 12);
        rows->addWidget(bar_);
        rows->addWidget(text_, 1);
        rows->addWidget(none_, 1);
    }
    QString none() const override { return "The catalog has no instructions for this program"; }
    QString readOnly() const override {
        if (file().isEmpty()) return {};
        const TextFile f = TextFile::read(place_.catalog->path(file()));
        return !f.there ? "The file is missing. Change link… names another one" : !f.utf8 ? "Only a UTF-8 file can be edited here" : "";
    }

protected:
    // The reader has something to say about a program without any.
    bool look() override { return !file().isEmpty() || (place_.reader && program().papers(edition()).isEmpty()); }
    void fill(bool) override {
        const QString named = file();
        bar_->setVisible(!place_.reader && !named.isEmpty());
        name_->setText(paths::name(named));
        text_->setVisible(place_.reader || !named.isEmpty());
        none_->setVisible(!place_.reader && named.isEmpty());
        clearLayout(noneRows_);
        if (named.isEmpty())
            noneRows_->addWidget(emptyState("No instructions yet", {}, {{"Write instructions", [this] { emit editWanted(Form::Instructions); }},
                                                                         {"Link a file…", [this] { emit editWanted(Form::InstructionsLink); }}}));
        QPalette pal = text_->palette();
        pal.setColor(QPalette::Text, theme::colours().fg);
        text_->setPalette(pal);
        QTextDocument* d = text_->document();
        const Program& p = program();
        const Variant& v = edition();
        QStringList files;
        for (const QString& f : p.instructionsOf(v)) files += place_.catalog->path(f);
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

private:
    QString file() const { return program().instructionsOf(edition()).value(0); }   // as the catalog names it
    QTextBrowser* text_;
    QWidget *bar_, *none_;
    QLabel* name_;
    QVBoxLayout* noneRows_;
};

// The files that a program is, its presets, or its related files.
class FilesPage : public Page {
public:
    QString readOnly() const override { return view_->readOnly(); }
    SourceView* view() const override { return view_; }

protected:
    FilesPage(const QString& name, std::optional<Form::Kind> form, bool forReader, const SourceView::Empty& empty) : Page(name, form, forReader), view_(new SourceView(empty)) {
        whole(this)->addWidget(view_);
        connect(view_, &SourceView::opened, this, &Page::opened);
    }
    SourceView* view_;
    QList<SourceFile> files_;
};

class SourcePage : public FilesPage {
public:
    SourcePage() : FilesPage("Source", Form::Source, true, {"No source file", "Launch only uses the preset, or types the lines in Setup.", "Link a file…", "There is no source file"}) {
        connect(view_, &SourceView::linkWanted, this, [this] { emit editWanted(Form::SourceLink); });
    }
    QString none() const override { return "This program has no source file"; }

protected:
    bool look() override {
        files_ = SourceFile::programs(*place_.catalog, edition());
        return !files_.isEmpty();
    }
    void fill(bool again) override {
        const auto now = view_->current();
        const bool listed = !edition().sourceFiles.isEmpty();   // in Setup, and the first one matters most
        view_->show(files_, !place_.reader && !listed, again && now ? now->index : listed ? 0 : -1);
    }
};

class PresetPage : public FilesPage {
public:
    PresetPage() : FilesPage("Preset", Form::Preset, false, {"No preset of its own", "Launch makes one from the steps in Setup.", "Add a preset in Setup", "There is no preset file. Setup adds one"}) {
        connect(view_, &SourceView::linkWanted, this, [this] { emit editWanted(Form::Setup); });
    }

protected:
    bool look() override {
        files_ = SourceFile::presets(*place_.catalog, edition());
        return !files_.isEmpty();
    }
    void fill(bool again) override {
        const auto now = view_->current();
        view_->show(files_, false, again && now ? now->index : 0);
    }
};

class RelatedPage : public FilesPage {
public:
    RelatedPage() : FilesPage("Related Files", {}, false, {"No related files", "Such as a module, a disk or a configuration file that a preset needs.", "Add a file in Setup", "There is no related file. Setup adds one"}) {
        connect(view_, &SourceView::linkWanted, this, [this] { emit editWanted(Form::Setup); });
    }

protected:
    bool look() override {
        files_ = SourceFile::related(*place_.catalog, edition());
        return !files_.isEmpty();
    }
    void fill(bool again) override {
        const auto now = view_->current();
        view_->show(files_, false, again && now ? now->index : 0);
    }
};

class ManualPage : public Page {
public:
    ManualPage() : Page("Manual", Form::Manual, true) {
        manual_ = new ManualView;
        none_ = emptyState("No manual yet", {"A manual is a file on your disk or a web address."}, {{"Add a manual", [this] { emit editWanted(Form::Manual); }}});
        auto* rows = whole(this);
        rows->addWidget(manual_, 1);
        rows->addWidget(none_, 1);
    }
    QString title() const override { return papers_.size() > 1 ? QString("%1 (%2)").arg(name).arg(papers_.size()) : name; }
    QString none() const override { return "This program has no manual"; }

protected:
    bool look() override {
        papers_ = program().papers(edition());
        return !papers_.isEmpty();
    }
    void fill(bool) override {
        manual_->show(*place_.catalog, papers_);
        manual_->setVisible(there() || place_.reader);
        none_->setVisible(!there() && !place_.reader);
    }

private:
    QList<Document> papers_;
    ManualView* manual_;
    QWidget* none_;
};

class SetupPage : public Page {
public:
    SetupPage() : Page("Setup", Form::Setup, false) { whole(this)->addWidget(rowsArea(rows_)); }

protected:
    void fill(bool) override {
        clearLayout(rows_);
        const Variant& v = edition();
        auto* facts = new Facts;
        addHardware(facts, v);
        facts->add("Source files", v.sourceFiles.join(", "));
        facts->add("Presets", v.presets.join(", "));
        facts->add("Related files", v.files.join(", "));
        facts->add("Tested", testedInWords(v));
        rows_->addWidget(facts);
        rows_->addWidget(rule());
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
        rows_->addWidget(steps);
        rows_->addStretch();
    }

private:
    QVBoxLayout* rows_;
};

// The entry as the file has it now.
class RawPage : public Page {
public:
    RawPage() : Page("Raw YAML", {}, false), view_(new SourceView({})) { whole(this)->addWidget(view_); }
    QString readOnly() const override { return "Only to read. The other tabs edit it"; }
    SourceView* view() const override { return view_; }

protected:
    bool look() override {
        shown_.reset();
        return true;
    }
    void fill(bool) override {
        const QString file = place_.catalog->file;
        const QByteArray data = files::read(file).value_or(QByteArray());
        if (shown_ == data) return;
        shown_ = data;
        int first = 1;
        bool utf8;
        const QByteArray text = edits::entryText(data, program().id, &first);
        const Listing l = text.isEmpty() ? Listing() : Listing::yaml(decoded(text, &utf8), first);
        view_->show(paths::name(file), l.lines.isEmpty() ? "This program is no longer in the file" : text::count(l.lines.size(), "line", "lines"), l);
    }

private:
    SourceView* view_;
    std::optional<QByteArray> shown_;   // the file that it shows a part of
};

}  // namespace

QList<Page*> allPages() {
    return {new AboutPage, new InstructionsPage, new SourcePage, new PresetPage, new RelatedPage, new ManualPage, new SetupPage, new RawPage};
}
