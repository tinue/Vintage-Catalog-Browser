#include "Pictures.hpp"

#include <QHash>
#include <QPaintDevice>
#include <cmath>

namespace pictures {

static constexpr int kBorder = 4;   // in dots, on each side

static const QList<Glass>& glasses() {
    static const QColor ink(0x20, 0x28, 0x18), blue(0x17, 0x1c, 0x2c, 237);
    // Of those with the same dots, the first is taken for a machine that is not here.
    static const QList<Glass> all{
        {{"PC-1600"}, {156, 32}, QColor(159, 180, 152), ink, {11.83, 11.83}, {10.2, 10.2}, {}, {}, {2102, 425}},
        {{"PC-1500", "PC-1500A", "PC-1500D", "PC-1501"}, {156, 7}, QColor(150, 158, 142), ink, {13.85, 15.45}, {11.9, 13.1}, {}, {}, {2457, 118}},
        {{"PC-1403", "PC-1403H"}, {120, 7}, QColor(153, 172, 148), blue, {6.166, 10.297}, {5.55, 9.47}, {5, 7}, {5.78, 7}, {}},
        {{"PC-1460"}, {120, 7}, QColor(163, 179, 160), blue, {5.81, 9.83}, {5.25, 9.05}, {5, 7}, {5.783, 7}, {}},
        {{"PC-1401", "PC-1402", "PC-1421"}, {80, 7}, QColor(158, 174, 161), blue, {8.08, 10.85}, {7.13, 9.93}, {5, 7}, {6.35, 7}, {}},
        {{"PC-1360", "PC-1350", "PC-1350J"}, {150, 32}, QColor(158, 174, 155), blue, {8.26, 8.26}, {7.26, 7.26}, {}, {}, {}},
        {{"PC-1475"}, {120, 14}, QColor(164, 180, 160), blue, {6.82, 8.5}, {6.274, 7.905}, {5, 7}, {6, 7.918}, {}},
        {{"PC-1261"}, {120, 14}, QColor(173, 182, 168), QColor(0x17, 0x22, 0x2c, 235), {10.99, 10.99}, {10.111, 10.111}, {5, 7}, {6.369, 8.196}, {}},
    };
    return all;
}

static QHash<QString, Shown>& kept() {
    static QHash<QString, Shown> all;
    return all;
}

static QImage dots(const QImage& picture, QSize size) {
    const int step = picture.width() / size.width();
    const QImage grey = picture.convertToFormat(QImage::Format_Grayscale8);
    const auto at = [&](int x, int y) { return int(grey.constScanLine(y * step + step / 2)[x * step + step / 2]); };
    int light = 1, dark = 255;
    for (int y = 0; y < size.height(); ++y)
        for (int x = 0; x < size.width(); ++x) {
            light = qMax(light, at(x, y));
            dark = qMin(dark, at(x, y));
        }
    if (dark >= light) dark = 0;   // an empty display
    QImage out(size, QImage::Format_Grayscale8);
    for (int y = 0; y < size.height(); ++y)
        for (int x = 0; x < size.width(); ++x) out.scanLine(y)[x] = uchar(qBound(0, 255 * (light - at(x, y)) / (light - dark), 255));
    return out;
}

const Shown& get(const QString& file) {
    auto& all = kept();
    if (const auto i = all.constFind(file); i != all.constEnd()) return *i;
    return *all.insert(file, shown(QImage(file)));
}

Shown shown(const QImage& picture) {
    const QSize z = picture.size();
    if (!picture.isNull())
        for (const Glass& g : glasses())
            if (z.width() % g.dots.width() == 0 && z.width() * g.dots.height() == z.height() * g.dots.width()) return {&g, dots(picture, g.dots)};
    return {nullptr, picture};
}

Shown on(Shown s, const QStringList& machines) {
    if (s.glass)
        for (const QString& m : machines)
            for (const Glass& g : glasses())
                if (g.dots == s.glass->dots && g.machines.contains(m)) {
                    s.glass = &g;
                    return s;
                }
    return s;
}

QImage fromCopyScreen(const QImage& copied) {
    static constexpr int kStep = 4;
    for (const Glass& g : glasses()) {
        if (copied.size() != g.copied) continue;
        const QImage grey = copied.convertToFormat(QImage::Format_Grayscale8);
        QImage out(g.dots * kStep, QImage::Format_Grayscale8);
        for (int y = 0; y < out.height(); ++y)
            for (int x = 0; x < out.width(); ++x) {
                // The middle of the dot
                const int fromX = (2 * (x / kStep) + 1) * g.copied.width() / (2 * g.dots.width());
                const int fromY = (2 * (y / kStep) + 1) * g.copied.height() / (2 * g.dots.height());
                out.scanLine(y)[x] = grey.constScanLine(fromY)[fromX] < 128 ? 30 : 225;
            }
        return out;
    }
    return {};
}

void forget() { kept().clear(); }

// One direction of the dots on the screen: for each pixel the dot it belongs to, and how much of it the dot covers.
struct Line {
    QList<int> dot;
    QList<double> covers;
};
// `pitch` in pixels, `part`: how much of it a dot fills. With characters of `cell` dots, each `stride` pitches after the
// one before. A pitch of one pixel has no room for a gap.
static Line line(int dots, int pitch, double part, int cell, double stride) {
    Line l;
    for (int d = 0; d < dots; ++d) {
        const int at = int(std::lround(cell ? (d / cell * stride + d % cell) * pitch : d * pitch));
        while (l.dot.size() < at) {
            l.dot += d;
            l.covers += 0;
        }
        for (int i = 0; i < pitch; ++i) {
            l.dot += d;
            l.covers += pitch == 1 ? 1 : qBound(0.0, part * pitch - i, 1.0);
        }
    }
    return l;
}

// The pitch in pixels of the screen: whole ones, or some gaps would look wider than others.
static QSize pitch(const Glass& g, double width, double ratio) {
    const int n = g.dots.width(), cell = g.cell.width();
    const double pitches = cell ? (n / cell - 1) * g.stride.width() + cell : n;
    const int across = qMax(1, int(std::floor(width * ratio / (pitches + 2 * kBorder) + 0.001)));
    return {across, qMax(1, int(std::lround(across * g.pitch.height() / g.pitch.width())))};
}

static Line across(const Glass& g, QSize pitch) {
    return line(g.dots.width(), pitch.width(), g.dot.width() / g.pitch.width(), g.cell.width(), g.stride.width());
}
static Line down(const Glass& g, QSize pitch) {
    return line(g.dots.height(), pitch.height(), g.dot.height() / g.pitch.height(), g.cell.height(), g.stride.height());
}

QSizeF displaySize(const Glass& g, double width, double ratio) {
    const QSize n = pitch(g, width, ratio);
    const int border = 2 * kBorder * n.width();
    return QSizeF(across(g, n).dot.size() + border, down(g, n).dot.size() + border) / ratio;
}

void paintDisplay(QPainter& p, const QRectF& box, const Shown& s, double radius, const QPen& frame) {
    const Glass& g = *s.glass;
    const double ratio = p.device()->devicePixelRatioF();
    const double edge = frame.style() == Qt::NoPen ? 0 : frame.widthF();
    p.save();
    p.setRenderHint(QPainter::Antialiasing);
    p.setPen(frame);
    p.setBrush(g.background);
    p.drawRoundedRect(box.adjusted(edge / 2, edge / 2, -edge / 2, -edge / 2), radius, radius);

    const QSize n = pitch(g, box.width() - 2 * edge, ratio);
    const Line columns = across(g, n), rows = down(g, n);
    QImage out(int(columns.dot.size()), int(rows.dot.size()), QImage::Format_ARGB32_Premultiplied);
    for (int y = 0; y < out.height(); ++y) {
        const uchar* from = s.image.constScanLine(rows.dot[y]);
        auto* to = reinterpret_cast<QRgb*>(out.scanLine(y));
        for (int x = 0; x < out.width(); ++x) {
            const double k = from[columns.dot[x]] * rows.covers[y] * columns.covers[x] * g.ink.alphaF();
            to[x] = qPremultiply(qRgba(g.ink.red(), g.ink.green(), g.ink.blue(), int(std::lround(k))));
        }
    }
    const QSizeF size = QSizeF(out.size()) / ratio;
    const QPointF at(std::round((box.center().x() - size.width() / 2) * ratio) / ratio,
                     std::round((box.center().y() - size.height() / 2) * ratio) / ratio);
    p.setRenderHint(QPainter::SmoothPixmapTransform, false);
    p.drawImage(QRectF(at, size), out);
    p.restore();
}

}  // namespace pictures
