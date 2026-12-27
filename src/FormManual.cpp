#include "FormParts.hpp"

#include <QComboBox>
#include <QLineEdit>

#include "Paths.hpp"
#include "Text.hpp"
#include "TextFile.hpp"

using namespace forms;

static constexpr auto kPapers = "Documents (*.pdf *.md *.txt *.png *.jpg *.jpeg)";

namespace {

class ManualForm : public Form {
    struct Paper {
        QString title, language, path, variant;
    };

public:
    explicit ManualForm(const Place& place) : Form(place) {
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
            ok &= tell(cards_[i].wrong, why);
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
            Card c{lineEdit("Title", p.title), lineEdit("Language", p.language), lineEdit("File or web address", p.path, true), wrongLabel()};
            c.language->setPlaceholderText("English");
            c.path->setPlaceholderText("docs/manual.pdf or https://…");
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

}  // namespace

Form* forms::manual(const Form::Place& place) { return new ManualForm(place); }
