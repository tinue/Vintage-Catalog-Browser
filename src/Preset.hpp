// How a program gets into Calc-U-1600: the preset the catalog names, or one made from `requires` and `load`.
// Only these formal keys count. Free text (`note`, `other`) is never interpreted: what they do not say cannot
// be launched, and the reason is given.
#pragma once

#include "Catalog.hpp"

struct Launch {
    QString file;      // the preset the catalog names, absolute; or
    QByteArray text;   // the preset to write,
    QString name;      // under this file name
    QString refusal;   // or why there is none
    bool possible() const { return refusal.isEmpty(); }
};

namespace preset {

Launch plan(const Catalog& catalog, const Program& program, const Variant& variant, const QString& machine);

// What the header of a machine code file says.
struct Header {
    bool there = false;
    bool starts = false;   // it starts the code once it is loaded
};
Header header(const QByteArray& file);

}  // namespace preset
