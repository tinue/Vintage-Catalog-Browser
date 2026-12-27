// The pictures of a catalog. One with as many dots as a display has, 156 x 32 for the PC-1600, or a whole multiple,
// holds nothing but these dots; they are drawn here as on the glass of that machine. Any other one is a photo or a print.
#pragma once

#include <QImage>
#include <QPainter>

namespace pictures {

// How a display looks: measured on photos of the real ones, taken from Calc-U (LcdLayout.cpp and SharpChrome.cpp,
// Faceplate1403Layout.cpp and the faceplates).
struct Glass {
    QStringList machines;
    QSize dots;
    QColor background, ink;
    QSizeF pitch, dot;    // of its unit
    QSize cell;           // the dots of a character, if there are gaps between the characters; they are in no picture
    QSizeF stride;        // from character to character, in pitches
    QSize copied;         // what Copy Screen of Calc-U-1600 gives (LcdScreenshot.hpp); it has none for the others
};

struct Shown {
    const Glass* glass = nullptr;   // null: no display
    QImage image;                   // of a display: one pixel for each dot, 255 is all ink
};
// Null if there is no such picture. Kept once read.
const Shown& get(const QString& file);
void forget();
// The same for a picture that is in no file yet.
Shown shown(const QImage& picture);
// Some displays have the same dots: the glass of the first of these machines that has one. Without any, it stays.
Shown on(Shown s, const QStringList& machines);

// What Copy Screen of Calc-U-1600 puts on the clipboard, the display in its real size with 600 dots per inch, as the
// pictures of a catalog are: 4 pixels for each dot. Null if it is another picture.
QImage fromCopyScreen(const QImage& copied);

// A display with a border of its glass, as large as whole steps of the screen's pixels (`ratio` in each unit) allow.
QSizeF displaySize(const Glass& g, double width, double ratio);
// Draws the glass, with round corners, and the dots in the middle of `box`, which has the size from above.
void paintDisplay(QPainter& p, const QRectF& box, const Shown& s, double radius, const QPen& frame = Qt::NoPen);

}  // namespace pictures
