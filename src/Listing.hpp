// A BASIC listing or an assembly source: its lines, and what each part of a line is. `TextFile` reads them.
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

    // Whether the file is a listing and not tokenized BASIC.
    static bool is(const QByteArray& file);
    static Listing basic(const QString& text);
    // An assembly source, its lines counted from 1.
    static Listing assembly(const QString& text);
    // YAML: a preset of Calc-U, or a part of the catalog that starts in this line.
    static Listing yaml(const QString& text, int firstLine = 1);
    // Any other text.
    static Listing plain(const QString& text);
    static QList<Part> parts(const QString& text);
};
