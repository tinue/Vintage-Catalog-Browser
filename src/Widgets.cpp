#include "Widgets.hpp"

#include <QComboBox>
#include <QHelpEvent>
#include <QKeyEvent>
#include <QLayout>
#include <QMenu>
#include <QPainter>
#include <QScrollArea>
#include <QToolTip>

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

static constexpr int kFrame = 4, kWidestDisplay = 4 * 164 + 2 * kFrame;

PictureView::PictureView(const QString& file, const QString& caption, int highest, const QStringList& machines, QWidget* parent)
    : QWidget(parent), file_(file), machines_(machines), highest_(highest) {
    setAccessibleName(caption);
    QSizePolicy s(QSizePolicy::Expanding, QSizePolicy::Preferred);
    s.setHeightForWidth(true);
    setSizePolicy(s);
}

PictureView::PictureView(const QImage& picture, const QString& caption, int highest, const QStringList& machines, QWidget* parent)
    : PictureView(QString(), caption, highest, machines, parent) {
    pasted_ = pictures::shown(picture);
}

pictures::Shown PictureView::look() const { return pictures::on(file_.isEmpty() ? pasted_ : pictures::get(file_), machines_); }

bool PictureView::there(const QString& file) { return !pictures::get(file).image.isNull(); }

QSizeF PictureView::paper(int w) const {
    const QSizeF s = look().image.size();
    const double k = qMin(1.0, qMin((w - 2) / s.width(), (highest_ - 2) / s.height()));
    return s * qMax(k, 0.01);
}

int PictureView::heightForWidth(int w) const {
    const auto s = look();
    return s.glass ? qCeil(display(*s.glass, w).height()) : int(paper(w).height()) + 2;
}

QSizeF PictureView::display(const pictures::Glass& g, int w) const {
    return pictures::displaySize(g, qMin(w, kWidestDisplay) - 2 * kFrame, devicePixelRatioF()) + QSizeF(2 * kFrame, 2 * kFrame);
}

bool PictureView::event(QEvent* e) {
#if QT_VERSION >= QT_VERSION_CHECK(6, 6, 0)
    if (e->type() == QEvent::DevicePixelRatioChange) updateGeometry();   // on another screen a display has another size
#endif
    return QWidget::event(e);
}

QSize PictureView::sizeHint() const { return {kWidestDisplay, heightForWidth(kWidestDisplay)}; }

void PictureView::paintEvent(QPaintEvent*) {
    const auto& c = theme::colours();
    const auto s = look();
    QPainter p(this);
    if (s.glass) return pictures::paintDisplay(p, {QPointF(), display(*s.glass, width())}, s, 5, QPen(c.lcdFrame, kFrame));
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

// ── The owner's marks ─────────────────────────────────────────────────────

// In a square of 24.
static const QPolygonF kStar({{12, 1.6}, {15.2, 8.5}, {22.7, 9.4}, {17.2, 14.6}, {18.6, 22}, {12, 18.3}, {5.4, 22}, {6.8, 14.6}, {1.3, 9.4}, {8.8, 8.5}});

static QPen round(const QColor& c, double w) { return QPen(c, w, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin); }

QString mark::word(Work::State s) {
    static const char* const words[] = {"Not checked", "OK", "To do", "Fixed", "Given up"};
    return words[s];
}

QString mark::word(Program::Status s) {
    static const char* const words[] = {"New", "Started", "To do", "Done"};
    return words[s];
}

QString mark::part(Work::Part p) {
    static const char* const words[] = {"Launch", "Program", "Documentation", "Pictures"};
    return words[p];
}

QString mark::stars(int n) { return !n ? QString("Not rated") : n == 1 ? QString("1 star") : QString("%1 stars").arg(n); }

// The marks are drawn in a square of 16.
static void enter(QPainter& p, const QRectF& box) {
    p.save();
    p.setRenderHint(QPainter::Antialiasing);
    p.translate(box.topLeft());
    p.scale(box.width() / 16, box.height() / 16);
    p.setBrush(Qt::NoBrush);
}

void mark::paint(QPainter& p, const QRectF& box, Work::State s, const theme::Colours& c) {
    enter(p, box);
    switch (s) {
        case Work::Unchecked: {
            QPen pen = round(c.fg3, 1.4);
            pen.setDashPattern({2 / 1.4, 2.5 / 1.4});
            p.setPen(pen);
            p.drawEllipse(QPointF(8, 8), 5, 5);
            break;
        }
        case Work::Ok:
            p.setPen(round(c.running, 2));
            p.drawPolyline(QPolygonF({{3, 8.6}, {6.3, 12}, {13, 4.4}}));
            break;
        case Work::Todo:
            p.setPen(round(c.warnInk, 1));
            p.setBrush(c.todo);
            p.drawPolygon(QPolygonF({{8, 1}, {15, 8}, {8, 15}, {1, 8}}));
            p.setPen(round(c.todoInk, 2));
            p.drawLine(QPointF(8, 4.8), QPointF(8, 8.4));
            p.drawPoint(QPointF(8, 11.2));
            break;
        case Work::Fixed:
            p.setPen(Qt::NoPen);
            p.setBrush(c.running);
            p.drawEllipse(QPointF(8, 8), 6.8, 6.8);
            p.setBrush(Qt::NoBrush);
            p.setPen(round(c.field, 2));
            p.drawPolyline(QPolygonF({{4.8, 8.3}, {7, 10.6}, {11.2, 5.8}}));
            break;
        case Work::GivenUp:
            p.setPen(round(c.fg3, 2));
            p.drawLine(QPointF(4, 4), QPointF(12, 12));
            p.drawLine(QPointF(12, 4), QPointF(4, 12));
            break;
    }
    p.restore();
}

void mark::paint(QPainter& p, const QRectF& box, Program::Status s, const theme::Colours& c) {
    if (s == Program::Todo) return paint(p, box, Work::Todo, c);
    if (s == Program::Done) return paint(p, box, Work::Ok, c);
    enter(p, box);
    if (s == Program::New) {
        p.setOpacity(0.55);
        p.setPen(round(c.fg3, 1.1));
        p.drawEllipse(QPointF(8, 8), 2.4, 2.4);
    } else {
        p.setPen(round(c.fg2, 1.4));
        p.drawEllipse(QPointF(8, 8), 5.5, 5.5);
        p.setPen(Qt::NoPen);
        p.setBrush(c.fg2);
        p.drawPie(QRectF(2.5, 2.5, 11, 11), 90 * 16, 180 * 16);
    }
    p.restore();
}

void mark::paintStars(QPainter& p, const QPoint& at, int rating, const theme::Colours& c) {
    p.save();
    p.setRenderHint(QPainter::Antialiasing);
    p.translate(at);
    p.scale(kStars.width() / 130.0, kStars.width() / 130.0);
    p.setPen(Qt::NoPen);
    QColor off = c.fg3;
    off.setAlphaF(0.28f);
    for (int i = 0; i < 5; ++i) {
        p.setBrush(i < rating ? c.star : off);
        p.drawPolygon(kStar);
        p.translate(26.5, 0);
    }
    p.restore();
}

static constexpr int kStarStep = 24, kStarSize = 20, kStarHigh = 26;

Stars::Stars(QWidget* parent) : QWidget(parent) {
    setFocusPolicy(Qt::StrongFocus);
    setMouseTracking(true);
    setCursor(Qt::PointingHandCursor);
    setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
    setAccessibleName("Rating");
    setAccessibleDescription(mark::stars(0));
}

void Stars::setRating(int stars) {
    rating_ = stars;
    setAccessibleDescription(mark::stars(stars));
    updateGeometry();
    update();
}

void Stars::setBrief(bool on) {
    brief_ = on;
    updateGeometry();
    update();
}

QSize Stars::sizeHint() const {
    const int words = brief_ || rating_ ? 0 : 6 + QFontMetrics(theme::body(12)).horizontalAdvance(mark::stars(0)) + 2;
    return {5 * kStarStep + words, kStarHigh};
}

QRect Stars::star(int n) const { return {(n - 1) * kStarStep, 0, kStarStep, kStarHigh}; }

int Stars::at(const QPoint& p) const { return rect().contains(p) && p.x() < 5 * kStarStep ? p.x() / kStarStep + 1 : 0; }

void Stars::paintEvent(QPaintEvent*) {
    const auto& c = theme::colours();
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    for (int n = 1; n <= 5; ++n) {
        p.save();
        p.translate(star(n).left() + (kStarStep - kStarSize) / 2.0, (kStarHigh - kStarSize) / 2.0);
        p.scale(kStarSize / 24.0, kStarSize / 24.0);
        QPen pen = round(n <= rating_ ? c.starEdge : c.fg3, 1.6);
        if (!rating_) pen.setDashPattern({2 / 1.6, 2.4 / 1.6});
        p.setPen(pen);
        QColor fill = c.star;
        if (n <= over_) fill.setAlphaF(0.55f);
        p.setBrush(n <= over_ || n <= rating_ ? QBrush(fill) : QBrush(Qt::NoBrush));
        p.drawPolygon(kStar);
        p.restore();
    }
    if (!brief_ && !rating_) {
        p.setFont(theme::body(12));
        p.setPen(c.fg3);
        p.drawText(rect().adjusted(5 * kStarStep + 6, 0, 0, 0), Qt::AlignLeft | Qt::AlignVCenter, mark::stars(0));
    }
    if (hasFocus() && byKeys_) {
        p.setPen(QPen(c.fg3, 1, Qt::DotLine));
        p.setBrush(Qt::NoBrush);
        p.drawRoundedRect(QRectF(0.5, 0.5, 5 * kStarStep - 1, kStarHigh - 1), 3, 3);
    }
}

bool Stars::event(QEvent* e) {
    if (e->type() == QEvent::ToolTip) {
        auto* h = static_cast<QHelpEvent*>(e);
        const int n = at(h->pos());
        if (n) QToolTip::showText(h->globalPos(), n == rating_ ? "Remove the rating" : mark::stars(n), this, star(n));
        else QToolTip::hideText();
        return true;
    }
    return QWidget::event(e);
}

void Stars::mouseMoveEvent(QMouseEvent* e) {
    if (const int n = at(e->position().toPoint()); n != over_) {
        over_ = n;
        update();
    }
}

void Stars::leaveEvent(QEvent*) {
    over_ = 0;
    update();
}

void Stars::mousePressEvent(QMouseEvent* e) {
    if (e->button() != Qt::LeftButton) return;
    over_ = 0;   // the click shows what it did
    if (const int n = at(e->position().toPoint())) emit rated(n == rating_ ? 0 : n);
}

void Stars::focusInEvent(QFocusEvent* e) {
    byKeys_ = e->reason() == Qt::TabFocusReason || e->reason() == Qt::BacktabFocusReason;
    QWidget::focusInEvent(e);
}

void Stars::keyPressEvent(QKeyEvent* e) {
    int n = -1;
    switch (e->key()) {
        case Qt::Key_Right: case Qt::Key_Up: n = qMin(5, rating_ + 1); break;
        case Qt::Key_Left: case Qt::Key_Down: n = qMax(0, rating_ - 1); break;
        case Qt::Key_Delete: case Qt::Key_Backspace: n = 0; break;
        default:
            if (e->key() >= Qt::Key_0 && e->key() <= Qt::Key_5) n = e->key() - Qt::Key_0;
    }
    if (n < 0) return QWidget::keyPressEvent(e);
    byKeys_ = true;
    update();
    if (n != rating_) emit rated(n);
}

PartButton::PartButton(Work::Part part, QWidget* parent) : QAbstractButton(parent), menu_(new QMenu(this)) {
    setText(mark::part(part));
    setFocusPolicy(Qt::StrongFocus);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    connect(this, &QAbstractButton::clicked, this, &PartButton::open);
    for (int i = 0; i <= Work::GivenUp; ++i) {
        const auto s = Work::State(i);
        QAction* a = menu_->addAction(mark::word(s));
        a->setCheckable(true);
        connect(a, &QAction::triggered, this, [this, s] {
            if (s != state_) emit changed(s);
        });
    }
    setState(Work::Unchecked);
}

void PartButton::setState(Work::State s) {
    state_ = s;
    const QString both = text() + ": " + mark::word(s);
    setAccessibleName(both);
    setToolTip(both);
    update();
}

void PartButton::setSize(Size s) {
    if (s == size_) return;
    size_ = s;
    updateGeometry();
    update();
}

void PartButton::open() {
    const auto actions = menu_->actions();
    for (qsizetype i = 0; i < actions.size(); ++i) {
        QPixmap m(QSize(16, 16) * devicePixelRatioF());
        m.setDevicePixelRatio(devicePixelRatioF());
        m.fill(Qt::transparent);
        QPainter p(&m);
        mark::paint(p, {0, 0, 16, 16}, Work::State(i), theme::colours());
        p.end();
        actions[i]->setIcon(m);
        actions[i]->setIconVisibleInMenu(true);
        actions[i]->setChecked(i == state_);
    }
    // Above it: below is the end of the window.
    menu_->popup(mapToGlobal(QPoint(0, -menu_->sizeHint().height() - 4)), actions[state_]);
}

void PartButton::keyPressEvent(QKeyEvent* e) {
    if (e->key() == Qt::Key_Down || e->key() == Qt::Key_Up) open();
    else QAbstractButton::keyPressEvent(e);
}

QFont PartButton::font() const { return theme::body(size_ == Wide ? 13 : size_ == Narrow ? 12 : 11, QFont::DemiBold); }

static constexpr int kMark = 15;

QSize PartButton::sizeHint() const {
    const int gap = size_ == Wide ? 6 : size_ == Narrow ? 4 : 3, edge = size_ == Wide ? 9 : size_ == Narrow ? 6 : 4;
    return {2 * edge + kMark + gap + QFontMetrics(font()).horizontalAdvance(text()) + 1, size_ == Wide ? 38 : 28};
}

void PartButton::paintEvent(QPaintEvent*) {
    const auto& c = theme::colours();
    const bool todo = state_ == Work::Todo;
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    p.setPen(hasFocus() ? c.accent : c.edge);
    p.setBrush(todo ? c.warnBg : isDown() ? c.well : c.field);
    p.drawRoundedRect(QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5), 4, 4);
    const int gap = size_ == Wide ? 6 : size_ == Narrow ? 4 : 3;
    const int words = QFontMetrics(font()).horizontalAdvance(text()) + 1;
    const int left = size_ == Wide ? 9 : qMax(3, (width() - kMark - gap - words) / 2);
    mark::paint(p, QRectF(left, (height() - kMark) / 2.0, kMark, kMark), state_, c);
    QRect in(left + kMark + gap, 0, width() - left - kMark - gap - 2, height());
    p.setFont(font());
    p.setPen(todo ? c.warnInk : c.fg);
    const auto line = [&](const QRect& r, const QString& s) {
        p.drawText(r, Qt::AlignLeft | Qt::AlignVCenter, p.fontMetrics().elidedText(s, Qt::ElideRight, r.width()));
    };
    if (size_ != Wide) return line(in, text());
    line({in.left(), 3, in.width(), 18}, text());
    p.setFont(theme::body(12));
    p.setPen(todo ? c.warnInk : c.fg3);
    line({in.left(), 19, in.width(), 15}, mark::word(state_));
}

PartsRow::PartsRow(QWidget* parent) : QWidget(parent) {
    auto* h = new QHBoxLayout(this);
    h->setContentsMargins(0, 0, 0, 0);
    h->setSpacing(6);
    for (int i = 0; i < Work::kParts; ++i) {
        const auto part = Work::Part(i);
        parts_[i] = new PartButton(part);
        h->addWidget(parts_[i]);
        connect(parts_[i], &PartButton::changed, this, [this, part](Work::State s) { emit changed(part, s); });
    }
}

void PartsRow::show(const Work& w) {
    for (int i = 0; i < Work::kParts; ++i) parts_[i]->setState(w.parts[i]);
}

void PartsRow::resizeEvent(QResizeEvent*) {
    const auto s = width() > 560 ? PartButton::Wide : width() > 380 ? PartButton::Narrow : PartButton::Narrowest;
    layout()->setSpacing(s == PartButton::Narrowest ? 4 : 6);
    for (PartButton* b : parts_) b->setSize(s);
}

CategoryButton::CategoryButton(const QString& heading, bool star, QWidget* parent) : QAbstractButton(parent), star_(star) {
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
    const QRect box(0, 0, width(), kHigh);
    if (star_) p.fillRect(0, kHigh + 4, width(), 1, c.hair);
    if (isChecked()) {
        p.setPen(Qt::NoPen);
        p.setBrush(c.accent);
        p.drawRoundedRect(box, 4, 4);
    }
    paintFocus(p, this);
    p.setPen(isChecked() ? c.onAccent : c.fg);
    const QFont f = theme::body(13, isChecked() ? QFont::DemiBold : QFont::Normal);
    p.setFont(f);
    QRect in = box.adjusted(8, 0, -8, 0);
    if (star_) {
        p.save();
        p.translate(in.left(), in.center().y() - 6);
        p.scale(13 / 24.0, 13 / 24.0);
        p.setBrush(p.pen().color());
        p.setPen(Qt::NoPen);
        p.drawPolygon(kStar);
        p.restore();
        in.setLeft(in.left() + 19);
    }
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

FlowLayout::FlowLayout(QWidget* parent, int spacing) : QLayout(parent) {
    setContentsMargins(0, 0, 0, 0);
    setSpacing(spacing);
}

FlowLayout::~FlowLayout() { qDeleteAll(items_); }

QSize FlowLayout::minimumSize() const {
    QSize s;
    for (const QLayoutItem* i : items_) s = s.expandedTo(i->minimumSize());
    return s;
}

void FlowLayout::setGeometry(const QRect& r) {
    QLayout::setGeometry(r);
    arrange(r, true);
}

int FlowLayout::arrange(const QRect& r, bool move) const {
    int x = r.x(), y = r.y(), high = 0;
    for (QLayoutItem* i : items_) {
        if (i->isEmpty()) continue;
        const QSize s = i->sizeHint();
        if (x > r.x() && x + s.width() > r.x() + r.width()) {
            x = r.x();
            y += high + spacing();
            high = 0;
        }
        if (move) i->setGeometry({QPoint(x, y), s});
        x += s.width() + spacing();
        high = qMax(high, s.height());
    }
    return y + high - r.y();
}

QWidget* emptyState(const QString& title, const QStringList& paragraphs, const QList<QPair<QString, std::function<void()>>>& buttons) {
    auto* w = new QWidget;
    auto* v = new QVBoxLayout(w);
    v->setContentsMargins(0, 12, 0, 12);
    v->setSpacing(12);
    QLabel* t = label("", theme::body(14, QFont::DemiBold), title);
    t->setTextFormat(Qt::PlainText);
    v->addWidget(t);
    for (const QString& p : paragraphs) v->addWidget(label("", theme::body(13), p));
    auto* row = new QHBoxLayout;
    row->setSpacing(8);
    for (const auto& [text, clicked] : buttons) {
        auto* b = button(text);
        QObject::connect(b, &QPushButton::clicked, w, clicked);
        row->addWidget(b);
    }
    row->addStretch();
    v->addLayout(row);
    v->addStretch();
    return w;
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
    if (l == "tab" || l == "left" || l == "right") b->setCheckable(true);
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

QComboBox* choice(const QString& name, int letters) {
    auto* b = new QComboBox;
    b->setAccessibleName(name);
    b->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    b->setMinimumContentsLength(letters);
    return b;
}

QScrollArea* scrollArea(QLayout* rows) {
    auto* area = new QScrollArea;
    area->setObjectName("rows");
    area->setWidgetResizable(true);
    area->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    auto* inside = new QWidget;
    inside->setObjectName("inside");
    inside->setAttribute(Qt::WA_StyledBackground);
    inside->setLayout(rows);
    area->setWidget(inside);
    return area;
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
