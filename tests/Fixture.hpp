// A small catalog in a temporary folder. The real collection is private and changes.
#pragma once

#include <QDir>
#include <QFile>
#include <QImage>
#include <QTemporaryDir>
#include <QTest>

#include "CatalogFile.hpp"

struct Fixture {
    QTemporaryDir dir;
    QString at(const QString& n) const { return QDir(dir.path()).filePath(n); }
    QString file() const { return at("test.catalog.yaml"); }
    void write(const QString& name, const QByteArray& data) const {
        QFile f(at(name));
        if (!f.open(QIODevice::WriteOnly) || f.write(data) != data.size()) qFatal("cannot write %s", qPrintable(name));
    }
    QByteArray read(const QString& name) const {
        QFile f(at(name));
        return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
    }
    // A machine code file for the PC-1600, with its header.
    static QByteArray code(const char* startHex) {
        QByteArray h = QByteArray::fromHex("ff10000010") + QByteArray(6, '\0') + QByteArray::fromHex(startHex);
        return h + QByteArray(15 - h.size(), '\0') + '\x0f' + "code";
    }

    static QByteArray text() {
        return R"(format: vintage-program-catalog
format-version: 1
catalog-id: test
catalog-name: Test
categories:
  games: Games
  tools: Tools
programs:
  - id: snake
    name: Snake
    tagline: Eat and grow
    abstract: |
      First paragraph.

      Second paragraph.
    category: games
    authors: [Ann]
    language: [en]
    instructions: snake.md
    screenshots:
      - { file: snake.png, caption: The title }
    requires:
      machines: [PC-1600]
    load:
      - basic: snake.bas
      - type: RUN
        mode: run
    tested: [emulator]
  - id: disk
    name: Disk Tool
    tagline: Files
    abstract: Copies files.
    category: tools
    language: [de]
    documents:
      - { file: disk.pdf, title: Manual, language: [de] }
    requires:
      machines: [PC-1600, PC-1500]
    variants:
      - id: small
        name: Small
        load:
          - machine-code: started.bin
            address: 0xC000
      - id: big
        name: Big
        requires:
          machines: [PC-1600]
          ram: 80
        load:
          - type: NEW 1
            mode: pro
          - machine-code: plain.bin
            address: 0xC100
            start: 0xC110
  - id: byhand
    name: By Hand
    tagline: Needs you
    abstract: Needs a disk.
    category: tools
    requires:
      machines: [PC-1600]
    known-problem: It is slow
    load:
      - basic: snake.bas
      - note: Insert the disk
)";
    }
    // One more entry, for a calculator: a preset and no steps.
    static QByteArray calculator() {
        return R"(  - id: sum
    name: Sum
    tagline: Adds numbers
    abstract: Adds.
    category: tools
    requires:
      machines: [TI-59]
      slot-1: [ML]
      printer: [PC-100C]
    presets:
      - sum.ti59
)";
    }
    Fixture() {
        write("test.catalog.yaml", text());
        write("snake.bas", "10 REM snake\r\n20 GOTO 40\r\n30 PRINT \"GOTO 10\"\r\n40 GOSUB 10,30:END\r\n\x1a");
        write("snake.md", "# Snake\n\nPress `F1`, see `game.bas`.\n\n```mermaid\ngraph TD\n```\n\n| Key | Does |\n|---|---|\n| `A` | left |\n\n[other](other.md) [web](https://example.org)\n");
        write("started.bin", code("00c000"));
        write("plain.bin", "code");
        write("disk.pdf", "%PDF-");
        QImage i(312, 64, QImage::Format_RGB32);
        i.fill(0xe0e0e0);
        i.setPixel(0, 0, 0);
        i.save(at("snake.png"));
    }
    Catalog catalog() const {
        CatalogFile f;
        QString error;
        if (!CatalogFile::read(file(), &f, &error)) qFatal("%s", qPrintable(error));
        return f.catalog;
    }
};
