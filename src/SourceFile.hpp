// What a program is loaded from, as the Source and Preset tabs show it.
#pragma once

#include "Catalog.hpp"

struct SourceFile {
    // Typed: no file, but lines that Launch types. Binary: a needed file without text
    enum Format { Basic, Assembly, Yaml, Plain, Typed, Tokenized, Code, Binary };
    Format format;
    int index;          // of the step, or of the preset; the needed files count on from the presets
    QString file;       // absolute
    QStringList typed;
    bool needed = false;   // one of `files`: only to read
    bool text() const { return format <= Typed; }

    static QList<SourceFile> programs(const Catalog& c, const Variant& v);
    // And the other files that it needs.
    static QList<SourceFile> presets(const Catalog& c, const Variant& v);
};
