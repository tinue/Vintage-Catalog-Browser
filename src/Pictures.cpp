#include "Pictures.hpp"

#include <QHash>
#include <QPaintDevice>
#include <cmath>

#include "Theme.hpp"

namespace pictures {

static QHash<QString, Shown>& kept() {
    static QHash<QString, Shown> all;
    return all;
}

static QImage dots(const QImage& picture) {
    const int step = picture.width() / kDots.width();
    const QImage grey = picture.convertToFormat(QImage::Format_Grayscale8);
    int light = 1, dark = 255;
    for (int y = 0; y < kDots.height(); ++y)
        for (int x = 0; x < kDots.width(); ++x) {
            const int g = grey.constScanLine(y * step + step / 2)[x * step + step / 2];
            light = qMax(light, g);
            dark = qMin(dark, g);
        }
    if (dark == light) dark = 0;   // an empty display
    const QColor off = theme::colours().lcd, on = theme::colours().lcdInk;
    QImage out(kDots, QImage::Format_RGB32);
    for (int y = 0; y < kDots.height(); ++y)
        for (int x = 0; x < kDots.width(); ++x) {
            const double k = double(grey.constScanLine(y * step + step / 2)[x * step + step / 2] - dark) / (light - dark);
            const auto mix = [k](int a, int b) { return int(std::lround(a + (b - a) * k)); };
            out.setPixel(x, y, qRgb(mix(on.red(), off.red()), mix(on.green(), off.green()), mix(on.blue(), off.blue())));
        }
    return out;
}

const Shown& get(const QString& file) {
    auto& all = kept();
    if (const auto i = all.constFind(file); i != all.constEnd()) return *i;
    return *all.insert(file, shown(QImage(file)));
}

Shown shown(const QImage& picture) {
    const QSize z = picture.size();
    if (picture.isNull() || z.width() % kDots.width() || z.width() * kDots.height() != z.height() * kDots.width()) return {false, picture};
    return {true, dots(picture)};
}

QImage fromCopyScreen(const QImage& copied) {
    // LcdScreenshot.hpp of Calc-U: 89 x 18 mm for the PC-1600, 104 x 5 mm for the PC-1500. The others have no Copy Screen.
    static constexpr struct { QSize size, dots; } kinds[] = {{{2102, 425}, kDots}, {{2457, 118}, {156, 7}}};
    static constexpr int kStep = 4;
    for (const auto& k : kinds) {
        if (copied.size() != k.size) continue;
        const QImage grey = copied.convertToFormat(QImage::Format_Grayscale8);
        QImage out(k.dots * kStep, QImage::Format_Grayscale8);
        for (int y = 0; y < out.height(); ++y)
            for (int x = 0; x < out.width(); ++x) {
                // The middle of the dot
                const int fromX = (2 * (x / kStep) + 1) * k.size.width() / (2 * k.dots.width());
                const int fromY = (2 * (y / kStep) + 1) * k.size.height() / (2 * k.dots.height());
                out.scanLine(y)[x] = grey.constScanLine(fromY)[fromX] < 128 ? 30 : 225;
            }
        return out;
    }
    return {};
}

void forget() { kept().clear(); }

void paintDots(QPainter& p, const QRectF& room, const QImage& dots) {
    const double ratio = p.device()->devicePixelRatioF();
    const int step = qMax(1, int(std::floor(room.width() * ratio / dots.width() + 0.001)));
    const QSizeF size = QSizeF(dots.size()) * step / ratio;
    const QPointF at(std::round((room.center().x() - size.width() / 2) * ratio) / ratio,
                     std::round((room.center().y() - size.height() / 2) * ratio) / ratio);
    p.save();
    p.setRenderHint(QPainter::SmoothPixmapTransform, false);
    p.drawImage(QRectF(at, size), dots);
    p.restore();
}

}  // namespace pictures
