// The pictures of a catalog. One of the PC-1600's display, 156 x 32 dots or a whole multiple, is shown in the
// colours of the display and scaled in whole steps; any other one is a photo or a print.
#pragma once

#include <QImage>
#include <QPainter>

namespace pictures {

inline constexpr QSize kDots{156, 32};

struct Shown {
    bool display = false;
    QImage image;   // of a display: one pixel for each dot, in its colours
};
// Null if there is no such picture. Kept once read.
const Shown& get(const QString& file);
void forget();

// Draws a display as large as whole steps of the screen's pixels allow, in the middle of `room`.
void paintDots(QPainter& p, const QRectF& room, const QImage& dots);

}  // namespace pictures
