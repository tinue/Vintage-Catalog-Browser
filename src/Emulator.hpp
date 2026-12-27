// Calc-U-1600, a program of its own: whether it is there, whether it runs, and a preset for it.
#pragma once

#include <QObject>

class Emulator : public QObject {
    Q_OBJECT
public:
    using QObject::QObject;
    virtual bool installed() const = 0;
    virtual bool running() const = 0;
    // Hands it to the one that runs, or starts it. What goes wrong later is told by `failed`.
    virtual void open(const QString& preset) = 0;

    // The one of this computer.
    static Emulator* create(QObject* parent);

signals:
    void changed();   // started or quit, by anybody
    void failed(const QString& reason);
};
