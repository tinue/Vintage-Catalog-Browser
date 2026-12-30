// A program catalog (docs/program-catalog/catalog-format.md): the file read into values, with the variants
// resolved as §3.1 says.
#pragma once

#include <QList>
#include <QPair>
#include <QString>
#include <QStringList>
#include <optional>

namespace calcu::formats { struct YamlNode; }

struct Picture {
    QString file, caption;
    bool operator==(const Picture&) const = default;
};

struct Document {
    QString file, url;   // one of the two
    QString title;
    QStringList language;
    bool operator==(const Document&) const = default;
};

// `requires` or `optional` (§4). 0 or empty: not named.
struct Hardware {
    QStringList machines;
    int ram = 0, slot1Ram = 0, slot2Ram = 0;
    QStringList slot1, slot2, printer, interface, diskDrive;
    QString other;
    // Nothing but the machine.
    bool bare() const;
    // One phrase for each need, without `other`: "48 KB RAM in total".
    QStringList phrases() const;
    bool operator==(const Hardware&) const = default;
};

// One step of `load` (§5).
struct Step {
    enum Kind { Basic, MachineCode, Assembly, Store, Type, Note };
    Kind kind = Note;
    QString text;   // the path, the line to type or the note
    std::optional<quint32> address, start;
    QString mode;                         // of Type: "run" or "pro"
    QString as;                           // of Store
    QString machine, mem, mem1, mem2;     // of Assembly
    QList<QPair<QString, qint64>> defines;
    QList<QPair<const char*, QString>> modules() const { return {{"machine", machine}, {"mem", mem}, {"mem1", mem1}, {"mem2", mem2}}; }
    bool isFile() const { return kind <= Store; }
    bool operator==(const Step&) const = default;
};

// The owner's work on a variant (§3.3).
struct Work {
    enum State { Unchecked, Ok, Todo, Fixed, GivenUp };
    enum Part { Launch, Program, Documentation, Pictures };
    static constexpr int kParts = 4;
    State parts[kParts] = {};
    QString note;
    bool operator==(const Work&) const = default;
};

// One program as it is loaded. What a variant adds to its program is only here (`screenshots` …); what it
// replaces is already replaced (`authors` …).
struct Variant {
    QString id, name, tagline, details, instructions;   // no id and no name: the program has no variants
    QList<Picture> screenshots, outputs;
    QList<Document> documents;
    QStringList authors, language;
    QString version;              // as its author wrote it: "1.10"
    int year = 0;                 // of this version; 0: not known
    QString homepage, download;   // web addresses
    QString source, rights;       // `source`: a web address or words
    Hardware needs, optional;
    QList<Step> load;     // may be empty if there are `presets`
    QStringList presets, tested;
    QStringList sourceFiles;   // `source-files`; empty: those of the steps
    QStringList files;         // the related ones
    QString knownProblem;
    Work work;
    QStringList own;   // the keys `authors` … `optional` that it replaces
    bool runsOn(const QString& machine) const { return needs.machines.contains(machine); }
    // The files that are the program: `sourceFiles`, or those of the steps.
    QStringList sources() const;
    // The BASIC program that is typed line by line, if there is no file to load.
    QStringList typedProgram() const;
    bool basic() const;   // a file, or typed
    bool code() const;    // machine code or an assembly source
    bool keystrokes() const;   // the preset of a calculator
    bool hasProgram() const;
    bool operator==(const Variant&) const = default;
};

struct Program {
    QString id, name, tagline, abstract, details, instructions, category;
    QList<Picture> screenshots, outputs;
    QList<Document> documents;
    QList<Variant> variants;   // at least one
    int rating = 0;            // 0: not rated
    QString searched;          // all but the name that a search looks at, its words separated by blanks
    bool favorite() const { return rating == 5; }
    bool single() const { return variants.first().id.isEmpty(); }

    // The variants for a machine; all without one, or if none is for it.
    QList<int> variantsFor(const QString& machine) const;
    // The variant's own, then the program's.
    QList<Picture> pictures(const Variant& v) const;   // screenshots before outputs
    QList<Document> papers(const Variant& v) const;
    QStringList instructionsOf(const Variant& v) const;
    // How far the work on all its variants is.
    enum Status { New, Started, Todo, Done };
    Status status() const;
    bool hasProgram() const;   // any of them; else it only sets up a machine: "Preset only"
    bool operator==(const Program&) const = default;
};

struct Category {
    QString id, heading;
    bool operator==(const Category&) const = default;
};

// A name for a folder (§1): `$name/` starts a path there.
struct Folder {
    QString name, path;   // as the catalog says it
    bool operator==(const Folder&) const = default;
};

struct Catalog {
    QString file;     // absolute, with '/'
    QString id, name, description;   // `id`: `catalog-id`
    QList<Folder> folders;
    QList<Category> categories;
    QList<Program> programs;

    // The text of `file`; on failure false, with a reason that names the line.
    // `root`: gets the text as YAML too; Null if it is none.
    static bool parse(const QByteArray& text, const QString& file, Catalog* out, QString* error, calcu::formats::YamlNode* root = nullptr);

    // The absolute path of a file the catalog names.
    QString path(const QString& named) const;
    // And back: how the catalog names a file: relative to its own folder, or for one outside, from the closest of `folders`.
    QString named(const QString& path) const;
    const Program* find(const QString& id) const;
    QStringList machines() const;   // all that are named, sorted
    QString heading(const QString& category) const;
    bool operator==(const Catalog&) const = default;
};
