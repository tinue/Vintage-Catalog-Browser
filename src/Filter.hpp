// Which programs are shown.
#pragma once

#include <QHash>
#include <QSet>
#include <optional>

#include "Catalog.hpp"

struct Filter {
    QString search, category, machine, language;
    // As the category: the programs with 5 stars. No category can have this ID.
    static inline const QString kFavorites = "*";
    // They overlap: Basic, Code and Keystrokes are part of WithProgram, whatever else the entry has.
    enum Kind { Any, WithProgram, Basic, Code, Keystrokes, PresetOnly };
    Kind kind = Any;
    bool bare = false, pictures = false, help = false, sound = false, neverLaunched = false, ownPreset = false;   // "Only programs …"
    static constexpr int kNotRated = -1;
    int rating = 0;   // at least that many stars; 0: any
    std::optional<Program::Status> status;
    bool operator==(const Filter&) const = default;

    // `launched`: the IDs of the programs that ever were (Settings).
    using Launched = QSet<QString>;
    enum Skip { Nothing, Category, Machine, Type };   // left out for the counts of that very filter
    bool passes(const Program& p, const Launched& launched, Skip skip = Nothing) const;
    // Those that pass, by name.
    QList<const Program*> apply(const Catalog& c, const Launched& launched) const;
    // How many programs each category, machine or kind would show; "" is all categories.
    QHash<QString, int> perCategory(const Catalog& c, const Launched& launched) const;
    QHash<QString, int> perMachine(const Catalog& c, const Launched& launched) const;
    QHash<Kind, int> perKind(const Catalog& c, const Launched& launched) const;

private:
    static bool isOf(const Program& p, Kind kind);
};
