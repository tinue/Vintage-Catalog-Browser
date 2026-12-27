// Launching works on the Mac only, so far.
#include "Emulator.hpp"

namespace {

class NoEmulator : public Emulator {
public:
    using Emulator::Emulator;
    bool installed(Product) const override { return false; }
    bool running(Product) const override { return false; }
    void open(Product, const QString&) override {}
};

}  // namespace

Emulator* Emulator::create(QObject* parent) { return new NoEmulator(parent); }
