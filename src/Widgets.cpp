#include "Widgets.hpp"

#include <QLayout>
#include <QPainter>

#include "Pictures.hpp"
#include "Theme.hpp"

static constexpr int kTop = 9;   // how far a panel's title rises above the frame

Panel::Panel(const QString& title, QWidget* parent) : QGroupBox(title, parent) {
    setContentsMargins(0, kTop, 0, 0);
    setAttribute(Qt::WA_LayoutUsesWidgetRect);   // else the Mac's style moves one without a title
}

void Panel::paintEvent(QPaintEvent*) {
    const auto& c = theme::colours();
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    p.setPen(c.hair);
    p.setBrush(c.panel);
    p.drawRoundedRect(QRectF(0.5, kTop + 0.5, width() - 1, height() - kTop - 1), 6, 6);
    if (title().isEmpty()) return;
    const QFont f = theme::heading(12);
    p.setFont(f);
    const QRect t(10, 0, QFontMetrics(f).horizontalAdvance(title().toUpper()) + 14, 2 * kTop);
    p.fillRect(t.adjusted(0, 1, 0, -1), c.ground);
    p.setPen(c.fg);
    p.drawText(t, Qt::AlignCenter, title());
}

static constexpr int kFrame = 4, kInside = 4, kWidestDisplay = 640;

PictureView::PictureView(const QString& file, const QString& caption, int highest, QWidget* parent)
    : QWidget(parent), file_(file), highest_(highest) {
    setAccessibleName(caption);
    QSizePolicy s(QSizePolicy::Expanding, QSizePolicy::Preferred);
    s.setHeightForWidth(true);
    setSizePolicy(s);
}

bool PictureView::there(const QString& file) { return !pictures::get(file).image.isNull(); }

QSizeF PictureView::paper(int w) const {
    const QSizeF s = pictures::get(file_).image.size();
    const double k = qMin(1.0, qMin((w - 2) / s.width(), (highest_ - 2) / s.height()));
    return s * qMax(k, 0.01);
}

int PictureView::heightForWidth(int w) const {
    const auto& s = pictures::get(file_);
    if (!s.display) return int(paper(w).height()) + 2;
    const int edge = 2 * (kFrame + kInside);
    return (qMin(w, kWidestDisplay) - edge) * pictures::kDots.height() / pictures::kDots.width() + edge;
}

QSize PictureView::sizeHint() const { return {kWidestDisplay, heightForWidth(kWidestDisplay)}; }

void PictureView::paintEvent(QPaintEvent*) {
    const auto& c = theme::colours();
    const auto& s = pictures::get(file_);
    QPainter p(this);
    if (s.display) {
        p.setRenderHint(QPainter::Antialiasing);
        const QRectF r(0, 0, qMin(width(), kWidestDisplay), height());
        p.setPen(QPen(c.lcdFrame, kFrame));
        p.setBrush(c.lcd);
        p.drawRoundedRect(r.adjusted(2, 2, -2, -2), 5, 5);
        pictures::paintDots(p, r.adjusted(kFrame + kInside, kFrame, -kFrame - kInside, -kFrame), s.image);
        return;
    }
    p.setRenderHint(QPainter::SmoothPixmapTransform);
    const QRectF r(QPointF(1, 1), paper(width()));
    p.fillRect(r, Qt::white);
    p.drawImage(r, s.image);
    p.setPen(c.edge);
    p.drawRect(r.adjusted(-0.5, -0.5, 0.5, 0.5));
}

static void paintFocus(QPainter& p, const QWidget* w) {
    if (!w->hasFocus()) return;
    p.setPen(QPen(theme::colours().fg3, 1, Qt::DotLine));
    p.setBrush(Qt::NoBrush);
    p.drawRoundedRect(QRectF(w->rect()).adjusted(2.5, 2.5, -2.5, -2.5), 3, 3);
}

CategoryButton::CategoryButton(const QString& heading, QWidget* parent) : QAbstractButton(parent) {
    setText(heading);
    setCheckable(true);
    setAutoExclusive(true);
    setFocusPolicy(Qt::StrongFocus);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
}

void CategoryButton::setCount(int n) {
    count_ = n;
    setAccessibleDescription(QString("%1 programs").arg(n));
    update();
}

void CategoryButton::paintEvent(QPaintEvent*) {
    const auto& c = theme::colours();
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    if (isChecked()) {
        p.setPen(Qt::NoPen);
        p.setBrush(c.accent);
        p.drawRoundedRect(rect(), 4, 4);
    }
    paintFocus(p, this);
    p.setPen(isChecked() ? c.onAccent : c.fg);
    const QFont f = theme::body(13, isChecked() ? QFont::DemiBold : QFont::Normal);
    p.setFont(f);
    const QRect in = rect().adjusted(8, 0, -8, 0);
    const QString n = QString::number(count_);
    p.drawText(in, Qt::AlignRight | Qt::AlignVCenter, n);
    const int room = in.width() - QFontMetrics(f).horizontalAdvance(n) - 8;
    p.drawText(in, Qt::AlignLeft | Qt::AlignVCenter, QFontMetrics(f).elidedText(text(), Qt::ElideRight, room));
}

EditionCard::EditionCard(const QString& name, const QString& tagline, const QString& needs, QWidget* parent)
    : QAbstractButton(parent), tagline_(tagline), needs_(needs) {
    setText(name);
    setAccessibleDescription(tagline + ' ' + needs);
    setToolTip(needs);
    setCheckable(true);
    setAutoExclusive(true);
    setFocusPolicy(Qt::StrongFocus);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
}

void EditionCard::paintEvent(QPaintEvent*) {
    const auto& c = theme::colours();
    const bool on = isChecked();
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    p.setPen(QPen(on ? c.accent : c.hair, on ? 2 : 1));
    p.setBrush(on ? c.field : c.well);
    p.drawRoundedRect(QRectF(rect()).adjusted(1, 1, -1, -1), 5, 5);
    paintFocus(p, this);
    const QRect in = rect().adjusted(11, 7, -11, -7);
    const QRect top(in.left(), in.top(), in.width(), 20);
    const QFont name = theme::body(13, QFont::DemiBold), small = theme::body(12);
    p.setFont(name);
    p.setPen(c.fg);
    const QString shown = QFontMetrics(name).elidedText(text(), Qt::ElideRight, top.width());
    p.drawText(top, Qt::AlignLeft | Qt::AlignVCenter, shown);
    const int room = top.width() - QFontMetrics(name).horizontalAdvance(shown) - 14;
    p.setFont(small);
    p.setPen(c.fg3);
    if (room > 40) p.drawText(top, Qt::AlignRight | Qt::AlignVCenter, QFontMetrics(small).elidedText(needs_, Qt::ElideRight, room));
    if (tagline_.isEmpty()) return;
    p.setPen(c.fg);
    p.drawText(QRect(in.left(), in.top() + 18, in.width(), 18), Qt::AlignLeft | Qt::AlignVCenter,
               QFontMetrics(small).elidedText(tagline_, Qt::ElideRight, in.width()));
}

Dot::Dot(QWidget* parent) : QWidget(parent) { setFixedSize(8, 8); }

void Dot::setOn(bool on) {
    on_ = on;
    update();
}

void Dot::paintEvent(QPaintEvent*) {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    p.setPen(Qt::NoPen);
    p.setBrush(on_ ? theme::colours().running : theme::colours().edge);
    p.drawEllipse(rect());
}

QPushButton* button(const QString& text, const char* look) {
    auto* b = new QPushButton(text);
    b->setProperty("look", look);
    const QByteArray l(look);
    if (l == "tab") b->setFont(theme::body(13, QFont::DemiBold));
    else if (l == "left" || l == "right") b->setFont(theme::body(12, QFont::DemiBold));
    else {
        QFont f = theme::heading(l == "primary" ? 13 : 12);
        if (l == "plain") f.setWeight(QFont::DemiBold);
        b->setFont(f);
    }
    if (l != "plain" && l != "primary") b->setCheckable(true);
    b->setAttribute(Qt::WA_LayoutUsesWidgetRect);
    return b;
}

QLabel* label(const char* style, const QFont& font, const QString& text) {
    auto* l = new QLabel(text);
    l->setObjectName(style);
    l->setFont(font);
    l->setWordWrap(true);
    return l;
}

QLabel* fieldName(const QString& text) {
    QLabel* l = label("small", theme::heading(11), text);
    l->setWordWrap(false);
    return l;
}

QWidget* rule() {
    auto* f = new QFrame;
    f->setObjectName("rule");
    f->setFixedHeight(1);
    return f;
}

void clearLayout(QLayout* layout) {
    while (QLayoutItem* i = layout->takeAt(0)) {
        if (QWidget* w = i->widget()) {
            w->hide();
            w->deleteLater();
        } else if (QLayout* l = i->layout()) clearLayout(l);
        delete i;
    }
}
