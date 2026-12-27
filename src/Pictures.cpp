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
    Shown s;
    s.image = QImage(file);
    const QSize z = s.image.size();
    s.display = !s.image.isNull() && z.width() % kDots.width() == 0 && z.width() * kDots.height() == z.height() * kDots.width();
    if (s.display) s.image = dots(s.image);
    return *all.insert(file, s);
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
