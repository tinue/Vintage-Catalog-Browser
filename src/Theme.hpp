// The colours, fonts and style sheet of the design, light and dark; from the GUI of Sharp-Data-Exchange.
// Text fields, drop-downs, checkboxes, menus and scroll bars are left to the platform.
#pragma once

#include <QColor>
#include <QFont>
#include <QString>
#include <QVariant>

class QApplication;
class QWidget;

namespace theme {

struct Colours {
    QColor ground, panel, field, well, altRow, statusBar, disabled, off, hair, edge;
    QColor band, bandInk, bandLine;         // the bar at the top
    QColor selected, selectedInk;           // a row of the list
    QColor fg, fg2, fg3, link;
    QColor accent, accentHi, accentLo, accentDeep, onAccent;
    QColor lcd, lcdInk, lcdFrame;
    QColor button1, button2;
    QColor key, keyInk;                     // a key cap in the instructions
    QColor warnBg, warnInk, warnEdge, running;
    QColor keyword, string, number, found;  // the BASIC listing
    QColor star, starEdge, todo, todoInk;   // the owner's marks
    QColor bad;                             // what is wrong in a form
    // As they are on the ground of a selected row.
    Colours onSelected() const;
};

// The colours now in force.
const Colours& colours();

QFont body(int px, int weight = QFont::Normal);
QFont heading(int px);   // upper case, letter-spaced
QFont mono(int px, int weight = QFont::Normal);
// Sets a property the style sheet asks for.
void set(QWidget* widget, const char* property, const QVariant& value);

// Loads the fonts, sets palette and style sheet, and follows the system's light or dark.
void apply(QApplication& app);
// "light", "dark", or anything else: as the system.
void setAppearance(QApplication& app, const QString& appearance);
// For the tests' pictures.
void setDark(QApplication& app, bool dark);

}  // namespace theme
