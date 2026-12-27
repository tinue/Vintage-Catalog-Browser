#include "Markdown.hpp"

#include <QDir>
#include <QFileInfo>
#include <QImageReader>
#include <QRegularExpression>
#include <QTextBlock>
#include <QTextCursor>
#include <QTextDocument>
#include <QTextDocumentFragment>
#include <QTextFrame>
#include <QTextTable>
#include <QUrl>

#include "Paths.hpp"
#include "TextFile.hpp"
#include "Theme.hpp"

namespace markdown {

namespace {

constexpr int kWidest = 420;   // of a picture

bool isCode(const QTextBlock& b) {
    return b.blockFormat().hasProperty(QTextFormat::BlockCodeFence) || b.blockFormat().hasProperty(QTextFormat::BlockCodeLanguage);
}

void colour(QTextCharFormat& f, const QColor& c) { f.setForeground(c); }

void dropFirstHeading(QTextDocument* d) {
    for (QTextBlock b = d->begin(); b.isValid(); b = b.next()) {
        if (b.text().trimmed().isEmpty()) continue;
        if (b.blockFormat().headingLevel() != 1) return;
        QTextCursor c(b);
        c.movePosition(QTextCursor::NextBlock, QTextCursor::KeepAnchor);
        const QTextBlockFormat next = c.blockFormat();
        c.removeSelectedText();
        c.setBlockFormat(next);
        return;
    }
}

// The words: code, key caps, links, pictures. From the end, as key caps get longer.
void words(QTextDocument* d, const QString& folder) {
    static const QRegularExpression key("^(?:[A-Z]{1,7}|[0-9]|[^\\w\\s]|F\\d)$");
    const auto& c = theme::colours();
    struct Piece {
        int at, length;
        QString text;
        QTextCharFormat format;
    };
    QList<Piece> pieces;
    for (QTextBlock b = d->begin(); b.isValid(); b = b.next())
        if (!isCode(b))
            for (auto i = b.begin(); !i.atEnd(); ++i) pieces.prepend({i.fragment().position(), i.fragment().length(), i.fragment().text(), i.fragment().charFormat()});
    for (const Piece& p : pieces) {
        QTextCursor at(d);
        at.setPosition(p.at);
        at.setPosition(p.at + p.length, QTextCursor::KeepAnchor);
        if (p.format.isImageFormat()) {
            QTextImageFormat f = p.format.toImageFormat();
            const QString file = QDir(folder).absoluteFilePath(QUrl(f.name()).path(QUrl::FullyDecoded));
            f.setName(QUrl::fromLocalFile(file).toString());
            if (const QSize s = QImageReader(file).size(); s.width() > kWidest) f.setWidth(kWidest);
            at.setCharFormat(f);
        } else if (p.format.isAnchor()) {
            const QUrl u(p.format.anchorHref());
            QTextCharFormat f = p.format;
            if (u.scheme() == "http" || u.scheme() == "https") {
                colour(f, c.link);
                f.setFontUnderline(true);
            } else {   // to another file: there is nothing here that shows it
                f.setAnchor(false);
                f.setAnchorHref({});
                f.setFontUnderline(false);
                f.clearForeground();
            }
            at.setCharFormat(f);
        } else if (p.format.fontFixedPitch()) {
            QTextCharFormat f;
            const bool cap = key.match(p.text).hasMatch();
            f.setFont(theme::mono(cap ? 12 : 13, cap ? QFont::DemiBold : QFont::Normal));
            if (!cap) {
                at.setCharFormat(f);
                continue;
            }
            colour(f, c.keyInk);
            f.setBackground(c.key);
            const QChar space(QChar::Nbsp);
            at.insertText(space + p.text + space, f);
        }
    }
}

void blocks(QTextDocument* d) {
    for (QTextBlock b = d->begin(); b.isValid(); b = b.next()) {
        if (isCode(b)) continue;
        QTextCursor at(b);
        QTextBlockFormat f = b.blockFormat();
        const bool table = at.currentTable(), item = b.textList();
        f.setLineHeight(118, QTextBlockFormat::ProportionalHeight);
        f.setTopMargin(0);
        f.setBottomMargin(table ? 0 : item ? 4 : 11);
        if (f.headingLevel()) {
            QTextCharFormat h;
            h.setFont(theme::body(16, QFont::Bold));
            h.setProperty(QTextFormat::FontSizeAdjustment, 0);
            at.movePosition(QTextCursor::EndOfBlock, QTextCursor::KeepAnchor);
            at.mergeCharFormat(h);
            f.setTopMargin(8);
            f.setBottomMargin(6);
        }
        if (table) f.setAlignment(Qt::AlignLeft);
        at.setBlockFormat(f);
    }
}

// Each code block goes into a frame that looks like the display.
void code(QTextDocument* d) {
    const auto& c = theme::colours();
    QList<QPair<int, int>> ranges;
    for (QTextBlock b = d->begin(); b.isValid(); b = b.next()) {
        if (!isCode(b)) continue;
        if (!ranges.isEmpty() && ranges.last().second + 1 == b.position()) ranges.last().second = b.position() + b.length() - 1;
        else ranges.append({b.position(), b.position() + b.length() - 1});
    }
    for (qsizetype i = ranges.size() - 1; i >= 0; --i) {
        QTextCursor at(d);
        at.setPosition(ranges[i].first);
        at.setPosition(ranges[i].second, QTextCursor::KeepAnchor);
        QTextCharFormat f;
        f.setFont(theme::mono(13));
        colour(f, c.lcdInk);
        at.setCharFormat(f);
        at.setBlockFormat({});   // also lets long lines wrap
        QTextFrameFormat frame;
        frame.setBackground(c.lcd);
        frame.setBorder(4);
        frame.setBorderStyle(QTextFrameFormat::BorderStyle_Solid);
        frame.setBorderBrush(c.lcdFrame);
        frame.setPadding(8);
        frame.setBottomMargin(11);
        at.insertFrame(frame);
    }
}

void tables(QTextDocument* d) {
    const auto& c = theme::colours();
    for (QTextFrame* frame : d->rootFrame()->childFrames()) {
        auto* t = qobject_cast<QTextTable*>(frame);
        if (!t) continue;
        QTextTableFormat f = t->format();
        f.setBackground(c.field);
        f.setBorder(1);
        f.setBorderBrush(c.hair);
        f.setBorderStyle(QTextFrameFormat::BorderStyle_Solid);
        f.setBorderCollapse(true);
        f.setCellSpacing(0);
        f.setCellPadding(6);
        f.setBottomMargin(11);
        f.setWidth(QTextLength(QTextLength::PercentageLength, 100));
        if (t->columns() == 2)
            f.setColumnWidthConstraints({QTextLength(QTextLength::FixedLength, 104), QTextLength(QTextLength::VariableLength, 0)});
        t->setFormat(f);
        for (int row = 0; row < t->rows(); ++row)
            for (int col = 0; col < t->columns(); ++col) {
                QTextTableCell cell = t->cellAt(row, col);
                QTextTableCellFormat cf;
                if (row) {
                    cf.setTopBorderStyle(QTextFrameFormat::BorderStyle_Solid);
                    cf.setTopBorder(1);
                    cf.setTopBorderBrush(c.hair);
                }
                cell.setFormat(cf);
                if (row) continue;
                QTextCursor at = cell.firstCursorPosition();
                at.setPosition(cell.lastCursorPosition().position(), QTextCursor::KeepAnchor);
                QTextCharFormat bold;
                bold.setFontWeight(QFont::DemiBold);
                at.mergeCharFormat(bold);
            }
    }
}

// A document needs a line before and after each frame. Those that hold nothing get no height.
void closeGaps(QTextDocument* d) {
    QList<int> edges;
    for (const QTextFrame* f : d->rootFrame()->childFrames()) edges += {f->firstPosition() - 1, f->lastPosition() + 1};
    for (int at : edges) {
        const QTextBlock b = d->findBlock(at);
        if (!b.isValid() || !b.text().isEmpty()) continue;
        QTextBlockFormat f;
        f.setLineHeight(1, QTextBlockFormat::FixedHeight);
        QTextCharFormat tiny;
        tiny.setFont(theme::body(1));
        QTextCursor c(b);
        c.setBlockFormat(f);
        c.setBlockCharFormat(tiny);
    }
}

}  // namespace

void show(const QString& text, const QString& folder, QTextDocument* out) {
    out->clear();
    out->setDefaultFont(theme::body(14));
    out->setMarkdown(text, QTextDocument::MarkdownDialectGitHub);
    dropFirstHeading(out);
    words(out, folder);
    blocks(out);
    tables(out);
    code(out);
    closeGaps(out);
}

bool show(const QStringList& files, QTextDocument* out, QString* missing) {
    out->clear();
    out->setDefaultFont(theme::body(14));
    for (const QString& file : files) {
        const auto data = files::read(file);
        if (!data) {
            *missing = paths::name(file);
            return false;
        }
        const QString text = QString::fromUtf8(*data), folder = QFileInfo(file).path();
        if (files.size() == 1) {
            show(text, folder, out);
            break;
        }
        QTextDocument one;
        show(text, folder, &one);
        QTextCursor end(out);
        end.movePosition(QTextCursor::End);
        if (!out->isEmpty()) end.insertBlock();
        end.insertFragment(QTextDocumentFragment(&one));
    }
    return true;
}

}  // namespace markdown
