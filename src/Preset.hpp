// How a program gets into its emulator: the preset the catalog names, or one made from `requires` and `load`.
// A calculator only has presets that the catalog names. Only these formal keys count; free text (`note`, `other`) is never interpreted.
//
// A preset can't wait for the user. From the first step by hand on (`note`, `store`) it therefore only loads: the
// files, and the lines typed in PRO mode, which prepare the memory for them. What runs in RUN mode may need what the
// user does, so it is left to the user too, in the order of the catalog.
#pragma once

#include "Catalog.hpp"
#include "Product.hpp"

struct Launch {
    Product product = Product::CalcU1600;   // that it is for
    QString file;      // the preset the catalog names, absolute; or
    QByteArray text;   // the preset to write,
    QString name;      // under this file name
    QList<QPair<QString, QByteArray>> files;   // to write beside it, by name
    QString refusal;   // or why there is none

    struct ByHand {
        QString text;
        bool typed;   // a line for the pocket computer, not a sentence
    };
    QStringList loaded;     // what the preset does, in short
    QList<ByHand> byHand;   // what is left to the user, in order
    bool possible() const { return refusal.isEmpty(); }
};

namespace preset {

Launch plan(const Catalog& catalog, const Program& program, const Variant& variant, const QString& machine);
// Writes what is to be written into this folder, and says which preset to open. On failure false, with the reason.
bool write(const Launch& launch, const QString& folder, QString* preset, QString* error);

// Whether it takes a memory module in each of two slots. RAM cards are none.
bool hasTwoSlots(const QString& machine);

// What the header of a machine code file says.
struct Header {
    bool there = false;
    bool starts = false;   // it starts the code once it is loaded
    int size = 0;
    std::optional<quint32> address, start;   // PC-1600 only: where it loads and starts, with the bank
};
Header header(const QByteArray& file);

}  // namespace preset
