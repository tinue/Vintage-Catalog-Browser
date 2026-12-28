// One program: what it is, its instructions, source and manual, how it is set up, and how it is launched. In the
// catalog each of these can be edited. As the reader beside the emulator it has only instructions, source and manual.
#pragma once

#include "Catalog.hpp"
#include "Marks.hpp"
#include "Page.hpp"
#include "Preset.hpp"
#include "Widgets.hpp"

class Settings;
class QComboBox;
class QLineEdit;
class QStackedWidget;
class QGridLayout;

class DetailPanel : public Panel {
    Q_OBJECT
public:
    enum Tab { About, Instructions, Source, Preset, Related, Manual, Setup, Raw };
    static constexpr int kTabs = 8;
    explicit DetailPanel(const Settings& settings, QWidget* parent = nullptr);
    // All the names of the tabs can be read, however small the window is.
    static constexpr int kTightTabs = 695;
    void setCatalog(const Catalog* c) { catalog_ = c; program_ = nullptr; }
    // `machine`: the one of the filter, or empty.
    void show(const Program* p, const QString& machine);
    void setReader(bool on);
    void takeFocus();   // for reading: no key changes anything
    struct Running { bool installed = false, running = false; };
    void setEmulators(const QHash<Product, Running>& all);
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
    // For the menu, which presses them.
    QPushButton* tabButton(Tab t) const { return tabs_[t]; }
    QPushButton* launchButton() const { return go_; }
    QPushButton* backButton() const { return back_; }
    QPushButton* editButton() const { return edit_; }
    QPushButton* cancelButton() const { return cancel_; }
    SourceView* source() const { return tabbed_[Source]->view(); }
    SourceView* preset() const { return tabbed_[Preset]->view(); }
    SourceView* related() const { return tabbed_[Related]->view(); }
    SourceView* raw() const { return tabbed_[Raw]->view(); }

signals:
    void launched();
    void back();
    void marked(const marks::Change& c);   // by the user
    void retried();                        // the mark that was not saved
    void editWanted(Form::Kind kind);
    void saveWanted();                     // of the form
    void editing(bool on);
    void buttonsChanged();                 // which there are, or can be pressed

protected:
    void resizeEvent(QResizeEvent* e) override;

private:
    void showVariant();
    void showLaunch();
    void showButtons();
    const Settings& settings_;   // the launches
    const Catalog* catalog_ = nullptr;
    const Program* program_ = nullptr;
    QString filterMachine_;
    int variant_ = 0;
    Tab tab_ = About;
    bool reader_ = false;
    QHash<Product, Running> emulators_;
    Launch launch_;
    QString problem_;

    QLabel *name_, *tagline_, *warning_, *line_, *hint_;
    QWidget* notes_;
    QGridLayout* noteRows_;
    QPushButton *back_, *go_, *tabs_[kTabs], *edit_, *cancel_, *save_;
    QStackedWidget* pages_;
    Page* tabbed_[kTabs];
    QWidget* foot_;
    Form* form_ = nullptr;
    QString id_, editionId_;               // what was shown last, also over a new reading of the catalog
    bool refused_ = false;                  // the alert is about the form
    bool stale_ = false;                    // the colours have changed behind the form
    QWidget* editionBox_;
    QComboBox *edition_, *runOn_;
    Stars* stars_;
    QWidget* alert_;
    QLabel *unsaved_, *count_;
    PartsRow* parts_;
    QLineEdit* note_;
    marks::Change noteOf_;   // whose note is in the field
};
