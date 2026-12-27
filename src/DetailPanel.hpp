// One program: what it is, its instructions, listing and manual, and how it is launched. As the reader beside
// the emulator it has no About.
#pragma once

#include "Catalog.hpp"
#include "Preset.hpp"
#include "Widgets.hpp"

class ManualView;
class QComboBox;
class QScrollArea;
class QStackedWidget;
class QGridLayout;
class QTextBrowser;
class QVBoxLayout;
class SourceView;

class DetailPanel : public Panel {
    Q_OBJECT
public:
    enum Tab { About, Instructions, Source, Manual };
    explicit DetailPanel(QWidget* parent = nullptr);
    void setCatalog(const Catalog* c) { catalog_ = c; program_ = nullptr; }
    // `machine`: the one of the filter, or empty.
    void show(const Program* p, const QString& machine);
    void setReader(bool on);
    void setEmulator(bool installed, bool running);
    void setProblem(const QString& text);   // of the last launch, in place of the hint
    void refresh();                         // the colours have changed

    const Program* program() const { return program_; }
    const Variant& variant() const { return program_->variants[variant_]; }
    QString machine() const;
    Tab tab() const { return tab_; }
    void setTab(Tab t);
    const Launch& launch() const { return launch_; }
    SourceView* source() const { return source_; }

signals:
    void launched();
    void back();

private:
    void showVariant();
    void showLaunch();
    void fillAbout();
    void fillInstructions();
    QStringList listings() const;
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
    QPushButton *back_, *go_, *tabs_[4];
    QStackedWidget* pages_;
    QScrollArea* about_;
    QVBoxLayout* aboutRows_;
    QTextBrowser* text_;
    SourceView* source_;
    ManualView* manual_;
    QWidget* editionBox_;
    QComboBox *edition_, *runOn_;
};
