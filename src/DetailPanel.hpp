// One program: what it is, its instructions, source and manual, how it is set up, and how it is launched. In the
// catalog each of these can be edited. As the reader beside the emulator it has only instructions, source and manual.
#pragma once

#include "Catalog.hpp"
#include "EditForms.hpp"
#include "Marks.hpp"
#include "Preset.hpp"
#include "Widgets.hpp"

class ManualView;
class QComboBox;
class QLineEdit;
class QScrollArea;
class QStackedWidget;
class QGridLayout;
class QTextBrowser;
class QVBoxLayout;
class SourceView;

class DetailPanel : public Panel {
    Q_OBJECT
public:
    enum Tab { About, Instructions, Source, Preset, Manual, Setup, Raw };
    static constexpr int kTabs = 7;
    explicit DetailPanel(QWidget* parent = nullptr);
    // All the names of the tabs can be read, however small the window is.
    static constexpr int kTightTabs = 590;
    void setCatalog(const Catalog* c) { catalog_ = c; program_ = nullptr; rawId_.clear(); }
    // `machine`: the one of the filter, or empty.
    void show(const Program* p, const QString& machine);
    void setReader(bool on);
    void takeFocus();   // for reading: no key changes anything
    void setEmulator(bool installed, bool running);
    void setProblem(const QString& text);   // of the last launch, in place of the hint
    void refresh();                         // the colours have changed
    void showMarks();                       // they have changed
    void commitNote();                      // saves what was typed and not yet saved
    // A mark that could not be saved, and why; no reason: all is well.
    void setUnsaved(const QString& what, const QString& why = {});
    // ── Editing: one form for the tab. The window writes what it says. ──
    Form* form() const { return form_; }
    void begin(Form::Kind kind);
    void end();
    // Before anything else is shown: changes are saved, given up, or the user stays. False: stay.
    bool leave();
    // What Save could not write; the form stays.
    void setRefused(const QString& what, const QString& why);
    // A mark of the program or edition that is shown.
    marks::Change change(marks::Change::What what) const;

    const Program* program() const { return program_; }
    const Variant& variant() const { return program_->variants[variant_]; }
    Tab tab() const { return tab_; }
    void setTab(Tab t);
    const Launch& launch() const { return launch_; }
    SourceView* source() const { return source_; }
    SourceView* preset() const { return preset_; }
    SourceView* raw() const { return raw_; }

signals:
    void launched();
    void back();
    void marked(const marks::Change& c);   // by the user
    void retried();                        // the mark that was not saved
    void editWanted(Form::Kind kind);
    void saveWanted();                     // of the form
    void editing(bool on);

protected:
    void resizeEvent(QResizeEvent* e) override;

private:
    void showVariant();
    void showLaunch();
    void fillAbout();
    void fillInstructions();
    void fillSetup();
    void fillManual();
    void fillRaw();   // from the file as it is now
    void showButtons();
    QString instructionsFile() const;       // as the catalog names it: the edition's, else the program's
    QList<SourceFile> sources() const;
    const Catalog* catalog_ = nullptr;
    const Program* program_ = nullptr;
    QString filterMachine_;
    int variant_ = 0;
    Tab tab_ = About;
    bool reader_ = false, installed_ = false, running_ = false;
    Launch launch_;
    QString problem_;

    QLabel *name_, *tagline_, *warning_, *line_, *hint_;
    QWidget* notes_;
    QGridLayout* noteRows_;
    QPushButton *back_, *go_, *tabs_[kTabs], *edit_, *cancel_, *save_;
    QStackedWidget* pages_;
    QScrollArea *about_, *setup_;
    QVBoxLayout *aboutRows_, *setupRows_, *noHelpRows_;
    QWidget *helpBar_, *noHelp_, *foot_;
    QWidget* noManual_;
    QLabel* helpFile_;
    bool manualStale_ = false;              // it is read once its tab is shown
    QByteArray rawOf_;                      // the file that Raw shows a part of,
    QString rawId_;                         // and of which program; empty: to be filled again
    Form* form_ = nullptr;
    QString id_, editionId_;               // what was shown last, also over a new reading of the catalog
    bool refused_ = false;                  // the alert is about the form
    bool stale_ = false;                    // the colours have changed behind the form
    QTextBrowser* text_;
    SourceView *source_, *preset_, *raw_;
    QWidget* noPreset_;
    ManualView* manual_;
    QWidget* editionBox_;
    QComboBox *edition_, *runOn_;
    Stars* stars_;
    QWidget* alert_;
    QLabel *unsaved_, *count_;
    PartsRow* parts_;
    QLineEdit* note_;
    marks::Change noteOf_;   // whose note is in the field
};
