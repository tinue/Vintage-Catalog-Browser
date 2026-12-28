// The files of a program, as the Source, Preset and Related Files tabs show them.
#pragma once

#include "Catalog.hpp"

struct SourceFile {
    // Typed: no file, but lines that Launch types. Binary: any other file without text
    enum Format { Basic, Assembly, Yaml, Plain, Typed, Tokenized, Code, Binary };
    Format format;
    int index;          // in the list that names it: `load`, `source-files`, `presets` or `files`
    QString file;       // absolute
    QStringList typed;
    enum Role { Loaded, Listed, Preset, Related };   // by a step, in `source-files`, a preset, one of `files`: only to read
    Role role = Loaded;
    bool text() const { return format <= Typed; }

    static QList<SourceFile> programs(const Catalog& c, const Variant& v);
    static QList<SourceFile> presets(const Catalog& c, const Variant& v);
    static QList<SourceFile> related(const Catalog& c, const Variant& v);
};
