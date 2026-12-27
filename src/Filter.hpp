// Which programs are shown.
#pragma once

#include <QHash>
#include <optional>

#include "Catalog.hpp"

struct Filter {
    QString search, category, machine, language;
    // As the category: the programs with 5 stars. No category can have this ID.
    static inline const QString kFavorites = "*";
    enum Kind { Any, Basic, Code };
    Kind kind = Any;
    bool bare = false, pictures = false, help = false, sound = false, neverLaunched = false;   // "Only programs …"
    static constexpr int kNotRated = -1;
    int rating = 0;   // at least that many stars; 0: any
    std::optional<Program::Status> status;
    bool operator==(const Filter&) const = default;

    enum Skip { Nothing, Category, Machine };   // left out for the counts of that very filter
    bool passes(const Program& p, Skip skip = Nothing) const;
    // Those that pass, by name.
    QList<const Program*> apply(const Catalog& c) const;
    // How many programs each category or machine would show; "" is all categories.
    QHash<QString, int> perCategory(const Catalog& c) const;
    QHash<QString, int> perMachine(const Catalog& c) const;
};
