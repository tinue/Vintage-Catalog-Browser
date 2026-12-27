#include "FormParts.hpp"

#include <QComboBox>
#include <QDir>
#include <QFileInfo>
#include <QLineEdit>

#include "Paths.hpp"
#include "Text.hpp"
#include "TextFile.hpp"

using namespace forms;

namespace {

class TextForm : public Form {
public:
    TextForm(Kind kind, const Place& place) : Form(place) {
        const Variant& v = edition();
        const bool source = kind != Instructions;   // or a preset
        const QString named = program().instructionsOf(v).value(0);
        fresh_ = !source && named.isEmpty();
        if (!fresh_) path_ = source ? place.source->file : place.catalog->path(named);
        auto* rows = column(this, 10);
        rows->setContentsMargins(0, 12, 0, 12);
        if (fresh_) {
            auto* top = row(12);
            name_ = lineEdit("New file", besideProgram() + ".md", true);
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
        wrong_ = wrongLabel();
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
        return tell(wrong_, why);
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

}  // namespace

Form* forms::text(Form::Kind kind, const Form::Place& place) { return new TextForm(kind, place); }
