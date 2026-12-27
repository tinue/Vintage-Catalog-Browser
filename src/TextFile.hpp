// A text file that is edited: UTF-8 in the program, and written back as it was, with its line ends, its byte order
// mark and the end-of-file character of the pocket computers.
#pragma once

#include <QByteArray>
#include <QString>
#include <optional>

namespace files {
std::optional<QByteArray> read(const QString& file);   // nothing: it can't be read
// The whole file or nothing of it. On failure false, with the system's reason.
bool write(const QString& file, const QByteArray& data, QString* error = nullptr);
}  // namespace files

// UTF-8 with any line ends, as text with '\n'.
QString decoded(const QByteArray& bytes, bool* utf8);

struct TextFile {
    QByteArray bytes;       // as they were read
    QString text;           // line ends are '\n'
    bool there = false;
    bool utf8 = false;      // if not, it can't be edited here

    static TextFile read(const QString& file);
    // What to write for this text.
    QByteArray with(const QString& changed) const;

private:
    QByteArray mark_, lineEnd_ = "\n", end_;
};
