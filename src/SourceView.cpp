#include "SourceView.hpp"

#include <QComboBox>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMimeData>
#include <QMouseEvent>
#include <QPainter>
#include <QPushButton>
#include <QScrollBar>
#include <QSignalBlocker>
#include <QSyntaxHighlighter>
#include <QTextBlock>

#include "Paths.hpp"
#include "Text.hpp"
#include "TextFile.hpp"
#include "Theme.hpp"
#include "Widgets.hpp"

static constexpr int kNumbers = 56;

namespace {

class Colouring : public QSyntaxHighlighter {
public:
    Colouring(QTextDocument* d, const Listing* l) : QSyntaxHighlighter(d), listing_(l) {}

protected:
    void highlightBlock(const QString&) override {
        const auto& c = theme::colours();
        const int line = currentBlock().blockNumber();
        if (line >= listing_->lines.size()) return;
        for (const Listing::Part& p : listing_->lines[line].parts) {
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

private:
    const Listing* listing_;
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
    new Colouring(document(), &listing_);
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

static Listing listingOf(SourceFile::Format format, const QString& text) {
    switch (format) {
        case SourceFile::Yaml: return Listing::yaml(text);
        case SourceFile::Assembly: return Listing::assembly(text);
        case SourceFile::Plain: return Listing::plain(text);
        default: return Listing::basic(text);
    }
}

SourceView::SourceView(const Empty& empty, QWidget* parent) : QWidget(parent), empty_(empty) {
    auto* v = new QVBoxLayout(this);
    v->setContentsMargins(0, 10, 0, 10);
    auto* top = new QHBoxLayout;
    name_ = label("", theme::mono(13, QFont::DemiBold));
    name_->setWordWrap(false);
    files_ = new QComboBox;
    files_->setAccessibleName("Source to show");
    info_ = label("small", theme::body(13));
    find_ = new QLineEdit;
    find_->setPlaceholderText("Find");
    find_->setAccessibleName("Find in the source");
    find_->setClearButtonEnabled(true);
    find_->setFixedWidth(110);
    link_ = button("Change link…");
    top->addWidget(name_);
    top->addWidget(files_);
    top->addWidget(info_, 1);
    top->addWidget(find_);
    top->addWidget(link_);
    edit_ = new ListingEdit;
    why_ = new QWidget;
    whyRows_ = new QVBoxLayout(why_);
    whyRows_->setContentsMargins(0, 0, 0, 0);
    v->addLayout(top);
    v->addWidget(edit_, 1);
    v->addWidget(why_, 1);
    connect(find_, &QLineEdit::textChanged, this, &SourceView::info);
    connect(link_, &QPushButton::clicked, this, &SourceView::linkWanted);
    connect(files_, &QComboBox::activated, this, [this] {
        open();
        emit opened();
    });
}

void SourceView::show(const QList<SourceFile>& files, bool links, int index) {
    all_ = files;
    links_ = links;
    files_->clear();
    int at = 0;
    for (int i = 0; i < files.size(); ++i) {
        files_->addItem(paths::name(files[i].file));
        if (files[i].text()) at = i;   // the last one is what runs
    }
    for (int i = 0; i < files.size(); ++i)
        if (files[i].index == index) at = i;
    files_->setCurrentIndex(files.isEmpty() ? -1 : at);
    files_->setVisible(files.size() > 1);
    {
        const QSignalBlocker quiet(find_);
        find_->clear();
    }
    open();
}

void SourceView::show(const QString& name, const QString& about, const Listing& text) {
    all_.clear();
    for (QWidget* w : std::initializer_list<QWidget*>{files_, link_, why_}) w->hide();
    name_->setText(name);
    about_ = about;
    const int at = edit_->verticalScrollBar()->value();
    edit_->show(text);
    info();
    edit_->verticalScrollBar()->setValue(at);   // a mark has changed: the reader stays at this place
}

std::optional<SourceFile> SourceView::current() const {
    const int i = files_->currentIndex();
    return i >= 0 && i < all_.size() ? std::optional(all_[i]) : std::nullopt;
}

void SourceView::explain(const QString& title, const QStringList& paragraphs, const QString& button, bool link) {
    clearLayout(whyRows_);
    QList<QPair<QString, std::function<void()>>> buttons;
    if (link) buttons.append({button, [this] { emit linkWanted(); }});
    whyRows_->addWidget(emptyState(title, paragraphs, buttons));
}

void SourceView::open() {
    const auto now = current();
    const bool text = now && now->text();
    name_->setVisible(text && all_.size() == 1);
    for (QWidget* w : std::initializer_list<QWidget*>{find_, edit_}) w->setVisible(text);
    link_->setVisible(text && links_);
    info_->setVisible(now.has_value() && (text || all_.size() > 1));
    why_->setVisible(!text);
    about_.clear();
    readOnly_ = links_ ? "There is no text to edit. Change link… names another file" : "There is no text to edit";
    edit_->show({});
    if (!now) {
        readOnly_ = empty_.readOnly;
        explain(empty_.title, {empty_.text}, empty_.button, true);
        return;
    }
    if (now->format == SourceFile::Typed) {
        link_->hide();
        name_->setText("Typed by Launch");
        about_ = text::count(now->typed.size(), "line", "lines") + ", from the steps in Setup";
        readOnly_ = "There is no file. The lines are steps of Launch, in Setup";
        edit_->show(Listing::basic(now->typed.join('\n')));
        return info();
    }
    const QString name = paths::name(now->file);
    name_->setText(name);
    if (now->format == SourceFile::Binary) {
        readOnly_ = "This file has no text";
        explain(name, {"Not a text file, " + text::size(QFileInfo(now->file).size()) + "."}, {}, false);
    } else if (!text) {
        const QFileInfo f(now->file);
        const bool basic = now->format == SourceFile::Tokenized;
        QStringList s{QString(basic ? "Tokenized BASIC" : "Machine code") + (f.isFile() ? ", " + text::size(f.size()) : ". The file is missing") +
                      ". It has no text to edit."};
        if (links_)
            s += basic ? "When you have a listing, link the .bas file here. Launch then loads the listing."
                       : "When you have disassembled it, link the .asm file here. Launch then sends the source to Calc-U-1600, and the "
                         "binary file is no longer needed.";
        explain(name, s, "Change link…", links_);
    } else if (const TextFile f = TextFile::read(now->file); !f.there) {
        about_ = "The file is missing";
        readOnly_ = QString("The file is missing. ") + (now->role == SourceFile::Loaded ? "Change link…" : "Setup") + " names another one";
    } else {
        const Listing l = listingOf(now->format, f.text);
        about_ = text::size(f.bytes.size()) + ", " + text::count(l.lines.size(), "line", "lines") + (f.utf8 ? "" : ", not UTF-8");
        readOnly_ = now->role == SourceFile::Related ? "Related files are only to read" : f.utf8 ? "" : "Only a UTF-8 file can be edited here";
        edit_->show(l);
    }
    info();
}

void SourceView::info() {
    const QString wanted = find_->text();
    const int n = edit_->find(wanted);
    info_->setText(wanted.isEmpty() ? about_ : about_ + QString(", found in %1").arg(n));
}
