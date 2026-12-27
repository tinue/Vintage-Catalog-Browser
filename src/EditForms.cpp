#include "EditForms.hpp"

#include <QApplication>
#include <QBuffer>
#include <QCheckBox>
#include <QClipboard>
#include <QComboBox>
#include <QDir>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QGridLayout>
#include <QKeyEvent>
#include <QLineEdit>
#include <QMimeData>
#include <QPlainTextEdit>
#include <QRegularExpression>
#include <QResizeEvent>
#include <QStyle>
#include <QTextDocument>
#include <QTimer>
#include <QUrl>

#include "Paths.hpp"
#include "Pictures.hpp"
#include "Preset.hpp"
#include "Text.hpp"
#include "TextFile.hpp"
#include "Theme.hpp"
#include "Widgets.hpp"

using edits::Change;

static constexpr int kWidth = 120;        // of a line in the catalog
static constexpr int kTagline = 80;
static constexpr int kNarrow = 480;       // below it a step takes two rows
static constexpr auto kSources = "Programs (*.bas *.asm *.bin *.bbin *.bbas);;All files (*)";
static constexpr auto kMarkdown = "Markdown (*.md)";
static constexpr auto kPapers = "Documents (*.pdf *.md *.txt *.png *.jpg *.jpeg)";

namespace {

// ── Parts ─────────────────────────────────────────────────────────────────

QLineEdit* lineEdit(const QString& name, const QString& text, bool mono = false) {
    auto* e = new QLineEdit(text);
    e->setAccessibleName(name);
    if (mono) e->setFont(theme::mono(12));
    e->setMinimumHeight(26);
    e->setTextMargins(5, 0, 5, 0);
    e->setMinimumWidth(60);
    e->setCursorPosition(0);
    return e;
}

QComboBox* choice(const QString& name, int letters = 6) {
    auto* b = new QComboBox;
    b->setAccessibleName(name);
    b->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    b->setMinimumContentsLength(letters);
    return b;
}

// "All editions" or "This edition"; the data is the ID of the variant.
QComboBox* scope(const QString& edition, const QString& now) {
    auto* b = choice("For", 9);
    b->addItem("All editions", QString());
    b->addItem("This edition", edition);
    b->setCurrentIndex(b->findData(now));
    return b;
}

QPushButton* small(const QString& sign, const QString& name) {
    auto* b = button(sign, "square");
    b->setAccessibleName(name);
    b->setToolTip(name);
    return b;
}

void setWrong(QWidget* w, bool on) { theme::set(w, "bad", on); }

QVBoxLayout* column(QWidget* w = nullptr, int spacing = 3) {
    auto* v = w ? new QVBoxLayout(w) : new QVBoxLayout;
    v->setContentsMargins(0, 0, 0, 0);
    v->setSpacing(spacing);
    return v;
}

QHBoxLayout* row(int spacing = 6) {
    auto* h = new QHBoxLayout;
    h->setContentsMargins(0, 0, 0, 0);
    h->setSpacing(spacing);
    return h;
}

QVBoxLayout* titled(const QString& title, QWidget* w) {
    auto* v = column();
    v->addWidget(fieldName(title));
    v->addWidget(w);
    return v;
}

QLabel* hint(const QString& text) { return label("small", theme::body(12), text); }

// The text as it was typed: toPlainText would turn special spaces into plain ones.
QString typed(const QPlainTextEdit* e) {
    QString s = e->document()->toRawText();
    return s.replace(QChar(QChar::ParagraphSeparator), '\n').replace(QChar(QChar::LineSeparator), '\n');
}

// A text field with its name above, and below it a hint or what is wrong.
class Field : public QWidget {
public:
    // `rows`: 0 for one line.
    Field(const QString& title, const QString& text, int rows, std::function<void()> edited) {
        auto* v = column(this);
        v->addWidget(fieldName(title));
        if (rows) {
            area_ = new QPlainTextEdit(text);
            area_->setObjectName("area");
            area_->setAccessibleName(title);
            area_->setFont(theme::body(13));
            area_->setTabChangesFocus(true);
            area_->setFixedHeight(QFontMetrics(area_->font()).lineSpacing() * rows + 20);
            v->addWidget(area_);
            connect(area_, &QPlainTextEdit::textChanged, this, edited);
        } else {
            line_ = lineEdit(title, text);
            v->addWidget(line_);
            connect(line_, &QLineEdit::textChanged, this, edited);
        }
        hint_ = ::hint({});
        hint_->hide();
        v->addWidget(hint_);
        v->addStretch();
    }
    QString text() const { return area_ ? typed(area_) : line_->text(); }
    QWidget* editor() const { return area_ ? static_cast<QWidget*>(area_) : line_; }
    void setText(const QString& s) { area_ ? area_->setPlainText(s) : line_->setText(s); }
    void setPlaceholder(const QString& s) { area_ ? area_->setPlaceholderText(s) : line_->setPlaceholderText(s); }
    void setHint(const QString& s) {
        help_ = s;
        tell(wrong_);
    }
    // True if nothing is wrong.
    bool tell(const QString& wrong) {
        wrong_ = wrong;
        hint_->setObjectName(wrong.isEmpty() ? "small" : "wrong");
        hint_->setText(wrong.isEmpty() ? help_ : wrong);
        hint_->style()->unpolish(hint_);
        hint_->style()->polish(hint_);
        hint_->setVisible(!hint_->text().isEmpty());
        setWrong(editor(), !wrong.isEmpty());
        return wrong.isEmpty();
    }

private:
    QLineEdit* line_ = nullptr;
    QPlainTextEdit* area_ = nullptr;
    QLabel* hint_;
    QString help_, wrong_;
};

QString wrongTagline(const QString& s, bool needed) {
    const QString t = edits::line(s);
    return t.isEmpty() ? (needed ? "One line that says what it is." : "")
           : t.size() > kTagline ? "At most 80 characters."
           : t.endsWith('.')     ? "No full stop at the end."
                                 : "";
}

QString wrongLanguages(const QString& s) {
    for (const QString& l : edits::split(s))
        if (text::languageCode(l).isEmpty()) return QString("“%1” is not a language. For example English, German").arg(l);
    return {};
}

QStringList languageCodes(const QString& s) {
    QStringList all;
    for (const QString& l : edits::split(s)) all += text::languageCode(l);
    all.removeDuplicates();
    return all;
}

// ── About ─────────────────────────────────────────────────────────────────

class AboutForm : public Form {
public:
    explicit AboutForm(const Place& place) : Form(About, place) {
        const Program& p = program();
        const Variant& v = edition();
        auto* rows = column(nullptr, 14);
        auto* all = new QGridLayout;
        auto* only = new QGridLayout;
        const auto heading = [](QGridLayout* g, const QString& s) {
            auto* w = new QWidget;
            auto* c = column(w, 4);
            QLabel* l = label("", theme::body(14, QFont::DemiBold), s);
            l->setTextFormat(Qt::PlainText);
            c->addWidget(l);
            c->addWidget(rule());
            g->addWidget(w, 0, 0, 1, 2);
        };
        for (QGridLayout* g : {all, only}) {
            g->setContentsMargins(0, 0, 0, 0);
            g->setHorizontalSpacing(12);
            g->setVerticalSpacing(10);
            g->setColumnStretch(0, 1);
            g->setColumnStretch(1, 1);
        }
        if (!single()) {
            heading(all, "All editions");
            heading(only, "Only " + v.name);
        }
        const auto add = [&](QGridLayout* g, const QString& title, const QString& text, int lines = 0) {
            auto* f = new Field(title, text, lines, [this] { edited(); });
            put(g, f, lines);
            return f;
        };
        name_ = add(all, "Name", p.name, 0);
        wide(all, name_);
        tagline_ = add(all, "Tagline", p.tagline);
        wide(all, tagline_);
        abstract_ = add(all, "Description", edits::joined(p.abstract), 4);
        abstract_->setHint("One paragraph. Markdown");
        details_ = add(all, "Details", edits::joined(p.details), 6);
        details_->setHint("Markdown");
        category_ = choice("Category", 10);
        for (const Category& c : place.catalog->categories) category_->addItem(c.heading, c.id);
        category_->setCurrentIndex(category_->findData(p.category));
        connect(category_, &QComboBox::currentIndexChanged, this, [this] { edited(); });
        auto* categoryBox = new QWidget;
        auto* c = column(categoryBox);
        c->addWidget(fieldName("Category"));
        c->addWidget(category_);
        c->addStretch();
        put(all, categoryBox, 0);
        if (!single()) {
            editionName_ = add(only, "Name of the edition", v.name);
            editionTagline_ = add(only, "Tagline of the edition", v.tagline);
            editionDetails_ = add(only, "Details of the edition", edits::joined(v.details), 4);
            editionDetails_->setHint("Markdown");
        }
        const auto either = [&](const char* key) { return owner(key).isEmpty() ? all : only; };
        authors_ = add(either("authors"), "Authors", v.authors.join(", "));
        authors_->setPlaceholder("Names, with commas");
        language_ = add(either("language"), "Language", text::languages(v.language, ", "));
        language_->setPlaceholder("English, German");
        source_ = add(either("source"), "From", v.source);
        source_->setPlaceholder("https://…");
        rights_ = add(either("rights"), "Rights", v.rights);
        problem_ = add(single() ? all : only, "Known problem", v.knownProblem);
        wide(single() ? all : only, problem_);
        addPictures(rows);
        rows->addLayout(all);
        if (!single()) rows->addLayout(only);
        rows->addStretch();
        area_ = scrolled(rows);
        qApp->installEventFilter(this);   // the text fields take the key for Paste before anybody else
        count();
        started();
    }
    void takeFocus() override { name_->editor()->setFocus(); }
    Result result() const override {
        const Program& p = program();
        const Variant& v = edition();
        const QString own = v.id;
        Result r;
        const auto line = [&](Field* f, const QString& before, const QString& variant, const char* key) {
            if (f && f->text() != before) r.changes += change(variant, key, edits::text(f->text()));
        };
        const auto prose = [&](Field* f, const QString& before, const QString& variant, const char* key) {
            if (!f || f->text() == edits::joined(before)) return;
            const int indent = variant.isEmpty() ? 6 : 10;
            r.changes += change(variant, key, edits::verbatim(edits::wrapped(f->text(), kWidth - indent)));
        };
        line(name_, p.name, {}, "name");
        line(tagline_, p.tagline, {}, "tagline");
        prose(abstract_, p.abstract, {}, "abstract");
        prose(details_, p.details, {}, "details");
        if (category_->currentData().toString() != p.category) r.changes += change({}, "category", edits::text(category_->currentData().toString()));
        if (!single()) {
            line(editionName_, v.name, own, "name");
            line(editionTagline_, v.tagline, own, "tagline");
            prose(editionDetails_, v.details, own, "details");
        }
        if (authors_->text() != v.authors.join(", ")) r.changes += change(owner("authors"), "authors", edits::list(edits::split(authors_->text())));
        if (language_->text() != text::languages(v.language, ", "))
            r.changes += change(owner("language"), "language", edits::list(languageCodes(language_->text())));
        line(source_, v.source, owner("source"), "source");
        line(rights_, v.rights, owner("rights"), "rights");
        line(problem_, v.knownProblem, own, "known-problem");
        const QStringList files = pictureFiles();
        const auto pictures = [&](const QString& variant, const QList<Picture>& before) {
            QList<Picture> now;
            for (qsizetype i = 0; i < shots_.size(); ++i)
                if (shots_[i].variant == variant) now += Picture{files[i], shots_[i].caption};
            if (now != before) r.changes += change(variant, "screenshots", edits::pictures(now));
        };
        if (!single()) pictures(own, v.screenshots);
        pictures({}, p.screenshots);
        for (qsizetype i = 0; i < shots_.size(); ++i) {
            if (shots_[i].pasted.isNull()) continue;
            QBuffer png;
            shots_[i].pasted.save(&png, "PNG");
            r.pictures += NewFile{place_.catalog->path(files[i]), png.data()};
        }
        return r;
    }

protected:
    QStringList state() const override {
        QStringList s{category_->currentData().toString()};
        for (const Field* f : {name_, tagline_, abstract_, details_, editionName_, editionTagline_, editionDetails_, authors_, language_, source_, rights_, problem_})
            s += f ? f->text() : QString();
        const QStringList files = pictureFiles();
        for (qsizetype i = 0; i < shots_.size(); ++i) s += {files[i], shots_[i].caption, shots_[i].variant};
        return s;
    }
    bool eventFilter(QObject* o, QEvent* e) override {
        auto* w = e->type() == QEvent::KeyPress ? qobject_cast<QWidget*>(o) : nullptr;
        if (!w || !isAncestorOf(w) || !static_cast<QKeyEvent*>(e)->matches(QKeySequence::Paste)) return Form::eventFilter(o, e);
        const Copied c = copied();
        const bool typing = qobject_cast<QLineEdit*>(w) || qobject_cast<QPlainTextEdit*>(w);
        // The emulator copies the text of its display too; that is not what is meant here. With other programs it is.
        if (c.picture.isNull() || (typing && c.text && !c.screen)) return Form::eventFilter(o, e);
        paste(c.picture);
        return true;
    }
    bool check() override {
        count();
        bool ok = name_->tell(name_->text().trimmed().isEmpty() ? "A program needs a name." : "");
        ok &= tagline_->tell(tagline_->text() == program().tagline ? "" : wrongTagline(tagline_->text(), true));
        ok &= abstract_->tell(abstract_->text().trimmed().isEmpty() ? "One paragraph that says what it is." : "");
        if (editionName_) {
            ok &= editionName_->tell(editionName_->text().trimmed().isEmpty() ? "An edition needs a name." : "");
            ok &= editionTagline_->tell(editionTagline_->text() == edition().tagline ? "" : wrongTagline(editionTagline_->text(), false));
        }
        ok &= language_->tell(language_->text() == text::languages(edition().language, ", ") ? "" : wrongLanguages(language_->text()));
        const QString from = source_->text().trimmed();
        ok &= source_->tell(from.isEmpty() || from == edition().source || edits::isUrl(from) ? "" : "A web address, starting with https://");
        for (qsizetype i = 0; i < shots_.size(); ++i) {
            const bool caption = !edits::line(shots_[i].caption).isEmpty();
            setWrong(cards_[i].caption, !caption);
            cards_[i].wrong->setVisible(!caption);
            ok &= caption;
        }
        return ok;
    }

private:
    // ── Screenshots ──
    struct Shot {
        QString file, caption, variant;
        QImage pasted;   // if it has no file yet
    };
    struct Card {
        QLineEdit* caption;
        QLabel* wrong;
    };
    struct Copied {
        QImage picture;
        bool screen = false, text = false;   // from Copy Screen; there is text too
    };

    static Copied copied() {
        Copied c;
        const QMimeData* m = QApplication::clipboard()->mimeData();
        if (!m) return c;
        c.text = m->hasText();
        // With a file, the picture on the clipboard may be just its icon.
        if (const QUrl u = m->urls().value(0); u.isLocalFile()) c.picture = QImage(u.toLocalFile());
        else if (m->hasImage()) c.picture = qvariant_cast<QImage>(m->imageData());
        if (const QImage dots = pictures::fromCopyScreen(c.picture); !dots.isNull()) {
            c.picture = dots;
            c.screen = true;
        }
        return c;
    }

    void addPictures(QVBoxLayout* rows) {
        if (!single())
            for (const Picture& p : edition().screenshots) shots_ += Shot{p.file, p.caption, edition().id, {}};
        for (const Picture& p : program().screenshots) shots_ += Shot{p.file, p.caption, {}, {}};
        auto* box = column(nullptr, 6);
        box->addWidget(fieldName("Screenshots"));
        list_ = column(nullptr, 6);
        box->addLayout(list_);
        auto* add = button("Paste screenshot");
        auto* line = row(10);
        line->addWidget(add);
        pasteHint_ = hint({});
        line->addWidget(pasteHint_, 1);
        box->addLayout(line);
        rows->addLayout(box);
        connect(add, &QPushButton::clicked, this, [this] {
            if (const Copied c = copied(); !c.picture.isNull()) paste(c.picture);
            else tellPaste("There is no picture on the clipboard. In Calc-U-1600, choose Edit > Copy Screen.", true);
        });
        rebuild();
    }

    void tellPaste(const QString& s, bool wrong) {
        pasteHint_->setObjectName(wrong ? "wrong" : "small");
        pasteHint_->setText(s);
        pasteHint_->style()->unpolish(pasteHint_);
        pasteHint_->style()->polish(pasteHint_);
    }

    void paste(const QImage& picture) {
        shots_ += Shot{{}, {}, single() ? QString() : edition().id, picture};
        rebuild();
        edited();
        // Once the new card is shown and has its place
        QTimer::singleShot(0, this, [this] {
            if (cards_.isEmpty()) return;
            cards_.last().caption->setFocus();
            area_->ensureWidgetVisible(cards_.last().caption);
        });
    }

    // The file of each one. A new one lies beside the other pictures, else in `img` beside the program.
    QStringList pictureFiles() const {
        QString folder, name = program().id;
        for (const Step& s : edition().load)
            if (s.isFile()) {
                static const QRegularExpression suffix("\\.[^./]*$");
                name = paths::name(s.text).remove(suffix);
                folder = s.text.left(s.text.lastIndexOf('/') + 1);
                break;
            }
        folder += "img/";
        if (const auto there = edition().screenshots + program().screenshots; !there.isEmpty())
            folder = there[0].file.left(there[0].file.lastIndexOf('/') + 1);
        QStringList all;
        int n = 1;
        for (const Shot& s : shots_) {
            QString file = s.file;
            while (file.isEmpty()) {
                const QString next = folder + name + (n > 1 ? QString("-%1").arg(n) : QString()) + ".png";
                ++n;
                if (!QFileInfo::exists(place_.catalog->path(next))) file = next;
            }
            all += file;
        }
        return all;
    }

    void rebuild() {
        clearLayout(list_);
        cards_.clear();
        tellPaste("Or press " + QKeySequence(QKeySequence::Paste).toString(QKeySequence::NativeText) +
                      (shots_.size() > 1 ? ". The first one stands for the program" : ""), false);
        const QStringList files = pictureFiles();
        for (qsizetype i = 0; i < shots_.size(); ++i) {
            const Shot& s = shots_[i];
            auto* box = new QFrame;
            box->setObjectName("card");
            auto* all = column(box, 6);
            all->setContentsMargins(10, 8, 10, 10);
            auto* h = row(10);
            all->addLayout(h);
            const QString path = place_.catalog->path(s.file);
            const bool there = !s.pasted.isNull() || PictureView::there(path);
            if (there) {
                auto* view = s.pasted.isNull() ? new PictureView(path, s.caption, 110, edition().needs.machines)
                                                 : new PictureView(s.pasted, s.caption, 110, edition().needs.machines);
                view->setFixedWidth(172);   // a display with whole dots
                h->addWidget(view, 0, Qt::AlignTop);
            }
            auto* v = column(nullptr, 4);
            Card c{lineEdit("Caption", s.caption), label("wrong", theme::body(12), "It needs a caption.")};
            c.caption->setPlaceholderText("What it shows");
            c.wrong->hide();
            v->addLayout(titled("Caption", c.caption));
            v->addWidget(c.wrong);
            auto* line = row();
            QLabel* name = hint(paths::name(files[i]) + (!s.pasted.isNull() ? " (new)" : there ? "" : " (missing)"));
            name->setTextFormat(Qt::PlainText);
            line->addWidget(name, 1);
            if (!single()) {
                auto* w = scope(edition().id, s.variant);
                line->addWidget(w);
                connect(w, &QComboBox::activated, this, [this, i, w] {
                    shots_[i].variant = w->currentData().toString();
                    edited();
                });
            }
            auto* up = small("↑", "Move up");
            auto* remove = small("×", "Remove from the catalog");
            up->setEnabled(i > 0);
            line->addWidget(up);
            line->addWidget(remove);
            v->addStretch();
            h->addLayout(v, 1);
            all->addLayout(line);
            connect(c.caption, &QLineEdit::textChanged, this, [this, i](const QString& t) {
                shots_[i].caption = t;
                edited();
            });
            connect(up, &QPushButton::clicked, this, [this, i] {
                shots_.move(i, i - 1);
                rebuild();
                edited();
            });
            connect(remove, &QPushButton::clicked, this, [this, i] {
                shots_.remove(i);
                rebuild();
                edited();
            });
            cards_ += c;
            list_->addWidget(box);
        }
    }

    QList<Shot> shots_;
    QList<Card> cards_;
    QVBoxLayout* list_;
    QLabel* pasteHint_;
    QScrollArea* area_ = nullptr;

    // ── Fields ──
    // Two columns; a field with several lines takes both.
    static void put(QGridLayout* g, QWidget* w, int lines) {
        int r = qMax(0, g->rowCount() - 1), c = 0;
        while (g->itemAtPosition(r, 0) && (g->itemAtPosition(r, 1) || lines)) ++r;
        if (g->itemAtPosition(r, 0)) c = 1;
        g->addWidget(w, r, c, 1, lines ? 2 : 1);
    }
    static void wide(QGridLayout* g, QWidget* w) {
        g->removeWidget(w);
        put(g, w, 1);
    }
    void count() { tagline_->setHint(QString("%1 of %2 characters").arg(edits::line(tagline_->text()).size()).arg(kTagline)); }

    Field *name_, *tagline_, *abstract_, *details_, *editionName_ = nullptr, *editionTagline_ = nullptr, *editionDetails_ = nullptr;
    Field *authors_, *language_, *source_, *rights_, *problem_;
    QComboBox* category_;
};

// ── The text of the instructions or of the source ─────────────────────────

class TextForm : public Form {
public:
    TextForm(Kind kind, const Place& place) : Form(kind, place) {
        const Variant& v = edition();
        const bool source = kind != Instructions;   // or a preset
        const QString named = v.instructions.isEmpty() ? program().instructions : v.instructions;
        fresh_ = !source && named.isEmpty();
        if (!fresh_) path_ = source ? place.source->file : place.catalog->path(named);
        auto* rows = column(this, 10);
        rows->setContentsMargins(0, 12, 0, 12);
        if (fresh_) {
            // Beside the program, under its name
            QString beside = program().id;
            for (const Step& s : v.load)
                if (s.isFile()) {
                    beside = s.text;
                    break;
                }
            static const QRegularExpression suffix("\\.[^./]*$");
            auto* top = row(12);
            name_ = lineEdit("New file", beside.remove(suffix) + ".md", true);
            top->addLayout(titled("New file", name_), 1);
            connect(name_, &QLineEdit::textChanged, this, [this] { edited(); });
            if (!single()) {
                scope_ = scope(v.id, v.id);
                top->addLayout(titled("For", scope_));
                connect(scope_, &QComboBox::currentIndexChanged, this, [this] { edited(); });
            }
            rows->addLayout(top);
        } else {
            file_ = TextFile::read(path_);
            auto* top = row(10);
            QLabel* name = label("", theme::mono(13, QFont::DemiBold), paths::name(path_));
            top->addWidget(name);
            const int n = users();
            top->addWidget(hint((source ? "Plain text" : "Markdown") + (n > 1 ? QString(". %1 editions use this file").arg(n) : QString())), 1);
            rows->addLayout(top);
        }
        text_ = new QPlainTextEdit;
        text_->setObjectName("area");
        text_->setAccessibleName(kind == Preset ? "Preset" : source ? "Source" : "Instructions");
        text_->setFont(theme::mono(13));
        text_->setLineWrapMode(source ? QPlainTextEdit::NoWrap : QPlainTextEdit::WidgetWidth);
        text_->setPlainText(file_.text);
        text_->setTabStopDistance(8 * QFontMetricsF(text_->font()).horizontalAdvance(' '));
        if (!source) text_->setPlaceholderText("# " + program().name + "\n\nWhat to do once the program runs: goal, keys, screens.");
        shown_ = typed(text_);
        connect(text_, &QPlainTextEdit::textChanged, this, [this] { edited(); });
        rows->addWidget(text_, 1);
        wrong_ = label("wrong", theme::body(12));
        wrong_->hide();
        rows->addWidget(wrong_);
        started();
    }
    void takeFocus() override { text_->setFocus(); }
    Result result() const override {
        Result r;
        const QString s = typed(text_);
        if (!fresh_ && s == shown_) return r;
        r.fresh = fresh_;
        r.was = file_.bytes;
        r.data = file_.with(fresh_ && !s.endsWith('\n') ? s + '\n' : s);
        r.file = fresh_ ? place_.catalog->path(newName()) : path_;
        if (fresh_) r.changes += change(scope_ ? scope_->currentData().toString() : QString(), "instructions", edits::verbatim(newName()));
        return r;
    }

protected:
    QStringList state() const override {
        return {typed(text_), name_ ? name_->text() : QString(), scope_ ? scope_->currentData().toString() : QString()};
    }
    bool check() override {
        if (!fresh_) return true;
        QString why;
        const QFileInfo f(place_.catalog->path(newName()));
        if (!newName().endsWith(".md") || f.fileName().size() < 4) why = "The name must end in .md";
        else if (!edits::writable(newName())) why = "The catalog can't hold this name.";
        else if (f.exists()) why = "There is a file with this name already. Cancel, then link it.";
        else if (!f.dir().exists()) why = "There is no folder " + paths::shown(f.path());
        setWrong(name_, !why.isEmpty());
        if (why.isEmpty() && typed(text_).trimmed().isEmpty()) why = "Nothing written yet.";
        wrong_->setText(why);
        wrong_->setVisible(!why.isEmpty());
        return why.isEmpty();
    }

private:
    QString newName() const { return name_->text().trimmed(); }
    int users() const {
        int n = 0;
        for (const Program& p : place_.catalog->programs)
            for (const Variant& v : p.variants) {
                QStringList named = p.instructionsOf(v) + v.presets;
                for (const Step& s : v.load)
                    if (s.isFile()) named += s.text;
                n += std::any_of(named.begin(), named.end(), [&](const QString& s) { return place_.catalog->path(s) == path_; });
            }
        return n;
    }

    bool fresh_;
    QString path_, shown_;
    TextFile file_;
    QLineEdit* name_ = nullptr;
    QComboBox* scope_ = nullptr;
    QPlainTextEdit* text_;
    QLabel* wrong_;
};

// The address and start that a file says itself.
void fromHeader(const QString& file, QString* address, QString* start) {
    QFile f(file);
    if (!f.open(QIODevice::ReadOnly)) return;
    const preset::Header h = preset::header(f.read(64));
    if (!h.address) return;
    *address = edits::hex(h.address);
    *start = edits::hex(h.start);
}

// ── Which file ────────────────────────────────────────────────────────────

class LinkForm : public Form {
public:
    LinkForm(Kind kind, const Place& place) : Form(kind, place) {
        const Variant& v = edition();
        source_ = kind == SourceLink;
        auto* rows = column(nullptr, 12);
        rows->addWidget(label("", theme::body(14, QFont::DemiBold), source_ ? "The file that Launch loads" : "The file with the instructions"));
        if (source_) {
            step_ = place.source ? place.source->step : -1;
            if (step_ >= 0) before_ = v.load[step_].text;
        } else {
            variant_ = v.instructions.isEmpty() ? QString() : v.id;
            before_ = v.instructions.isEmpty() ? program().instructions : v.instructions;
        }
        auto* file = column();
        auto* fields = row();
        path_ = lineEdit("File", before_, true);
        path_->setPlaceholderText("Path, from the folder of the catalog");
        auto* pick = button("Choose…");
        fields->addWidget(path_, 1);
        fields->addWidget(pick);
        wrong_ = label("wrong", theme::body(12));
        wrong_->hide();
        file->addWidget(fieldName("File"));
        file->addLayout(fields);
        file->addWidget(wrong_);
        rows->addLayout(file);
        addresses_ = new QWidget;
        auto* two = new QHBoxLayout(addresses_);
        two->setContentsMargins(0, 0, 0, 0);
        two->setSpacing(12);
        const Step now = step_ >= 0 ? v.load[step_] : Step();
        address_ = new Field("Load address", edits::hex(now.address), 0, [this] { edited(); });
        start_ = new Field("Start address", edits::hex(now.start), 0, [this] { edited(); });
        start_->setHint("Empty: only loaded");
        addresses_->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Maximum);
        two->addWidget(address_);
        two->addWidget(start_);
        rows->addWidget(addresses_);
        info_ = label("", theme::body(13));
        rows->addWidget(info_);
        warning_ = label("warning", theme::body(13));
        rows->addWidget(warning_);
        if (!source_ && !before_.isEmpty()) {
            auto* off = row(12);
            auto* remove = button("Remove link");
            off->addWidget(remove);
            off->addWidget(hint("The file stays on the disk."), 1);
            rows->addLayout(off);
            connect(remove, &QPushButton::clicked, this, [this] {
                removed_ = true;
                emit saveNow();
                removed_ = false;   // still here: it could not be saved
            });
        }
        rows->addStretch();
        scrolled(rows);
        connect(path_, &QLineEdit::textChanged, this, [this] {
            if (this->kindOf() == Step::MachineCode && path() != before_) {
                QString address = address_->text(), start = start_->text();
                fromHeader(place_.catalog->path(path()), &address, &start);
                address_->setText(address);
                start_->setText(start);
            }
            explain();
            edited();
        });
        connect(pick, &QPushButton::clicked, this, [this] {
            if (const QString s = choose(path(), source_ ? kSources : kMarkdown); !s.isEmpty()) path_->setText(s);
        });
        explain();
        started();
    }
    void takeFocus() override { path_->setFocus(); }
    Result result() const override {
        Result r;
        if (!source_) {
            const QString s = removed_ ? QString() : path();
            if (s != before_) r.changes += change(variant_, "instructions", edits::verbatim(s));
            return r;
        }
        Variant v = edition();
        draft(&v);
        if (v.load == edition().load) return r;
        r.changes += change(v.id, "load", edits::steps(v.load));
        r.changes += change(v.id, "tested", {});   // these steps are not
        return r;
    }
    void draft(Variant* v) const override {
        if (!source_ || !kindOf()) return;
        Step s = step_ >= 0 && path() == before_ ? v->load[step_] : Step();
        s.kind = *kindOf();
        s.text = path();
        if (s.kind == Step::MachineCode) {
            s.address = edits::address(address_->text()).value_or(0);
            s.start = edits::address(start_->text());
        }
        if (step_ >= 0) v->load[step_] = s;
        else v->load.prepend(s);
    }

protected:
    QStringList state() const override { return {path_->text(), address_->text(), start_->text(), removed_ ? "removed" : ""}; }
    bool check() override {
        if (removed_) return true;
        const QString why = source_ && !kindOf()                       ? "Choose a .bas, .asm or .bin file."
                            : !source_ && !path().endsWith(".md")      ? "Choose a Markdown file, .md"
                                                                       : wrongFile(path(), before_);
        wrong_->setText(why);
        wrong_->setVisible(!why.isEmpty());
        setWrong(path_, !why.isEmpty());
        bool ok = why.isEmpty();
        if (source_ && kindOf() == Step::MachineCode) {
            ok &= address_->tell(edits::address(address_->text()) ? "" : "For example 0x4100");
            ok &= start_->tell(start_->text().trimmed().isEmpty() || edits::address(start_->text()) ? "" : "For example 0x4100");
        }
        return ok;
    }

private:
    QString path() const { return path_->text().trimmed(); }
    std::optional<Step::Kind> kindOf() const {
        return step_ >= 0 && path() == before_ ? std::optional(edition().load[step_].kind) : edits::kindOf(path());
    }
    void explain() {
        const auto kind = source_ ? kindOf() : std::nullopt;
        addresses_->setVisible(kind == Step::MachineCode);
        QStringList s;
        if (!source_) s += "This changes only which file the catalog names. Edit changes the text in the file.";
        if (kind == Step::Assembly)
            s += "Assembly. Launch sends this source to Calc-U-1600, which assembles it and starts it at its .entry. The addresses come from the source.";
        if (kind == Step::Basic) s += "BASIC. Launch loads this program.";
        if (kind == Step::MachineCode) s += "Machine code. It has no text to edit.";
        if (kind && step_ < 0) s += "It becomes the first step.";
        if (const qsizetype after = edition().load.size() - step_ - 1; kind && step_ >= 0 && after)
            s += after == 1 ? QString("The step after it stays as it is.") : QString("The %1 steps after it stay as they are.").arg(after);
        info_->setText(s.join("\n\n"));
        QString warn;
        if (kind == Step::Assembly)
            if (const TextFile t = TextFile::read(place_.catalog->path(path())); t.there) {
                static const QRegularExpression entry("^\\s*\\.entry", QRegularExpression::MultilineOption | QRegularExpression::CaseInsensitiveOption);
                static const QRegularExpression machine("^\\s*\\.machine", QRegularExpression::MultilineOption | QRegularExpression::CaseInsensitiveOption);
                if (!t.text.contains(entry)) warn = "This source has no .entry: Launch loads it, but does not start it.";
                if (!t.text.contains(machine)) warn += QString(warn.isEmpty() ? "" : " ") + "It has no .machine line: name the machine in Setup.";
            }
        warning_->setText(warn);
        warning_->setVisible(!warn.isEmpty());
    }

    bool source_, removed_ = false;
    int step_ = -1;              // that names the file; -1: there is none yet
    QString before_, variant_;   // whose instructions
    QLineEdit* path_;
    Field *address_, *start_;
    QWidget* addresses_;
    QLabel *wrong_, *info_, *warning_;
};

// ── Manuals ───────────────────────────────────────────────────────────────

class ManualForm : public Form {
    struct Paper {
        QString title, language, path, variant;
    };

public:
    explicit ManualForm(const Place& place) : Form(Manual, place) {
        const auto take = [&](const QList<Document>& l, const QString& variant) {
            for (const Document& d : l) {
                papers_.append({d.title, text::languages(d.language, ", "), d.url.isEmpty() ? d.file : d.url, variant});
                named_ += papers_.last().path;
            }
        };
        if (!single()) take(edition().documents, edition().id);
        take(program().documents, {});
        if (single()) take(edition().documents, {});
        if (papers_.isEmpty()) papers_.append({"Manual", {}, {}, {}});
        auto* rows = column(nullptr, 10);
        list_ = column(nullptr, 10);
        rows->addLayout(list_);
        auto* more = button("Add a manual");
        rows->addWidget(more, 0, Qt::AlignLeft);
        rows->addStretch();
        scrolled(rows);
        connect(more, &QPushButton::clicked, this, [this] {
            papers_.append({"Manual", {}, {}, {}});
            rebuild();
            cards_.last().path->setFocus();
            edited();
        });
        rebuild();
        started();
    }
    void takeFocus() override {
        if (!cards_.isEmpty()) (papers_[0].path.isEmpty() ? cards_[0].path : cards_[0].title)->setFocus();
    }
    Result result() const override {
        Result r;
        const auto of = [&](const QString& variant) {
            QList<Document> l;
            for (const Paper& p : papers_) {
                if (p.variant != variant) continue;
                Document d;
                (edits::isUrl(p.path.trimmed()) ? d.url : d.file) = p.path.trimmed();
                d.title = edits::line(p.title);
                d.language = languageCodes(p.language);
                l += d;
            }
            return edits::documents(l);
        };
        r.changes += change({}, "documents", of({}));
        if (!single()) r.changes += change(edition().id, "documents", of(edition().id));
        return r;
    }

protected:
    QStringList state() const override {
        QStringList s;
        for (const Paper& p : papers_) s += {p.title, p.language, p.path, p.variant};
        return s;
    }
    bool check() override {
        bool ok = true;
        for (qsizetype i = 0; i < papers_.size(); ++i) {
            const Paper& p = papers_[i];
            const QString path = p.path.trimmed();
            const bool web = path.contains("://"), title = !p.title.trimmed().isEmpty();
            const QString language = wrongLanguages(p.language);
            QString why = (web ? edits::isUrl(path) : edits::isPaper(path)) ? (web ? QString() : wrongFile(path, named_.contains(path) ? path : QString()))
                                                                            : "A .pdf, .md, .txt, .png or .jpg file, or a web address.";
            setWrong(cards_[i].title, !title);
            setWrong(cards_[i].language, !language.isEmpty());
            setWrong(cards_[i].path, !why.isEmpty());
            if (!title) why = "It needs a title.";
            else if (!language.isEmpty()) why = language;
            cards_[i].wrong->setText(why);
            cards_[i].wrong->setVisible(!why.isEmpty());
            ok &= why.isEmpty();
        }
        return ok;
    }

private:
    struct Card {
        QLineEdit *title, *language, *path;
        QLabel* wrong;
    };
    void rebuild() {
        clearLayout(list_);
        cards_.clear();
        for (qsizetype i = 0; i < papers_.size(); ++i) {
            const Paper& p = papers_[i];
            auto* box = new QFrame;
            box->setObjectName("card");
            auto* v = new QVBoxLayout(box);
            v->setContentsMargins(10, 8, 10, 10);
            v->setSpacing(6);
            Card c{lineEdit("Title", p.title), lineEdit("Language", p.language), lineEdit("File or web address", p.path, true), label("wrong", theme::body(12))};
            c.language->setPlaceholderText("English");
            c.path->setPlaceholderText("docs/manual.pdf or https://…");
            c.wrong->hide();
            auto* top = row(8);
            top->addLayout(titled("Title", c.title), 3);
            top->addLayout(titled("Language", c.language), 2);
            if (!single()) {
                auto* s = scope(edition().id, p.variant);
                top->addLayout(titled("For", s), 2);
                connect(s, &QComboBox::activated, this, [this, i, s] {
                    papers_[i].variant = s->currentData().toString();
                    edited();
                });
            }
            auto* up = small("↑", "Move up");
            auto* remove = small("×", "Remove from the catalog");
            up->setEnabled(i > 0);
            top->addWidget(up, 0, Qt::AlignBottom);
            top->addWidget(remove, 0, Qt::AlignBottom);
            auto* file = row();
            auto* pick = button("Choose…");
            file->addWidget(c.path, 1);
            file->addWidget(pick);
            v->addLayout(top);
            v->addWidget(fieldName("File or web address"));
            v->addLayout(file);
            v->addWidget(c.wrong);
            const auto bind = [this, i](QLineEdit* e, QString Paper::*field) {
                connect(e, &QLineEdit::textChanged, this, [this, i, field](const QString& s) {
                    papers_[i].*field = s;
                    edited();
                });
            };
            bind(c.title, &Paper::title);
            bind(c.language, &Paper::language);
            bind(c.path, &Paper::path);
            connect(up, &QPushButton::clicked, this, [this, i] {
                papers_.move(i, i - 1);
                rebuild();
                edited();
            });
            connect(remove, &QPushButton::clicked, this, [this, i] {
                papers_.remove(i);
                rebuild();
                edited();
            });
            connect(pick, &QPushButton::clicked, this, [this, e = c.path] {
                if (const QString s = choose(e->text(), kPapers); !s.isEmpty()) e->setText(s);
            });
            cards_ += c;
            list_->addWidget(box);
        }
    }

    QList<Paper> papers_;
    QStringList named_;   // that the catalog has now
    QVBoxLayout* list_;
    QList<Card> cards_;
};

// ── Setup ─────────────────────────────────────────────────────────────────

class SetupForm : public Form {
    // A step as it is typed.
    struct Draft {
        Step::Kind kind = Step::Type;
        QString text, address, start, mode = "run", as, machine, mem, mem1, mem2, defines;
        bool operator==(const Draft&) const = default;
        Draft() = default;
        explicit Draft(const Step& s)
            : kind(s.kind), text(s.text), address(edits::hex(s.address)), start(edits::hex(s.start)), mode(s.mode.isEmpty() ? "run" : s.mode), as(s.as),
              machine(s.machine), mem(s.mem), mem1(s.mem1), mem2(s.mem2), defines(edits::shown(s.defines)) {}
        // Only the keys of its kind.
        Step step() const {
            Step s;
            s.kind = kind;
            s.text = text.trimmed();
            if (kind == Step::MachineCode) {
                s.address = edits::address(address).value_or(0);
                s.start = edits::address(start);
            }
            if (kind == Step::Type) s.mode = mode;
            if (kind == Step::Store) s.as = as.trimmed();
            if (kind == Step::Assembly) {
                s.machine = machine.trimmed();
                s.mem = mem.trimmed();
                s.mem1 = mem1.trimmed();
                s.mem2 = mem2.trimmed();
                s.defines = edits::defines(defines).value_or(s.defines);
            }
            return s;
        }
        QStringList all() const { return {QString::number(kind), text, address, start, mode, as, machine, mem, mem1, mem2, defines}; }
    };

public:
    explicit SetupForm(const Place& place) : Form(Setup, place) {
        const Variant& v = edition();
        for (const Step& s : v.load) {
            steps_ += Draft(s);
            if (s.isFile()) named_ += s.text;
        }
        machines_ = v.needs.machines;
        presets_ = v.presets;
        named_ += v.presets;
        testedBefore_ = v.tested;
        auto* rows = column(nullptr, 14);

        auto* machines = column(nullptr, 5);
        machines->addWidget(fieldName("Machines"));
        auto* chips = new QWidget;
        chips_ = new FlowLayout(chips, 6);
        machines->addWidget(chips);
        machinesWrong_ = label("wrong", theme::body(12), "At least one machine.");
        machinesWrong_->hide();
        machines->addWidget(machinesWrong_);
        rows->addLayout(machines);

        auto* steps = column(nullptr, 5);
        steps->addWidget(fieldName("Steps"));
        stepRows_ = column(nullptr, 6);
        steps->addLayout(stepRows_);
        auto* more = row(10);
        auto* add = button("Add a step");
        stepsWrong_ = label("wrong", theme::body(12), "At least one step.");
        stepsWrong_->hide();
        more->addWidget(add);
        more->addWidget(stepsWrong_, 1);
        more->addStretch();
        steps->addLayout(more);
        rows->addLayout(steps);
        connect(add, &QPushButton::clicked, this, [this] {
            steps_ += Draft();
            rebuildSteps();
            lines_.last().text->setFocus();
            touched();
        });

        auto* hardware = new QGridLayout;
        hardware->setHorizontalSpacing(8);
        hardware->setVerticalSpacing(5);
        hardware->setColumnStretch(1, 1);
        hardware->setColumnStretch(2, 1);
        hardware->addWidget(fieldName("Needs"), 0, 1);
        hardware->addWidget(fieldName("Can also use"), 0, 2);
        const QStringList needs = edits::fields(v.needs), uses = edits::fields(v.optional);
        const char* const examples[] = {"KB in total", "CE-163F or 32 KB", "", "CE-150, CE-1600P", "", "", "One line for the reader"};
        for (int i = 0; i < edits::kHardware.size(); ++i) {
            const QString& name = edits::kHardware[i];
            QLabel* l = label("", theme::body(13), name);
            l->setWordWrap(false);
            hardware->addWidget(l, i + 1, 0);
            needs_ += lineEdit(name + ", needs", needs[i]);
            needs_[i]->setPlaceholderText(examples[i]);
            uses_ += lineEdit(name + ", can also use", uses[i]);
            hardware->addWidget(needs_[i], i + 1, 1);
            hardware->addWidget(uses_[i], i + 1, 2);
            connect(needs_[i], &QLineEdit::textChanged, this, [this] { touched(); });
            connect(uses_[i], &QLineEdit::textChanged, this, [this] { edited(); });
        }
        rows->addLayout(hardware);
        if (!single() && owner("requires").isEmpty()) rows->addWidget(hint("The editions without needs of their own share these machines and needs."));

        auto* presets = column(nullptr, 5);
        presets->addWidget(fieldName("Calc-U presets"));
        presetHint_ = hint("On the machine of a preset, Launch uses the preset in place of the steps.");
        presets->addWidget(presetHint_);
        presetRows_ = column(nullptr, 5);
        presets->addLayout(presetRows_);
        presetWrong_ = label("wrong", theme::body(12));
        presetWrong_->hide();
        presets->addWidget(presetWrong_);
        auto* addPreset = button("Add a preset");
        presets->addWidget(addPreset, 0, Qt::AlignLeft);
        rows->addLayout(presets);
        connect(addPreset, &QPushButton::clicked, this, [this] {
            presets_ += QString();
            rebuildPresets();
            presetLines_.last()->setFocus();
            touched();
        });

        auto* tested = column(nullptr, 5);
        tested->addWidget(fieldName("Started with these steps on"));
        auto* where = row(18);
        for (const auto& [value, name] : std::initializer_list<QPair<const char*, const char*>>{{"emulator", "the emulator"}, {"hardware", "hardware"}}) {
            auto* b = new QCheckBox(name);
            b->setProperty("value", value);
            b->setChecked(testedBefore_.contains(QLatin1String(value)));
            where->addWidget(b);
            tested_ += b;
            connect(b, &QCheckBox::clicked, this, [this] { edited(); });
        }
        where->addStretch();
        tested->addLayout(where);
        cleared_ = hint("Cleared, because steps or presets have changed. Tick it again after a test.");
        cleared_->hide();
        tested->addWidget(cleared_);
        rows->addLayout(tested);
        rows->addStretch();
        scrolled(rows);
        rebuildMachines();
        rebuildSteps();
        rebuildPresets();
        whatWasTested_ = launched();
        started();
    }
    void takeFocus() override { lines_.first().text->setFocus(); }
    void draft(Variant* v) const override {
        v->needs = hardware(needs_);
        v->needs.machines = machines_;
        v->load.clear();
        for (const Draft& d : steps_)
            if (!d.text.trimmed().isEmpty()) v->load += d.step();
        v->presets = presetsNamed();
    }
    Result result() const override {
        const Variant& now = edition();
        Variant v = now;
        draft(&v);
        Result r;
        if (v.needs != now.needs) r.changes += change(owner("requires"), "requires", edits::hardware(v.needs));
        if (const Hardware uses = hardware(uses_); uses != now.optional) r.changes += change(owner("optional"), "optional", edits::hardware(uses));
        if (v.load != now.load) r.changes += change(v.id, "load", edits::steps(v.load));
        if (v.presets != now.presets) r.changes += change(v.id, "presets", edits::list(v.presets));
        if (tested() != now.tested) r.changes += change(v.id, "tested", edits::list(tested()));
        return r;
    }

protected:
    QStringList state() const override { return launched() + QStringList{QString::number(presets_.size())} + presets_ + texts(uses_) + tested(); }
    bool check() override {
        machinesWrong_->setVisible(machines_.isEmpty());
        stepsWrong_->setVisible(steps_.isEmpty());
        bool ok = !machines_.isEmpty() && !steps_.isEmpty();
        for (QLineEdit* e : {needs_[0], uses_[0]}) {
            const bool good = e->text().trimmed().isEmpty() || edits::isMemory(e->text());
            setWrong(e, !good);
            e->setToolTip(good ? "" : "A number of KB");
            ok &= good;
        }
        for (qsizetype i = 0; i < steps_.size(); ++i) {
            const QString why = wrong(steps_[i]);
            setWrong(lines_[i].text, !why.isEmpty());
            lines_[i].wrong->setText(why);
            lines_[i].wrong->setVisible(!why.isEmpty());
            ok &= why.isEmpty();
        }
        QString why;
        for (qsizetype i = 0; i < presets_.size(); ++i) {
            const QString s = presets_[i].trimmed(), one = s.isEmpty() ? QString() : wrongFile(s, named_.contains(s) ? s : QString());
            setWrong(presetLines_[i], !one.isEmpty());
            if (why.isEmpty()) why = one;
        }
        presetWrong_->setText(why);
        presetWrong_->setVisible(!why.isEmpty());
        return ok && why.isEmpty();
    }
    void resizeEvent(QResizeEvent* e) override {
        Form::resizeEvent(e);
        if (narrow() != narrow_) QTimer::singleShot(0, this, [this] { if (narrow() != narrow_) rebuildSteps(); });
    }

private:
    struct Line {
        QLineEdit* text;
        QLabel* wrong;
        QPushButton *up, *down;
    };
    bool narrow() const { return width() < kNarrow; }
    static QStringList texts(const QList<QLineEdit*>& l) {
        QStringList s;
        for (const QLineEdit* e : l) s += e->text();
        return s;
    }
    static Hardware hardware(const QList<QLineEdit*>& l) { return edits::hardware(texts(l)); }
    QStringList presetsNamed() const {
        QStringList s;
        for (const QString& p : presets_)
            if (!p.trimmed().isEmpty()) s += p.trimmed();
        return s;
    }
    QStringList tested() const {
        QStringList s;
        for (const QCheckBox* b : tested_)
            if (b->isChecked()) s += b->property("value").toString();
        return s;
    }
    // What a test is about: the machines, the steps, the needs and the presets.
    QStringList launched() const {
        QStringList s = machines_ + texts(needs_);
        for (const Draft& d : steps_) s += d.all();
        return s + presetsNamed();
    }
    // Changed steps or presets are untested. As they were again, they are tested again.
    void touched() {
        const bool now = launched() != whatWasTested_;
        if (now != stepsChanged_) {
            stepsChanged_ = now;
            for (QCheckBox* b : tested_) b->setChecked(!now && testedBefore_.contains(b->property("value").toString()));
        }
        edited();
        cleared_->setVisible(stepsChanged_ && !testedBefore_.isEmpty() && tested().isEmpty());
    }
    QString wrong(const Draft& d) const {
        const QString s = d.text.trimmed();
        if (s.isEmpty()) return d.kind == Step::Type ? "What should be typed?" : d.kind == Step::Note ? "What do you do?" : "Choose a file.";
        if (d.kind == Step::Note) return {};
        if (d.kind == Step::Type) return edits::writable(s) ? "" : "The catalog can't hold a line with both kinds of quotes that starts like this.";
        if (d.kind == Step::Assembly && !s.endsWith(".asm")) return "An assembly source ends in .asm";
        if (const QString why = wrongFile(s, named_.contains(s) ? s : QString()); !why.isEmpty()) return why;
        if (d.kind == Step::MachineCode && !edits::address(d.address)) return "Code needs a load address, for example 0x4100.";
        if (d.kind == Step::MachineCode && !d.start.trimmed().isEmpty() && !edits::address(d.start)) return "The start address is not a hex number.";
        if (d.kind == Step::Assembly && !edits::defines(d.defines)) return "Constants look like NAME=1, OTHER=0x20";
        static const QRegularExpression onDrive("^(S[123]|X|Y):[^:/]+$");
        if (d.kind == Step::Store && !onDrive.match(d.as.trimmed()).hasMatch()) return "Under which name, for example S2:DW.CFG?";
        return {};
    }

    void rebuildMachines() {
        clearLayout(chips_);
        for (const QString& m : machines_) {
            auto* chip = new QFrame;
            chip->setObjectName("chip");
            auto* h = new QHBoxLayout(chip);
            h->setContentsMargins(9, 0, 3, 0);
            h->setSpacing(4);
            QLabel* name = label("", theme::body(13), m);
            name->setWordWrap(false);
            h->addWidget(name);
            auto* remove = button("×", "bare");
            remove->setAccessibleName("Remove " + m);
            remove->setToolTip("Remove " + m);
            h->addWidget(remove);
            chips_->addWidget(chip);
            connect(remove, &QPushButton::clicked, this, [this, m] {
                machines_.removeAll(m);
                rebuildMachines();
                touched();
            });
        }
        auto* add = choice("Add a machine", 8);
        add->addItem("Add…");
        for (const QString& m : edits::kMachines)
            if (!machines_.contains(m)) add->addItem(m);
        chips_->addWidget(add);
        connect(add, &QComboBox::activated, this, [this, add](int i) {
            if (!i) return;
            QStringList all;
            for (const QString& m : edits::kMachines)
                if (machines_.contains(m) || m == add->itemText(i)) all += m;
            machines_ = all;
            rebuildMachines();
            rebuildSteps();   // an assembly step has other fields for the PC-1600
            touched();
        });
    }

    void rebuildSteps() {
        narrow_ = narrow();
        clearLayout(stepRows_);
        lines_.clear();
        for (int i = 0; i < steps_.size(); ++i) {
            const Draft& d = steps_[i];
            const QString number = QString::number(i + 1);
            auto* box = new QWidget;
            auto* g = new QGridLayout(box);
            g->setContentsMargins(0, 0, 0, narrow_ ? 5 : 0);
            g->setHorizontalSpacing(6);
            g->setVerticalSpacing(5);
            QLabel* n = label("small", theme::body(13), number);
            n->setFixedWidth(18);
            n->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
            auto* kind = choice("Kind of step " + number, 9);
            for (int k = Step::Basic; k <= Step::Note; ++k) kind->addItem(stepName(Step::Kind(k)));
            kind->setCurrentIndex(d.kind);
            if (!narrow_) kind->setFixedWidth(132);
            const bool file = d.kind != Step::Type && d.kind != Step::Note;
            Line l;
            l.text = lineEdit("Step " + number, d.text, d.kind != Step::Note);
            l.text->setPlaceholderText(d.kind == Step::Type ? "RUN" : d.kind == Step::Note ? "Insert a formatted floppy disk" : "Path of the file");
            auto* what = row();
            what->addWidget(l.text, 1);
            if (file) {
                auto* pick = small("…", "Choose a file");
                what->addWidget(pick);
                connect(pick, &QPushButton::clicked, this, [this, i] {
                    const QString s = choose(steps_[i].text, kSources);
                    if (s.isEmpty()) return;
                    Draft& d = steps_[i];
                    d.text = s;
                    if (d.kind != Step::Store) d.kind = edits::kindOf(s).value_or(d.kind);
                    if (d.kind == Step::MachineCode) fromHeader(place_.catalog->path(s), &d.address, &d.start);
                    rebuildSteps();
                    touched();
                });
            }
            if (d.kind == Step::Type) {
                auto* mode = choice("Mode", 3);
                mode->addItem("RUN", "run");
                mode->addItem("PRO", "pro");
                mode->setCurrentIndex(mode->findData(d.mode));
                what->addWidget(mode);
                connect(mode, &QComboBox::activated, this, [this, i, mode] {
                    steps_[i].mode = mode->currentData().toString();
                    touched();
                });
            }
            auto* tools = row(3);
            l.up = small("↑", "Move up");
            l.down = small("↓", "Move down");
            auto* remove = small("×", "Remove the step");
            l.up->setEnabled(i > 0);
            l.down->setEnabled(i + 1 < steps_.size());
            for (QPushButton* b : {l.up, l.down, remove}) tools->addWidget(b);
            const auto move = [this, i](int by) {
                steps_.move(i, i + by);
                rebuildSteps();
                const Line& now = lines_[i + by];
                QPushButton* same = by < 0 ? now.up : now.down;   // to press it again
                (same->isEnabled() ? same : by < 0 ? now.down : now.up)->setFocus();
                touched();
            };
            connect(l.up, &QPushButton::clicked, this, [move] { move(-1); });
            connect(l.down, &QPushButton::clicked, this, [move] { move(1); });
            connect(remove, &QPushButton::clicked, this, [this, i] {
                steps_.remove(i);
                rebuildSteps();
                touched();
            });
            connect(kind, &QComboBox::activated, this, [this, i](int k) {
                steps_[i].kind = Step::Kind(k);
                rebuildSteps();
                lines_[i].text->setFocus();
                touched();
            });
            bind(l.text, i, &Draft::text);
            g->addWidget(n, 0, 0);
            g->addWidget(kind, 0, 1);
            int at = 1;
            if (narrow_) {
                g->addLayout(tools, 0, 2);
                g->addLayout(what, at++, 1, 1, 2);
                g->setColumnStretch(1, 1);
            } else {
                g->addLayout(what, 0, 2);
                g->addLayout(tools, 0, 3);
                g->setColumnStretch(2, 1);
            }
            const int from = narrow_ ? 1 : 2;
            if (QWidget* extra = extras(i)) g->addWidget(extra, at++, from, 1, narrow_ ? 2 : 1);
            l.wrong = label("wrong", theme::body(12));
            l.wrong->hide();
            g->addWidget(l.wrong, at, from, 1, narrow_ ? 2 : 1);
            lines_ += l;
            stepRows_->addWidget(box);
        }
    }
    void bind(QLineEdit* e, int i, QString Draft::*field) {
        connect(e, &QLineEdit::textChanged, this, [this, i, field](const QString& s) {
            steps_[i].*field = s;
            touched();
        });
    }
    // What a step has besides its text.
    QWidget* extras(int i) {
        const Draft& d = steps_[i];
        struct Extra {
            const char *name, *example;
            QString Draft::*field;
            int width;
        };
        QList<Extra> all;
        if (d.kind == Step::MachineCode) all = {{"Load at", "0x4100", &Draft::address, 92}, {"Start at", "not started", &Draft::start, 92}};
        else if (d.kind == Step::Store) all = {{"Name on the drive", "S2:DW.CFG", &Draft::as, 150}};
        else if (d.kind == Step::Assembly) {
            all = {{"Machine", "as in the source", &Draft::machine, 126}};
            const bool two = machines_.contains("PC-1600");
            if (two || !d.mem1.isEmpty() || !d.mem2.isEmpty()) all += {{"Slot 1", "", &Draft::mem1, 80}, {"Slot 2", "", &Draft::mem2, 80}};
            if (!two || !d.mem.isEmpty()) all += {"Module", "", &Draft::mem, 80};
            all += {"Constants", "NAME=1", &Draft::defines, 96};
        } else return nullptr;
        auto* w = new QWidget;
        auto* flow = new FlowLayout(w, 6);
        for (const Extra& x : all) {
            auto* pair = new QWidget;
            auto* h = new QHBoxLayout(pair);
            h->setContentsMargins(0, 0, 6, 0);
            h->setSpacing(6);
            QLabel* name = label("", theme::body(12), x.name);
            name->setWordWrap(false);
            auto* e = lineEdit(QString("%1, step %2").arg(x.name).arg(i + 1), d.*(x.field), true);
            e->setPlaceholderText(x.example);
            e->setFixedWidth(x.width);
            bind(e, i, x.field);
            h->addWidget(name);
            h->addWidget(e);
            flow->addWidget(pair);
        }
        return w;
    }

    void rebuildPresets() {
        clearLayout(presetRows_);
        presetLines_.clear();
        presetHint_->setVisible(!presets_.isEmpty());
        for (qsizetype i = 0; i < presets_.size(); ++i) {
            auto* box = new QWidget;
            auto* h = new QHBoxLayout(box);
            h->setContentsMargins(0, 0, 0, 0);
            h->setSpacing(6);
            auto* e = lineEdit("Preset", presets_[i], true);
            auto* pick = small("…", "Choose a file");
            auto* remove = small("×", "Remove the preset");
            h->addWidget(e, 1);
            h->addWidget(pick);
            h->addWidget(remove);
            presetLines_ += e;
            presetRows_->addWidget(box);
            connect(e, &QLineEdit::textChanged, this, [this, i](const QString& s) {
                presets_[i] = s;
                touched();
            });
            connect(pick, &QPushButton::clicked, this, [this, e] {
                if (const QString s = choose(e->text(), "Calc-U presets (*.pc*);;All files (*)"); !s.isEmpty()) e->setText(s);
            });
            connect(remove, &QPushButton::clicked, this, [this, i] {
                presets_.remove(i);
                rebuildPresets();
                touched();
            });
        }
    }

    QStringList machines_, presets_, testedBefore_, whatWasTested_;
    QStringList named_;   // the files the catalog has now
    QList<Draft> steps_;
    bool narrow_ = false, stepsChanged_ = false;
    FlowLayout* chips_;
    QVBoxLayout *stepRows_, *presetRows_;
    QList<Line> lines_;
    QList<QLineEdit*> needs_, uses_, presetLines_;
    QList<QCheckBox*> tested_;
    QLabel *machinesWrong_, *stepsWrong_, *presetHint_, *presetWrong_, *cleared_;
};

}  // namespace

// ── What all have ─────────────────────────────────────────────────────────

QString stepName(Step::Kind kind) {
    static const char* const names[] = {"Load BASIC", "Load code", "Assemble", "Copy to drive", "Type", "You do"};
    return names[kind];
}

Form::Form(Kind kind, const Place& place) : kind_(kind), place_(place) {}

Form* Form::create(Kind kind, const Place& place) {
    switch (kind) {
        case About: return new AboutForm(place);
        case Instructions:
        case Source:
        case Preset: return new TextForm(kind, place);
        case InstructionsLink:
        case SourceLink: return new LinkForm(kind, place);
        case Manual: return new ManualForm(place);
        case Setup: return new SetupForm(place);
    }
    return nullptr;
}

bool Form::complete() {
    tried_ = true;
    return check();
}

void Form::edited() {
    if (tried_) check();
    emit changed();
}

QScrollArea* Form::scrolled(QLayout* rows) {
    auto* outside = new QVBoxLayout(this);
    outside->setContentsMargins(0, 0, 0, 0);
    auto* area = new QScrollArea;
    area->setObjectName("about");
    area->setWidgetResizable(true);
    area->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    auto* inside = new QWidget;
    inside->setObjectName("inside");
    inside->setAttribute(Qt::WA_StyledBackground);
    rows->setContentsMargins(0, 12, 14, 12);
    inside->setLayout(rows);
    area->setWidget(inside);
    outside->addWidget(area);
    return area;
}

QString Form::wrongFile(const QString& typed, const QString& before) const {
    if (typed.isEmpty()) return "Choose a file.";
    if (typed == before) return {};
    if (typed.contains('\\')) return "A path has / between its parts.";
    if (!edits::writable(typed)) return "The catalog can't hold this name.";
    return QFileInfo(place_.catalog->path(typed)).isFile() ? "" : "There is no such file.";
}

QString Form::choose(const QString& now, const QString& what) {
    const QString file = now.isEmpty() || now.contains("://") ? QString() : place_.catalog->path(now);
    const QString folder = QFileInfo(file).dir().exists() && !file.isEmpty() ? file : QFileInfo(place_.catalog->file).path();
    const QString chosen = QFileDialog::getOpenFileName(this, "Choose a File", folder, what);
    return chosen.isEmpty() ? QString() : place_.catalog->named(chosen);
}
