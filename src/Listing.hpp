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
    // YAML: a preset of Calc-U, or a part of the catalog that starts in this line.
    static Listing yaml(const QByteArray& file, int firstLine = 1);
    static QList<Part> parts(const QString& text);
};
