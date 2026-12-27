#include "FormParts.hpp"

#include <QLineEdit>
#include <QRegularExpression>

#include "Format.hpp"
#include "Paths.hpp"
#include "Text.hpp"
#include "TextFile.hpp"

using namespace forms;

static constexpr auto kMarkdown = "Markdown (*.md)";

namespace {

class LinkForm : public Form {
public:
    LinkForm(Kind kind, const Place& place) : Form(place) {
        const Variant& v = edition();
        source_ = kind == SourceLink;
        auto* rows = column(nullptr, 12);
        rows->addWidget(label("", theme::body(14, QFont::DemiBold), source_ ? "The file that Launch loads" : "The file with the instructions"));
        if (source_) {
            step_ = place.source ? place.source->index : -1;
            if (step_ >= 0) before_ = v.load[step_].text;
        } else {
            variant_ = v.instructions.isEmpty() ? QString() : v.id;
            before_ = program().instructionsOf(v).value(0);
        }
        auto* file = column();
        auto* fields = row();
        path_ = lineEdit("File", before_, true);
        path_->setPlaceholderText("Path, from the folder of the catalog");
        auto* pick = button("Choose…");
        fields->addWidget(path_, 1);
        fields->addWidget(pick);
        wrong_ = wrongLabel();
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
        setWrong(path_, !why.isEmpty());
        bool ok = tell(wrong_, why);
        if (source_ && kindOf() == Step::MachineCode) {
            ok &= address_->tell(edits::address(address_->text()) ? "" : "For example 0x4100");
            ok &= start_->tell(start_->text().trimmed().isEmpty() || edits::address(start_->text()) ? "" : "For example 0x4100");
        }
        return ok;
    }

private:
    QString path() const { return path_->text().trimmed(); }
    std::optional<Step::Kind> kindOf() const {
        return step_ >= 0 && path() == before_ ? std::optional(edition().load[step_].kind) : format::kindOf(path());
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

}  // namespace

Form* forms::link(Form::Kind kind, const Form::Place& place) { return new LinkForm(kind, place); }
