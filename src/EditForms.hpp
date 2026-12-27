// The forms in which a program is edited, one for each tab and one for each kind of link. A form writes nothing: it
// tells what Save has to write.
#pragma once

#include <QScrollArea>
#include <functional>

#include "Catalog.hpp"
#include "Edits.hpp"

// A step of `load` with a text file or code in it: what the Source tab shows.
struct SourceFile {
    int step;
    Step::Kind kind;    // Type: there is no file but a program that is typed
    QString file;       // absolute
    bool text;          // a listing or an assembly source; else nothing to read
    QStringList typed;
    bool preset = false;   // a preset of Calc-U; `step` counts these
};

QString stepName(Step::Kind kind);   // "Load BASIC"

class Form : public QWidget {
    Q_OBJECT
public:
    enum Kind { About, Instructions, InstructionsLink, Source, SourceLink, Preset, Manual, Setup };
    struct Place {
        const Catalog* catalog;
        const Program* program;
        int variant;
        std::optional<SourceFile> source;   // the one that is shown
        const Variant& edition() const { return program->variants[variant]; }
    };
    struct NewFile {
        QString file;   // absolute; there is none with this name
        QByteArray data;
    };
    struct Result {
        QList<edits::Change> changes;   // in the catalog
        QString file;                   // a text file, absolute; empty: none
        QByteArray was, data;           // its bytes when the form was opened, and now
        bool fresh = false;             // there was none
        QList<NewFile> pictures;
    };
    static Form* create(Kind kind, const Place& place);

    bool dirty() const { return state() != before_; }
    // Whether it can be saved. If not, it shows from now on what is missing.
    bool complete();
    virtual Result result() const = 0;
    // The program as it would be launched after Save.
    virtual void draft(Variant*) const {}
    virtual void takeFocus() = 0;

signals:
    void changed();
    void saveNow();   // by a button of the form

protected:
    explicit Form(const Place& place) : place_(place) {}
    virtual QStringList state() const = 0;   // all that was entered
    virtual bool check() = 0;                // shows what is wrong; false if anything is
    void started() { before_ = state(); }
    void edited();
    QScrollArea* scrolled(QLayout* rows);    // the form's only widget

    const Program& program() const { return *place_.program; }
    const Variant& edition() const { return place_.edition(); }
    bool single() const { return program().single(); }
    // The variant's ID if the key is the variant's own, else empty: the program's.
    QString owner(const char* key) const { return edition().own.contains(QLatin1String(key)) ? edition().id : QString(); }
    edits::Change change(const QString& variant, const char* key, const edits::Value& value) const { return {program().id, variant, {key}, value}; }
    // The path of the program that is loaded, without its suffix: what a new file is named after.
    QString besideProgram() const;
    // What is wrong with the path of a file; one that was there before may be missing.
    QString wrongFile(const QString& typed, const QString& before) const;
    // The Mac's own dialog. The path as the catalog names it, or empty.
    QString choose(const QString& now, const QString& what);

    const Place place_;

private:
    QStringList before_;
    bool tried_ = false;
};
