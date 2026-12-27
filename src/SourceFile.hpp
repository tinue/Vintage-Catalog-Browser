// What a program is loaded from, as the Source and Preset tabs show it.
#pragma once

#include "Catalog.hpp"

struct SourceFile {
    enum Format { Basic, Assembly, Yaml, Typed, Tokenized, Code };   // Typed: no file, but lines that Launch types
    Format format;
    int index;          // of the step, or of the preset
    QString file;       // absolute
    QStringList typed;
    bool text() const { return format <= Typed; }

    static QList<SourceFile> programs(const Catalog& c, const Variant& v);
    static QList<SourceFile> presets(const Catalog& c, const Variant& v);
};
