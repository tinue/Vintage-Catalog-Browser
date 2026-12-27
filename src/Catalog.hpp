// A program catalog (docs/program-catalog/catalog-format.md): the file read into values, with the variants
// resolved as §3.1 says.
#pragma once

#include <QList>
#include <QPair>
#include <QString>
#include <QStringList>
#include <optional>

struct Picture {
    QString file, caption;
};

struct Document {
    QString file, title;
    QStringList language;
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
    bool isFile() const { return kind <= Store; }
};

// One program as it is loaded. What a variant adds to its program is only here (`screenshots` …); what it
// replaces is already replaced (`authors` …).
struct Variant {
    QString id, name, tagline, details, instructions;   // no id and no name: the program has no variants
    QList<Picture> screenshots, outputs;
    QList<Document> documents;
    QStringList authors, language;
    QString source, rights;
    Hardware needs, optional;
    QList<Step> load;
    QStringList presets, tested;
    QString knownProblem;
    bool runsOn(const QString& machine) const { return needs.machines.contains(machine); }
};

struct Program {
    QString id, name, tagline, abstract, details, instructions, category;
    QList<Picture> screenshots, outputs;
    QList<Document> documents;
    QList<Variant> variants;   // at least one
    bool single() const { return variants.first().id.isEmpty(); }

    // The variants for a machine; all without one, or if none is for it.
    QList<int> variantsFor(const QString& machine) const;
    // The variant's own, then the program's.
    QList<Picture> pictures(const Variant& v) const;   // screenshots before outputs
    QList<Document> papers(const Variant& v) const;
    QStringList instructionsOf(const Variant& v) const;
};

struct Category {
    QString id, heading;
};

struct Catalog {
    QString file;     // absolute, with '/'
    QString name, description;
    QList<Category> categories;
    QList<Program> programs;

    // Reads the file; on failure false, with a reason that names the line.
    static bool read(const QString& file, Catalog* out, QString* error);
    static bool parse(const QByteArray& text, const QString& file, Catalog* out, QString* error);

    // The absolute path of a file the catalog names.
    QString path(const QString& named) const;
    const Program* find(const QString& id) const;
    QStringList machines() const;   // all that are named, sorted
    QString heading(const QString& category) const;
};
