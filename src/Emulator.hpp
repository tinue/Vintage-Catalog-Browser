// The emulators Calc-U-1600 and Calc-U-59, programs of their own: whether one is there, whether it runs, and a preset
// for it.
#pragma once

#include <QObject>

#include "Product.hpp"

class Emulator : public QObject {
    Q_OBJECT
public:
    using QObject::QObject;
    virtual bool installed(Product p) const = 0;
    virtual bool running(Product p) const = 0;
    // Hands it to the one that runs, or starts it. How that went is told by `opened` or `failed`.
    virtual void open(Product p, const QString& preset) = 0;

    // Those of this computer.
    static Emulator* create(QObject* parent);

signals:
    void changed();   // one was started or quit, by anybody
    void opened(const QString& preset);
    void failed(Product p, const QString& reason);
};
