// A BASIC listing or an assembly source: its lines, and what each part of a line is. Listings are UTF-8; `sde` converts them to
// the character set of the pocket computer.
#pragma once

#include <QByteArray>
#include <QList>
#include <QString>

struct Listing {
    enum Look { Plain, Keyword, String, Remark, Jump };   // Jump: a line number to go to
    struct Part {
        int start, length;
        Look look;
    };
    struct Line {
        QString number, text;   // the text without the number
        QList<Part> parts;      // those that are not Plain
    };
    QList<Line> lines;
    bool utf8 = true;   // if not, its other characters are shown as U+FFFD

    // Whether the file is a listing and not tokenized BASIC.
    static bool is(const QByteArray& file);
    static Listing read(const QByteArray& file);
    // An assembly source, its lines counted from 1.
    static Listing assembly(const QByteArray& file);
    // A preset of Calc-U, a YAML file, its lines counted too.
    static Listing preset(const QByteArray& file);
    static QList<Part> parts(const QString& text);
};
