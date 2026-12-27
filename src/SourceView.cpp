#include "SourceView.hpp"

#include <QComboBox>
#include <QFile>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMimeData>
#include <QMouseEvent>
#include <QPainter>
#include <QSignalBlocker>
#include <QSyntaxHighlighter>
#include <QTextBlock>

#include "Paths.hpp"
#include "Text.hpp"
#include "Theme.hpp"
#include "Widgets.hpp"

static constexpr int kNumbers = 56;

namespace {

class Colouring : public QSyntaxHighlighter {
public:
    using QSyntaxHighlighter::QSyntaxHighlighter;

protected:
    void highlightBlock(const QString& text) override {
        const auto& c = theme::colours();
        for (const Listing::Part& p : Listing::parts(text)) {
            QTextCharFormat f;
            switch (p.look) {
                case Listing::Keyword:
                    f.setForeground(c.keyword);
                    f.setFontWeight(QFont::DemiBold);
                    break;
                case Listing::String: f.setForeground(c.string); break;
                case Listing::Remark:
                    f.setForeground(c.fg3);
                    f.setFontItalic(true);
                    break;
                case Listing::Jump:
                    f.setForeground(c.number);
                    f.setFontUnderline(true);
                    break;
                case Listing::Plain: break;
            }
            setFormat(p.start, p.length, f);
        }
    }
};

class Numbers : public QWidget {
public:
    explicit Numbers(ListingEdit* edit) : QWidget(edit), edit_(edit) {}

protected:
    void paintEvent(QPaintEvent* e) override { edit_->paintNumbers(e); }

private:
    ListingEdit* edit_;
};

}  // namespace

ListingEdit::ListingEdit(QWidget* parent) : QPlainTextEdit(parent), numbers_(new Numbers(this)) {
    setObjectName("listing");
    setAccessibleName("Listing");
    setReadOnly(true);
    setFont(theme::mono(13));
    setWordWrapMode(QTextOption::WrapAnywhere);
    setFrameShape(NoFrame);
    setViewportMargins(kNumbers, 0, 0, 0);
    viewport()->setMouseTracking(true);
    new Colouring(document());
    connect(this, &QPlainTextEdit::updateRequest, numbers_, [this](const QRect& r, int dy) {
        if (dy) numbers_->scroll(0, dy);
        else numbers_->update(0, r.y(), kNumbers, r.height());
    });
}

void ListingEdit::show(const Listing& l) {
    listing_ = l;
    at_.clear();
    QStringList s;
    for (const Listing::Line& x : l.lines) s += x.text;
    setPlainText(s.join('\n'));
    mark();
}

int ListingEdit::find(const QString& text) {
    find_ = text;
    mark();
    int n = 0;
    for (int i = 0; i < listing_.lines.size() && !text.isEmpty(); ++i) {
        if (!listing_.lines[i].text.contains(text, Qt::CaseInsensitive)) continue;
        if (!n++) {
            setTextCursor(QTextCursor(document()->findBlockByNumber(i)));
            centerCursor();
        }
    }
    return n;
}

bool ListingEdit::goTo(const QString& number) {
    for (int i = 0; i < listing_.lines.size(); ++i)
        if (listing_.lines[i].number == number) {
            at_ = number;
            mark();
            setTextCursor(QTextCursor(document()->findBlockByNumber(i)));
            centerCursor();
            return true;
        }
    return false;
}

QMimeData* ListingEdit::createMimeDataFromSelection() const {
    auto* m = new QMimeData;
    m->setText(text::copied(textCursor().selectedText()));
    return m;
}

void ListingEdit::mark() {
    QList<QTextEdit::ExtraSelection> all;
    for (int i = 0; i < listing_.lines.size(); ++i) {
        const Listing::Line& l = listing_.lines[i];
        if ((at_.isEmpty() || l.number != at_) && (find_.isEmpty() || !l.text.contains(find_, Qt::CaseInsensitive))) continue;
        QTextEdit::ExtraSelection s;
        s.cursor = QTextCursor(document()->findBlockByNumber(i));
        s.cursor.movePosition(QTextCursor::EndOfBlock, QTextCursor::KeepAnchor);
        s.format.setBackground(theme::colours().found);
        all.append(s);
    }
    setExtraSelections(all);
}

QString ListingEdit::jumpAt(const QPoint& p) const {
    const QTextCursor c = cursorForPosition(p);
    const QRect line = blockBoundingGeometry(c.block()).translated(contentOffset()).toAlignedRect();
    if (!line.contains(p)) return {};
    // The cursor stands between two characters: the one under the mouse is left or right of it.
    const int at = c.positionInBlock() - (p.x() < cursorRect(c).left() ? 1 : 0);
    if (c.block().blockNumber() >= listing_.lines.size()) return {};
    const Listing::Line& l = listing_.lines[c.block().blockNumber()];
    for (const Listing::Part& x : l.parts)
        if (x.look == Listing::Jump && at >= x.start && at < x.start + x.length) return l.text.mid(x.start, x.length);
    return {};
}

void ListingEdit::mouseMoveEvent(QMouseEvent* e) {
    QPlainTextEdit::mouseMoveEvent(e);
    const QString to = jumpAt(e->position().toPoint());
    viewport()->setCursor(to.isEmpty() ? Qt::IBeamCursor : Qt::PointingHandCursor);
    viewport()->setToolTip(to.isEmpty() ? QString() : "Go to line " + to);
}

void ListingEdit::mouseReleaseEvent(QMouseEvent* e) {
    QPlainTextEdit::mouseReleaseEvent(e);
    if (e->button() != Qt::LeftButton || textCursor().hasSelection()) return;
    if (const QString to = jumpAt(e->position().toPoint()); !to.isEmpty()) goTo(to);
}

void ListingEdit::resizeEvent(QResizeEvent* e) {
    QPlainTextEdit::resizeEvent(e);
    numbers_->setGeometry(contentsRect().left(), contentsRect().top(), kNumbers, contentsRect().height());
}

void ListingEdit::paintNumbers(QPaintEvent* e) {
    QPainter p(numbers_);
    p.fillRect(e->rect(), theme::colours().field);
    p.setFont(font());
    p.setPen(theme::colours().fg3);
    for (QTextBlock b = firstVisibleBlock(); b.isValid(); b = b.next()) {
        const QRectF r = blockBoundingGeometry(b).translated(contentOffset());
        if (r.top() > e->rect().bottom()) break;
        if (b.blockNumber() < listing_.lines.size())
            p.drawText(QRectF(0, r.top(), kNumbers - 8, fontMetrics().height()), Qt::AlignRight, listing_.lines[b.blockNumber()].number);
    }
}

SourceView::SourceView(QWidget* parent) : QWidget(parent) {
    auto* v = new QVBoxLayout(this);
    v->setContentsMargins(0, 10, 0, 10);
    auto* top = new QHBoxLayout;
    name_ = label("", theme::mono(13, QFont::DemiBold));
    name_->setWordWrap(false);
    files_ = new QComboBox;
    files_->setAccessibleName("Listing to show");
    info_ = label("small", theme::body(13));
    find_ = new QLineEdit;
    find_->setPlaceholderText("Find");
    find_->setAccessibleName("Find in the listing");
    find_->setClearButtonEnabled(true);
    find_->setFixedWidth(130);
    top->addWidget(name_);
    top->addWidget(files_);
    top->addWidget(info_, 1);
    top->addWidget(find_);
    edit_ = new ListingEdit;
    v->addLayout(top);
    v->addWidget(edit_, 1);
    connect(find_, &QLineEdit::textChanged, this, &SourceView::info);
    connect(files_, &QComboBox::activated, this, [this] { open(files_->currentData().toString()); });
}

void SourceView::show(const QStringList& files) {
    files_->clear();
    for (const QString& f : files) files_->addItem(paths::name(f), f);
    files_->setCurrentIndex(files_->count() - 1);   // the last one is what runs
    files_->setVisible(files.size() > 1);
    name_->setVisible(files.size() == 1);
    {
        const QSignalBlocker quiet(find_);
        find_->clear();
    }
    if (!files.isEmpty()) open(files.last());
}

void SourceView::open(const QString& file) {
    name_->setText(paths::name(file));
    QFile f(file);
    if (!f.open(QIODevice::ReadOnly)) {
        about_ = "The file is missing";
        edit_->show({});
    } else {
        const QByteArray data = f.readAll();
        const Listing l = Listing::read(data);
        about_ = text::size(data.size()) + ", " + text::count(l.lines.size(), "line", "lines") + (l.utf8 ? "" : ", not UTF-8");
        edit_->show(l);
    }
    info();
}

void SourceView::info() {
    const QString wanted = find_->text();
    const int n = edit_->find(wanted);
    info_->setText(wanted.isEmpty() ? about_ : about_ + QString(", found in %1").arg(n));
}
