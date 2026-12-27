#include "TextFile.hpp"

#include <QFile>
#include <QStringDecoder>

TextFile TextFile::read(const QString& file) {
    TextFile t;
    QFile f(file);
    if (!f.open(QIODevice::ReadOnly)) return t;
    t.there = true;
    t.bytes = f.readAll();
    QByteArray b = t.bytes;
    if (b.startsWith("\xef\xbb\xbf")) {
        t.mark_ = b.left(3);
        b.remove(0, 3);
    }
    while (b.endsWith('\x1a')) {
        t.end_ += '\x1a';
        b.chop(1);
    }
    const qsizetype both = b.count("\r\n"), lf = b.count('\n'), cr = b.count('\r');
    if (both && both * 2 >= lf) t.lineEnd_ = "\r\n";
    else if (cr && !lf) t.lineEnd_ = "\r";
    QStringDecoder utf8(QStringDecoder::Utf8, QStringDecoder::Flag::Stateless);
    t.text = utf8.decode(b);
    t.utf8 = !utf8.hasError() && !b.contains('\0');
    t.text.replace("\r\n", "\n").replace('\r', '\n');
    return t;
}

QByteArray TextFile::with(const QString& changed) const {
    if (there && changed == text) return bytes;
    return mark_ + changed.toUtf8().replace("\n", lineEnd_) + end_;
}
