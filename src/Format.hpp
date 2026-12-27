// The keys and values of the catalog format (docs/program-catalog/catalog.schema.json), for all that read, write or
// check them. The tests compare this with the schema.
#pragma once

#include <QByteArray>
#include <variant>

#include "Catalog.hpp"

namespace format {

// The keys of a program and of a variant, in the order in which new ones are put into an entry.
extern const QList<QByteArray> kEntry;
// Those that a variant replaces as a whole.
inline constexpr const char* kReplaced[] = {"authors", "version", "year", "language", "homepage", "download", "source", "rights", "requires", "optional"};

// ── `requires` and `optional` ─────────────────────────────────────────────
struct HardwareKey {
    const char* key;
    std::variant<int Hardware::*, QString Hardware::*, QStringList Hardware::*> field;
};
// The fields of the Setup form are in edits::fields and edits::hardware.
inline constexpr HardwareKey kHardware[] = {{"machines", &Hardware::machines},   // not in `optional`
    {"ram", &Hardware::ram}, {"slot-1-ram", &Hardware::slot1Ram}, {"slot-2-ram", &Hardware::slot2Ram}, {"slot-1", &Hardware::slot1},
    {"slot-2", &Hardware::slot2}, {"printer", &Hardware::printer}, {"interface", &Hardware::interface}, {"disk-drive", &Hardware::diskDrive},
    {"other", &Hardware::other}};
// Calls `f(key, value)` for each of them. `h` may be const.
template <class H, class F> void each(H& h, F&& f) {
    for (const HardwareKey& k : kHardware) std::visit([&](auto field) { f(k.key, h.*field); }, k.field);
}
extern const QStringList kMachines;   // all that a catalog can name
// A programmable calculator of Texas Instruments. Its preset holds the program: `load` has no step for one.
bool isCalculator(const QString& machine);
QString calculatorPreset(const QString& machine);   // the suffix of its presets: "ti58c"
bool isKeystrokes(const QString& preset);           // it is of a calculator

// ── `load` ────────────────────────────────────────────────────────────────
inline constexpr const char* kSteps[] = {"basic", "machine-code", "assembly", "store", "type", "note"};   // by Step::Kind
inline constexpr const char* kModes[] = {"run", "pro"};
// How Launch would load such a file.
std::optional<Step::Kind> kindOf(const QString& file);
bool isOnDrive(const QString& name);   // "S2:DW.CFG"

// ── `work` ────────────────────────────────────────────────────────────────
inline constexpr const char* kParts[Work::kParts] = {"launch", "program", "documentation", "pictures"};   // by Work::Part
inline constexpr const char* kStates[] = {"ok", "todo", "fixed", "given-up"};   // from Work::Ok on
QString stateName(Work::State s);   // empty: unchecked, which has no name
std::optional<Work::State> stateOf(const QString& name);

// ── Other values ──────────────────────────────────────────────────────────
bool isId(const QString& s);
inline bool isYear(qint64 n) { return n >= 1000 && n <= 9999; }
inline constexpr int kTagline = 80;   // characters
inline constexpr const char* kTested[] = {"emulator", "hardware"};
extern const QStringList kPapers;     // the suffixes of files that `documents` may name
bool isPaper(const QString& file);
bool isUrl(const QString& s);

}  // namespace format
