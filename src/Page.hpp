// The tabs of the detail panel. Each knows whether it has something to show and whether that can be edited, and is
// filled only when it is seen.
#pragma once

#include "Form.hpp"

class SourceView;

class Page : public QWidget {
    Q_OBJECT
public:
    struct Place {
        const Catalog* catalog;
        const Program* program;
        int variant;
        QString machine;   // the one of the filter, or empty
        bool reader;       // beside the emulator: nothing can be edited
        const Variant& edition() const { return program->variants[variant]; }
    };
    const QString name;
    const std::optional<Form::Kind> form;   // that edits it
    const bool forReader;                   // the reader has it too

    // What it is about from now on.
    void setPlace(const Place& p);
    // Before it is seen.
    void open();
    // Something in the catalog has changed, but not what it is about.
    void openAgain();
    bool there() const { return there_; }        // whether it has something to show
    virtual QString title() const { return name; }
    virtual QString none() const { return {}; }  // why it can't be chosen in the reader if it has nothing
    virtual QString readOnly() const { return {}; }   // why it can't be edited; empty: it can
    virtual SourceView* view() const { return nullptr; }

signals:
    void editWanted(Form::Kind kind);
    void editionChosen(int variant);
    void opened();   // another file is shown: `readOnly` may say something else

protected:
    Page(const QString& name, std::optional<Form::Kind> form, bool forReader) : name(name), form(form), forReader(forReader) {}
    virtual bool look() { return true; }   // whether there is something to show
    // `again`: it was filled for the same edition before.
    virtual void fill(bool again) = 0;
    const Program& program() const { return *place_.program; }
    const Variant& edition() const { return place_.edition(); }
    Place place_{};

private:
    QString id_, editionId_;   // also over a new reading of the catalog
    bool there_ = false, stale_ = false, again_ = false;
};

namespace pages {
Page* about();
Page* instructions();   // the focus goes to the text
Page* source();
Page* preset();
Page* manual();
Page* setup();
Page* raw();
}  // namespace pages
