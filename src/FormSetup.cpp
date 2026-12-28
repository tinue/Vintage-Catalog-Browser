#include "FormParts.hpp"

#include <QCheckBox>
#include <QComboBox>
#include <QGridLayout>
#include <QResizeEvent>
#include <QTimer>

#include "Format.hpp"
#include "Preset.hpp"

using namespace forms;

static constexpr int kNarrow = 480;   // below it a step takes two rows

namespace {

// Paths of files, one in each row, with buttons to choose, add and remove them.
class FileList : public QWidget {
public:
    struct Words {
        QString title, hint, name, add, remove, types;
    };
    using Choose = std::function<QString(const QString& now, const QString& types)>;
    FileList(const Words& words, const QStringList& files, Choose choose, std::function<void()> edited)
        : words_(words), files_(files), choose_(std::move(choose)), edited_(std::move(edited)) {
        auto* all = column(this, 5);
        all->addWidget(fieldName(words.title));
        hint_ = forms::hint(words.hint);
        all->addWidget(hint_);
        rows_ = column(nullptr, 5);
        all->addLayout(rows_);
        wrong_ = wrongLabel();
        all->addWidget(wrong_);
        auto* add = button(words.add);
        all->addWidget(add, 0, Qt::AlignLeft);
        connect(add, &QPushButton::clicked, this, [this] {
            files_ += QString();
            rebuild();
            lines_.last()->setFocus();
            edited_();
        });
        rebuild();
    }
    // With the rows that are still empty.
    const QStringList& typed() const { return files_; }
    QStringList named() const {
        QStringList s;
        for (const QString& f : files_)
            if (!f.trimmed().isEmpty()) s += f.trimmed();
        return s;
    }
    // Shows what is wrong. True if nothing is.
    bool check(const std::function<QString(const QString&)>& wrong) {
        QString why;
        for (qsizetype i = 0; i < files_.size(); ++i) {
            const QString s = files_[i].trimmed(), one = s.isEmpty() ? QString() : wrong(s);
            setWrong(lines_[i], !one.isEmpty());
            if (why.isEmpty()) why = one;
        }
        return tell(wrong_, why);
    }

private:
    void rebuild() {
        clearLayout(rows_);
        lines_.clear();
        hint_->setVisible(!files_.isEmpty());
        for (qsizetype i = 0; i < files_.size(); ++i) {
            auto* box = new QWidget;
            auto* h = new QHBoxLayout(box);
            h->setContentsMargins(0, 0, 0, 0);
            h->setSpacing(6);
            auto* e = lineEdit(words_.name, files_[i], true);
            auto* pick = small("…", "Choose a file");
            auto* remove = small("×", words_.remove);
            h->addWidget(e, 1);
            h->addWidget(pick);
            h->addWidget(remove);
            lines_ += e;
            rows_->addWidget(box);
            connect(e, &QLineEdit::textChanged, this, [this, i](const QString& s) {
                files_[i] = s;
                edited_();
            });
            connect(pick, &QPushButton::clicked, this, [this, e] {
                if (const QString s = choose_(e->text(), words_.types); !s.isEmpty()) e->setText(s);
            });
            connect(remove, &QPushButton::clicked, this, [this, i] {
                files_.remove(i);
                rebuild();
                edited_();
            });
        }
    }

    const Words words_;
    QStringList files_;
    Choose choose_;
    std::function<void()> edited_;
    QLabel *hint_, *wrong_;
    QVBoxLayout* rows_;
    QList<QLineEdit*> lines_;
};

class SetupForm : public Form {
    // A step as it is typed.
    struct Draft {
        Step::Kind kind = Step::Type;
        QString text, address, start, mode = "run", as, machine, mem, mem1, mem2, defines;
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
    explicit SetupForm(const Place& place) : Form(place) {
        const Variant& v = edition();
        for (const Step& s : v.load) {
            steps_ += Draft(s);
            if (s.isFile()) named_ += s.text;
        }
        machines_ = v.needs.machines;
        named_ += v.presets + v.sourceFiles + v.files;
        auto* rows = column(nullptr, 14);

        auto* machines = column(nullptr, 5);
        machines->addWidget(fieldName("Machines"));
        auto* chips = new QWidget;
        chips->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Fixed);   // a short form leaves room, which is not for it
        chips_ = new FlowLayout(chips, 6);
        machines->addWidget(chips);
        machinesWrong_ = wrongLabel("At least one machine.");
        machines->addWidget(machinesWrong_);
        rows->addLayout(machines);

        stepsBox_ = new QWidget;
        auto* steps = column(stepsBox_, 5);
        steps->addWidget(fieldName("Steps"));
        stepRows_ = column(nullptr, 6);
        steps->addLayout(stepRows_);
        auto* more = row(10);
        auto* add = button("Add a step");
        stepsWrong_ = wrongLabel("At least one step, or a preset.");
        more->addWidget(add);
        more->addWidget(stepsWrong_, 1);
        more->addStretch();
        steps->addLayout(more);
        rows->addWidget(stepsBox_);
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
        for (int i = 0; i < edits::kHardware.size(); ++i) {
            const QString& name = edits::kHardware[i];
            QLabel* l = label("", theme::body(13), name);
            l->setWordWrap(false);
            hardware->addWidget(l, i + 1, 0);
            names_ += l;
            needs_ += lineEdit(name + ", needs", needs[i]);
            needs_[i]->setPlaceholderText(kExamples[i]);
            uses_ += lineEdit(name + ", can also use", uses[i]);
            hardware->addWidget(needs_[i], i + 1, 1);
            hardware->addWidget(uses_[i], i + 1, 2);
            connect(needs_[i], &QLineEdit::textChanged, this, [this] { touched(); });
            connect(uses_[i], &QLineEdit::textChanged, this, [this] { edited(); });
        }
        rows->addLayout(hardware);
        if (!single() && owner("requires").isEmpty()) rows->addWidget(hint("The editions without needs of their own share these machines and needs."));

        const auto pick = [this](const QString& now, const QString& types) { return choose(now, types); };
        sources_ = new FileList({"Source files", "The files that are the program. Without any, they are the files of the steps.", "Source file", "Add a source file",
                                 "Remove the source file", "All files (*)"}, v.sourceFiles, pick, [this] { edited(); });
        rows->addWidget(sources_);
        presets_ = new FileList({"Calc-U presets", "Launch uses the preset for the machine. Steps are for machines that have none.", "Preset", "Add a preset",
                                 "Remove the preset", "Calc-U presets (*.pc* *.ti5*);;All files (*)"}, v.presets, pick, [this] { touched(); });
        rows->addWidget(presets_);
        files_ = new FileList({"Related files", "Whatever else belongs to it, such as a module definition that a preset names.", "Related file", "Add a related file",
                               "Remove the related file", "All files (*)"}, v.files, pick, [this] { edited(); });
        rows->addWidget(files_);

        auto* tested = column(nullptr, 5);
        tested->addWidget(fieldName("Started like this on"));
        auto* where = row(18);
        for (const char* value : format::kTested) {
            auto* b = new QCheckBox(qstrcmp(value, "emulator") == 0 ? "the emulator" : value);
            b->setProperty("value", value);
            b->setChecked(edition().tested.contains(QLatin1String(value)));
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
        whatWasTested_ = launched();
        started();
    }
    void takeFocus() override { (lines_.isEmpty() ? needs_[kSlot1] : lines_.first().text)->setFocus(); }
    void draft(Variant* v) const override {
        v->needs = hardware(needs_);
        v->needs.machines = machines_;
        v->load.clear();
        for (const Draft& d : steps_)
            if (!d.text.trimmed().isEmpty()) v->load += d.step();
        v->presets = presets_->named();
        v->sourceFiles = sources_->named();
        v->files = files_->named();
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
        if (v.sourceFiles != now.sourceFiles) r.changes += change(v.id, "source-files", edits::list(v.sourceFiles));
        if (v.files != now.files) r.changes += change(v.id, "files", edits::list(v.files));
        if (tested() != now.tested) r.changes += change(v.id, "tested", edits::list(tested()));
        return r;
    }

protected:
    QStringList state() const override {
        QStringList s = launched();
        for (const FileList* l : {presets_, sources_, files_}) s += QStringList{QString::number(l->typed().size())} + l->typed();
        return s + texts(uses_) + tested();
    }
    bool check() override {
        machinesWrong_->setVisible(machines_.isEmpty());
        const bool nothing = steps_.isEmpty() && presets_->named().isEmpty();
        stepsWrong_->setVisible(nothing);
        if (nothing) stepsBox_->show();
        bool ok = !machines_.isEmpty() && !nothing;
        for (QLineEdit* e : {needs_[0], uses_[0]}) {
            const bool good = e->text().trimmed().isEmpty() || edits::isMemory(e->text());
            setWrong(e, !good);
            e->setToolTip(good ? "" : "A number of KB");
            ok &= good;
        }
        for (qsizetype i = 0; i < steps_.size(); ++i) {
            const QString why = wrong(steps_[i]);
            setWrong(lines_[i].text, !why.isEmpty());
            ok &= tell(lines_[i].wrong, why);
        }
        for (FileList* l : {presets_, sources_, files_}) ok &= l->check([this](const QString& s) { return wrongFile(s, named_); });
        return ok;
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
        return s + presets_->named();
    }
    // Changed steps or presets are untested. As they were again, they are tested again.
    void touched() {
        const bool now = launched() != whatWasTested_;
        if (now != stepsChanged_) {
            stepsChanged_ = now;
            for (QCheckBox* b : tested_) b->setChecked(!now && edition().tested.contains(b->property("value").toString()));
        }
        edited();
        cleared_->setVisible(stepsChanged_ && !edition().tested.isEmpty() && tested().isEmpty());
    }
    QString wrong(const Draft& d) const {
        const QString s = d.text.trimmed();
        if (s.isEmpty()) return d.kind == Step::Type ? "What should be typed?" : d.kind == Step::Note ? "What do you do?" : "Choose a file.";
        if (d.kind == Step::Note) return {};
        if (d.kind == Step::Type) return edits::writable(s) ? "" : "The catalog can't hold a line with both kinds of quotes that starts like this.";
        if (d.kind == Step::Assembly && !s.endsWith(".asm")) return "An assembly source ends in .asm";
        if (const QString why = wrongFile(s, named_); !why.isEmpty()) return why;
        if (d.kind == Step::MachineCode && !edits::address(d.address)) return "Code needs a load address, for example 0x4100.";
        if (d.kind == Step::MachineCode && !d.start.trimmed().isEmpty() && !edits::address(d.start)) return "The start address is not a hex number.";
        if (d.kind == Step::Assembly && !edits::defines(d.defines)) return "Constants look like NAME=1, OTHER=0x20";
        if (d.kind == Step::Store && !format::isOnDrive(d.as.trimmed())) return "Under which name, for example S2:DW.CFG?";
        return {};
    }

    // A calculator has neither steps nor memory cards and drives. What the entry has all the same stays there.
    void showWhatFits() {
        const bool calculators = !machines_.isEmpty() && std::all_of(machines_.begin(), machines_.end(), format::isCalculator);
        stepsBox_->setVisible(!calculators || !steps_.isEmpty());
        for (int i = 0; i < needs_.size(); ++i) {
            const bool fits = !calculators || i == kSlot1 || i == kPrinter || i == kOther || !needs_[i]->text().isEmpty() || !uses_[i]->text().isEmpty();
            for (QWidget* w : {static_cast<QWidget*>(names_[i]), static_cast<QWidget*>(needs_[i]), static_cast<QWidget*>(uses_[i])}) w->setVisible(fits);
        }
        names_[kSlot1]->setText(calculators ? "Module" : edits::kHardware[kSlot1]);
        needs_[kSlot1]->setPlaceholderText(calculators ? "ML" : kExamples[kSlot1]);
        needs_[kPrinter]->setPlaceholderText(calculators ? "PC-100C" : kExamples[kPrinter]);
    }

    void rebuildMachines() {
        showWhatFits();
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
        for (const QString& m : format::kMachines)
            if (!machines_.contains(m)) add->addItem(m);
        chips_->addWidget(add);
        connect(add, &QComboBox::activated, this, [this, add](int i) {
            if (!i) return;
            QStringList all;
            for (const QString& m : format::kMachines)
                if (machines_.contains(m) || m == add->itemText(i)) all += m;
            machines_ = all;
            rebuildMachines();
            rebuildSteps();   // an assembly step has other fields for a machine with two slots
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
            const bool file = d.step().isFile();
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
                    if (d.kind != Step::Store) d.kind = format::kindOf(s).value_or(d.kind);
                    if (d.kind == Step::MachineCode) fromHeader(place_.catalog->path(s), &d.address, &d.start);
                    rebuildSteps();
                    touched();
                });
            }
            if (d.kind == Step::Type) {
                auto* mode = choice("Mode", 3);
                for (const char* m : format::kModes) mode->addItem(QString(m).toUpper(), m);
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
            l.wrong = wrongLabel();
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
            const bool two = std::any_of(machines_.begin(), machines_.end(), preset::hasTwoSlots);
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

    QStringList machines_, whatWasTested_;
    QStringList named_;   // the files the catalog has now
    QList<Draft> steps_;
    bool narrow_ = false, stepsChanged_ = false;
    FlowLayout* chips_;
    QVBoxLayout* stepRows_;
    // In edits::kHardware
    static constexpr int kSlot1 = 1, kPrinter = 3, kOther = 6;
    static constexpr const char* kExamples[] = {"KB in total", "CE-163F or 32 KB", "", "CE-150, CE-1600P", "", "", "One line for the reader"};
    QWidget* stepsBox_;
    QList<QLabel*> names_;
    FileList *presets_, *sources_, *files_;
    QList<Line> lines_;
    QList<QLineEdit*> needs_, uses_;
    QList<QCheckBox*> tested_;
    QLabel *machinesWrong_, *stepsWrong_, *cleared_;
};

}  // namespace

Form* forms::setup(const Form::Place& place) { return new SetupForm(place); }
