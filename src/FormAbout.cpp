#include "FormParts.hpp"

#include <QApplication>
#include <QBuffer>
#include <QClipboard>
#include <QComboBox>
#include <QFileInfo>
#include <QGridLayout>
#include <QKeyEvent>
#include <QMimeData>
#include <QScrollArea>
#include <QTimer>
#include <QUrl>

#include "Format.hpp"
#include "Paths.hpp"
#include "Text.hpp"

using namespace forms;

namespace {

QString wrongTagline(const QString& s, bool needed) {
    const QString t = edits::line(s);
    return t.isEmpty() ? (needed ? "One line that says what it is." : "")
           : t.size() > format::kTagline ? QString("At most %1 characters.").arg(format::kTagline)
           : t.endsWith('.')     ? "No full stop at the end."
                                 : "";
}

class AboutForm : public Form {
public:
    explicit AboutForm(const Place& place) : Form(place) {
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
        version_ = add(either("version"), "Version", v.version);
        version_->setPlaceholder("1.0");
        year_ = add(either("year"), "Year", yearOf(v));
        year_->setPlaceholder("In which this version came out");
        language_ = add(either("language"), "Language", text::languages(v.language, ", "));
        language_->setPlaceholder("English, German");
        homepage_ = add(either("homepage"), "Homepage", v.homepage);
        homepage_->setPlaceholder("https://…");
        download_ = add(either("download"), "Download", v.download);
        download_->setPlaceholder("https://…");
        source_ = add(either("source"), "From", v.source);
        source_->setPlaceholder("Web address, magazine, book");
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
            r.changes += change(variant, key, edits::prose(f->text(), !variant.isEmpty()));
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
        line(version_, v.version, owner("version"), "version");
        if (const QString s = year_->text().trimmed(); s != yearOf(v))
            r.changes += change(owner("year"), "year", s.isEmpty() ? edits::Value() : edits::number(s.toInt()));
        if (language_->text() != text::languages(v.language, ", "))
            r.changes += change(owner("language"), "language", edits::list(languageCodes(language_->text())));
        line(homepage_, v.homepage, owner("homepage"), "homepage");
        line(download_, v.download, owner("download"), "download");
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
        for (const Field* f : {name_, tagline_, abstract_, details_, editionName_, editionTagline_, editionDetails_, authors_, version_, year_, language_, homepage_, download_, source_, rights_, problem_})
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
        const QString year = year_->text().trimmed();
        bool number = false;
        const int n = year.toInt(&number);
        ok &= year_->tell(year.isEmpty() || (number && format::isYear(n)) ? "" : "A year with four digits.");
        for (Field* f : {homepage_, download_}) {
            const QString to = f->text().trimmed();
            ok &= f->tell(to.isEmpty() || format::isUrl(to) ? "" : "A web address, starting with https://");
        }
        for (qsizetype i = 0; i < shots_.size(); ++i) {
            const bool caption = !edits::line(shots_[i].caption).isEmpty();
            setWrong(cards_[i].caption, !caption);
            cards_[i].wrong->setVisible(!caption);
            ok &= caption;
        }
        return ok;
    }

private:
    static QString yearOf(const Variant& v) { return v.year ? QString::number(v.year) : QString(); }

    bool calculators() const {
        const QStringList& all = edition().needs.machines;
        return std::all_of(all.begin(), all.end(), format::isCalculator);
    }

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
            else tellPaste(calculators() ? "There is no picture on the clipboard. In Calc-U-59, copy the paper of the printer."
                                         : "There is no picture on the clipboard. In Calc-U-1600, choose Edit > Copy Screen.", true);
        });
        rebuild();
    }

    void tellPaste(const QString& s, bool wrong) {
        theme::setStyle(pasteHint_, wrong ? "wrong" : "small");
        pasteHint_->setText(s);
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
        const QString beside = besideProgram(), name = paths::name(beside);
        QString folder = beside.chopped(name.size()) + "img/";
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
            Card c{lineEdit("Caption", s.caption), wrongLabel("It needs a caption.")};
            c.caption->setPlaceholderText("What it shows");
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
    void count() { tagline_->setHint(QString("%1 of %2 characters").arg(edits::line(tagline_->text()).size()).arg(format::kTagline)); }

    Field *name_, *tagline_, *abstract_, *details_, *editionName_ = nullptr, *editionTagline_ = nullptr, *editionDetails_ = nullptr;
    Field *authors_, *version_, *year_, *language_, *homepage_, *download_, *source_, *rights_, *problem_;
    QComboBox* category_;
};

}  // namespace

Form* forms::about(const Form::Place& place) { return new AboutForm(place); }
