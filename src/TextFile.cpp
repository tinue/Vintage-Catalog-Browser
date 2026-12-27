#include "TextFile.hpp"

#include <QFile>
#include <QSaveFile>
#include <QStringDecoder>

std::optional<QByteArray> files::read(const QString& file, QString* error) {
    QFile f(file);
    if (f.open(QIODevice::ReadOnly)) return f.readAll();
    if (error) *error = f.errorString();
    return {};
}

bool files::write(const QString& file, const QByteArray& data, QString* error) {
    QSaveFile f(file);
    f.setDirectWriteFallback(true);   // a folder where no other file can be made
    if (f.open(QIODevice::WriteOnly) && f.write(data) == data.size() && f.commit()) return true;
    if (error) *error = f.errorString();
    return false;
}

QString decoded(const QByteArray& bytes, bool* utf8) {
    QStringDecoder d(QStringDecoder::Utf8, QStringDecoder::Flag::Stateless);
    QString text = d.decode(bytes);
    *utf8 = !d.hasError();
    return text.replace("\r\n", "\n").replace('\r', '\n');
}

TextFile TextFile::read(const QString& file) {
    TextFile t;
    const auto data = files::read(file);
    if (!data) return t;
    t.there = true;
    t.bytes = *data;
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
    t.text = decoded(b, &t.utf8);
    if (b.contains('\0')) t.utf8 = false;
    return t;
}

QByteArray TextFile::with(const QString& changed) const {
    if (there && changed == text) return bytes;
    return mark_ + changed.toUtf8().replace("\n", lineEnd_) + end_;
}
