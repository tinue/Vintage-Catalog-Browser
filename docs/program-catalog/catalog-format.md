# Program catalog format

> **Draft 10, 2026-12-30.** Open points: §9.

A program catalog describes a collection of programs for vintage pocket computers and calculators, so that software
can browse it and load a program from it. It consists of:

- **one YAML file**, `<name>.catalog.yaml`: everything except the instructions;
- **Markdown files** with the instructions, one for each program or variant;
- the program files, pictures and documents, which stay where they are.

There can be any number of catalogs. One may hold programs for all machines: software that reads it filters by
machine (§3.2). Public and private programs go into separate catalogs: a published catalog holds only programs that
may be passed on, so an entry needs no mark for it. The owner's own marks (§3.3) are removed before a catalog is
published.

[catalog.schema.json](catalog.schema.json) is the formal grammar. `check_catalog.py <file>` checks the grammar and
the rules below that need the files; `--uncatalogued` also lists programs and PDF files that no entry names,
in the folder of the catalog and in its `folders` (§1).

## 1. Syntax

The syntax is the YAML subset of the [Calc-U file formats](https://github.com/tinue/Calc-U/blob/main/docs/formats/README.md):
kebab-case keys, `|` for longer text, no anchors, no folded text, no key twice, unknown keys are an error.
Hex numbers are written `0xC0C5`: `&C0C5` as a value is an anchor in YAML. The subset has no escapes: a text that contains
`"` stands in single quotes, not in double quotes with `\"`.

**Paths** use `/`. A relative path starts at the folder of the catalog file; an absolute path or `~/` reaches
software elsewhere, and `..` is allowed. The spelling, upper and lower case included, is that of the file on disk.

`folders` gives a name to a folder elsewhere, and a path that starts with `$` and that name starts there. When the
catalog or the programs move, only the line in `folders` changes:

```yaml
folders:
  examples: ../../../Calc-U/products/calc-u-1600/examples
programs:
  - id: hanoi
    instructions: pc1600/basic/hanoi.md             # in the folder of the catalog
    load:
      - basic: $examples/pc1600/basic/hanoi.bas     # in the other one
```

A name has the characters `a-z`, `0-9` and `-`. Its folder is a path as above, but does not start with another name. The
names hold for every path in the catalog, not for the links in a Markdown file. Software that writes a path uses the name
for a file in such a folder, but not for one in the catalog's own folder.

**Language.** The catalog's own text (names of categories, taglines, abstracts, details, captions) and new
instructions are in English. Existing instructions and manuals keep their language; `language` of a document names
it (§6.1). The name of a program stays as its author wrote it.

## 2. The file

| Key | Required | Value |
|---|:---:|---|
| `format` | yes | `vintage-program-catalog` |
| `format-version` | yes | `1` |
| `catalog-id` | yes | `a-z`, `0-9`, `-`; differs from the other catalogs and is never changed: software keeps what it knows about a program, such as how often it was launched, under this ID and the program's |
| `catalog-name` | yes | Name of the collection |
| `description` | no | One line |
| `folders` | no | Name: folder, for paths that start with `$name/` (§1) |
| `categories` | no | Category ID: heading, in the order to show them |
| `programs` | yes | List of programs (§3) |

## 3. A program

| Key | Required | Value |
|---|:---:|---|
| `id` | yes | `a-z`, `0-9`, `-`; unique in the file, never changed: links and favourites use it |
| `name` | yes | `Tetris` |
| `tagline` | yes | One line, at most 80 characters, no full stop |
| `abstract` | yes | One paragraph, Markdown: what it is |
| `details` | no | Markdown, any length: features, history, how it works |
| `screenshots` | no | List of `file`, `caption`; the first one stands for the program |
| `outputs` | no | List of `file`, `caption`: pictures of what it prints or plots. Without `screenshots` the first one stands for the program |
| `instructions` | no | Path of the Markdown file (§6) |
| `documents` | no | The program's own manual and other papers, usually PDF (§6.1) |
| `category` | yes | A category ID |
| `authors` | no | List of names (§3.5) |
| `version` | no | The version, as its author wrote it: `"1.10"` (§3.5) |
| `year` | no | The year in which this version came out: `1993` (§3.5) |
| `language` | no | Languages the program speaks: `[de]` |
| `homepage` | no | Web address of the program's own page, often its GitHub repository (§3.5) |
| `download` | no | Web address where a reader can get the program (§3.5) |
| `source` | no | Where the owner of the catalog got it, if `download` does not say so: a web address or words (§3.5) |
| `rights` | no | One line for the reader; absent means unknown |
| `requires` | yes | What it needs (§4) |
| `optional` | no | What it can use besides (§4) |
| `load` | yes, or `presets` | How to load and start it (§5) |
| `presets` | yes, or `load` | List of Calc-U presets that are known to work, at most one for each machine family, and for each model of the TI-58, TI-58C and TI-59. With the emulator as the target, software may load the one for its machine in place of `load` (§5.2) |
| `source-files` | no | List of the files that are the program, if `load` does not name just them (§5.1) |
| `files` | no | List of related files: whatever else belongs to the program, for example the module definition that a preset names (§5.1) |
| `tested` | no | `emulator`, `hardware` or both: it was started there with these `load` steps, on at least one of its machines |
| `known-problem` | no | One line |
| `rating` | no | The owner's rating, a whole number from `1` to `5` (§3.3) |
| `work` | no | How far the owner's work on the entry is (§3.3) |

### 3.1 Variants

An entry can hold several programs: a list `variants` takes the place of `load`. Typical variants are editions for
other machines, printers or layouts, other languages or load addresses, and a repaired version.

**One entry or several?** Whoever keeps the catalog decides; the format allows both, and no check judges it. A useful
question: would someone who looks for one of them be glad to find the others beside it? Then one entry fits, and its
`tagline` and `abstract` have to be true for all variants. Calendars that print a year and one that prints a month can
share an entry `Calendar`, or be two entries.

A variant is one program as it is loaded, not one machine: if the same file runs on five machines, it is one variant
with five `machines`. One machine can have several variants, for example a calendar for the printer and one for the
plotter.

| Keys of a variant | How they combine with the program's |
|---|---|
| `id`, `name`, `load` | Required, the variant's own; `presets` can stand in place of `load`. `id` is unique within the program |
| `tagline` | Optional: what is special about this variant. Shown beside the program's `tagline` |
| `details`, `screenshots`, `outputs`, `instructions`, `documents` | Add to the program's |
| `authors`, `version`, `year`, `language`, `homepage`, `download`, `source`, `rights`, `requires`, `optional` | Replace the program's, each key as a whole |
| `presets`, `source-files`, `files`, `tested`, `known-problem`, `work` | The variant's own; with `variants`, the program has none |

`rating` belongs to the program; a variant has none.

So whatever holds for all variants stands once, in the program. Variants may name the same picture or instructions.

```yaml
  - id: calendar
    name: Calendar
    tagline: Prints the calendar of a year
    abstract: |
      Asks for a year and prints its calendar, month by month.
    category: printing
    variants:
      - id: days-down
        name: Days down
        tagline: One row for each day of the week
        outputs:
          - file: img/days-down.png
            caption: The first months of 2027
        instructions: days-down.md
        requires:
          machines: [PC-1403, PC-1403H, PC-1460]
          printer: [CE-126P]
        load:
          - basic: calendar.bas
          - type: RUN
            mode: run
      - id: days-across
        name: Days across
        tagline: Every month as a block, the week across
        outputs:
          - file: img/days-across.png
            caption: The first months of 2027
        instructions: days-across.md
        requires:
          machines: [PC-1360, PC-1475]
          printer: [CE-126P]
        load:
          - basic: calendar-across.bas
          - type: RUN
            mode: run
```

### 3.2 What software shows

- **In the list** a program appears once, however many variants it has.
- **For a chosen machine** only the variants that name it count. Their pictures come before the program's, and the
  first of these pictures stands for the program. Of several variants the first whose `requires` the user's hardware
  meets is the default; the others are offered.
- **Without a machine** all variants are shown, each under its `name` with its machines, pictures and instructions.

### 3.3 The owner's marks: `rating` and `work`

These keys say what the owner of the catalog thinks of a program and has done with it. They are personal, unlike
`tested` and `known-problem`, which are facts for every reader.

```yaml
    rating: 5
    work:
      launch: ok
      program: fixed
      documentation: todo
      pictures: ok
      note: Explain the scoring
```

**`rating`** is a whole number from 1 to 5, shown as stars. Without the key the program is not rated, which is not a low
rating. Software shows the programs with 5 as the category *Favorites*. It is derived: `categories` does not list it,
and each program stays in its own category too.

**`work`** has at least one of these keys:

| Key | Value |
|---|---|
| `launch` | State: do `requires`, `load` and the steps by hand start it correctly? |
| `program` | State: does the program itself work? |
| `documentation` | State: are the catalog's text, the instructions and the documents right and sufficient? |
| `pictures` | State: are the screenshots and outputs there, and good? |
| `note` | One line: what is still to do |

| State | Meaning | Usually followed by |
|---|---|---|
| no key | Not checked yet | `ok`, `todo` |
| `ok` | Checked, nothing had to be done | |
| `todo` | Needs work | `fixed`, `given-up` |
| `fixed` | Needed work, which is done | |
| `given-up` | Can't be repaired | |

Every change of state is allowed, for example from `fixed` back to `todo`.

The **overall status** is derived and not stored. It covers the four parts of all variants of a program; the first line that
applies counts:

1. **To do:** a part is `todo`.
2. **New:** no part has a state.
3. **Done:** every part is `ok`, `fixed` or `given-up`.
4. **Started:** everything else.

Software may change these keys at any time, as the user rates and checks programs. Launching a program changes nothing in
the catalog: how often that was belongs to the computer, and software keeps it in its own settings.

### 3.4 Writing

Other keys are changed only when the user edits them and saves. For every change, software reads the file again, changes the
keys concerned and leaves every other line as it is: comments, order and line ends included. If somebody else has changed
the same keys meanwhile, it asks before it replaces them.

A change of `load` or `requires` makes `tested` untrue, so software removes it unless the user has confirmed the test.

### 3.5 Who made it and where it is from

All of these keys are optional. For many old programs only the author is known, or not even that.

| Program | `homepage` | `download` | `source` |
|---|---|---|---|
| New, on GitHub | The repository | The page of its releases | |
| Old, from a website | | The page or file on that website, or the website itself | |
| Copied out of a post, for example on Facebook | | None: there is no file to download | The address of the post |
| Typed in from a magazine or a book | | | `Nano Ordinateur no. 6/88, page 25` |

`homepage` and `download` are web addresses: `https://…` or `http://…`. Software shows them, and a `source` that is a web
address, as links that open in the web browser. It downloads nothing itself.

`version` is a text and stands in quotes: without them YAML makes `1.1` of `1.10`. The word "Version" does not belong to it.
`year` is the year in which this very version was released or published, for a listing the year of the magazine or book. It
is never guessed. Software that began in 1992 and whose version is of 2026 has `year: 2026`; `details` can tell the rest.

```yaml
    authors: [Ann Example]
    version: "1.10"
    year: 2026
    homepage: https://github.com/example/snake
    download: https://github.com/example/snake/releases
```

## 4. Hardware: `requires` and `optional`

`requires` is the minimum. Whoever has more can run the program too, unless `other` says otherwise.

| Key | Value |
|---|---|
| `machines` | Every machine it runs on, by name: `[PC-1500, PC-1500A]`. Required, in `requires` only. The schema lists the names |
| `ram` | KB of RAM in total, the built-in RAM included |
| `slot-1-ram`, `slot-2-ram` | KB of RAM in this very slot: for code that loads there |
| `slot-1`, `slot-2` | One of these modules in the slot: `[CE-163F]`, for a program made for that module |
| `printer`, `interface`, `disk-drive` | One of these: `[CE-150, CE-1600P]` means either |
| `other` | One line for the reader; software shows it and does not interpret it |

Memory that a machine needs to work at all, such as the RAM card of a PC-1360, is not a requirement of the program.

No machine name stands for another: a program for the PC-1403 and the PC-1403H names both. Where a connection cannot
tell two models apart, software shows the programs of both.

## 5. `load`

A list of steps, carried out in order, on a machine that has just been cold-booted with the required hardware. Its
memory is empty and it waits for input: a first `NEW0` on the PC-1500, or the answer to the ROM's question on other
machines, is the loader's matter. The steps say **what** has to happen. How the bytes get there (serial port, floppy
disk, tape, the emulator) is up to the loader.

| Step | Meaning |
|---|---|
| `basic: <path>` | Put this BASIC program, a listing or tokenized, into the program area, replacing the one there |
| `machine-code: <path>` | Put this code at `address`; with `start`, start it there |
| `assembly: <path>` | Assemble this source (`.asm`) with cuasm, load the result and start it at its `.entry`, if it has one. `machine`, `mem`, `mem1`, `mem2` and `defines` replace the settings in the source, as in a Calc-U preset |
| `store: <path>` | Put this file on a drive of the machine, under the name `as`: `S2:DW.CFG` |
| `type: <line>` | Type the line and ENTER, in `mode: run` or `mode: pro` |
| `note: <line>` | The user does something: insert a disk, set a switch |

- `address` and `start` have the bank in the top byte: `0x180C5` is `80C5` in bank 1.
- If the file has a header, `address` and `start` repeat it, and the checker compares them. They are written all the
  same, so that a reader of the catalog needs no knowledge of file headers.
- Without `start` the code is only loaded. A header that starts the code by itself needs a `start`. The start addresses
  0, `FFFF` and `FFFFFF` in a header mean that it does not.
- Some headers give the start address without its bank. `start` then adds the bank.
- Reserving memory is a `type` step (`NEW "S0:",&2782`), because it differs from machine to machine. On a PC-1600
  whose entry asks for no memory module, the checker makes sure that the code fits into it.

```yaml
load:
  - type: NEW "S0:",&2782
    mode: pro
  - machine-code: Assembler/FILEX13E.BIN
    address: 0xC0C5
    start: 0xC0C5
```

### 5.1 Source and related files: `source-files`, `files`

Two lists tell the reader which files the program is and which others belong to it. Whoever keeps the catalog decides
what stands in which.

| Key | Holds | Examples |
|---|---|---|
| `source-files` | The program | The listing that a preset loads, the edition for another machine |
| `files` | Related files: what a preset needs, and what that was made from | The definition of a memory card, a disk, a configuration file, the preset that makes the disk |

```yaml
source-files:
  - disk-tool/tool.bin
presets:
  - disk-tool/tool.pc1600
files:
  - disk-tool/card.module.yaml
  - disk-tool/samples.floppy.yaml
  - disk-tool/make-media.pc1600
```

- Without `source-files`, the files that the steps of `load` name are the source. With it, only the files in the list are.
- Any type of file is allowed in both lists. A check notices when one is missing.
- The lists are for the reader. Launching does not use them: a preset finds its files itself, by paths relative to its own
  folder.
- Software shows the lists as they are. It does not read a preset or another file to complete, sort or check them. Related
  files are only to read.

### 5.2 Presets without steps: calculators

A program of a TI-58, TI-58C or TI-59 is a list of key codes, and its preset (`.ti58`, `.ti58c`, `.ti59`) holds it, together
with the module, the partition, the data registers and the keys to press. There is no other file and no step that could load
one, so such an entry has `presets` and no `load`. Every machine it names has a preset of its own type.

```yaml
    requires:
      machines: [TI-59]
      slot-1: [ML]
      printer: [PC-100C]
    presets:
      - sum.ti59
```

`slot-1` is the Solid State Software module; `[ML]` is the Master Library, which came with the calculator. An entry for another
machine may leave out `load` too, if its preset says everything. It then starts only on machines that a preset is for.

## 6. Instructions

A Markdown file (GitHub flavour, UTF-8) that explains how to use the program once it runs: goal, keys, screens.
Loading does not belong there, since `load` has it. Diagrams are Mermaid blocks or SVG; pictures are linked with
paths relative to the Markdown file.

### 6.1 Documents: the program's own manual

Many programs come with a manual of their own, usually a PDF. It stays as it is and is catalogued under `documents`,
the most important one first:

| Key | Required | Value |
|---|:---:|---|
| `file` | or `url` | Path of a `.pdf`, `.md`, `.txt`, `.png` or `.jpg` file |
| `url` | or `file` | Web address of a manual that is not on the disk: `https://…` |
| `title` | yes | What it is: `Manual`, `Reference card` |
| `language` | no | Its languages: `[de]` |

```yaml
documents:
  - file: Assembler/TCALL/TCALL_Eng.pdf
    title: Manual
    language: [en]
  - file: Assembler/TCALL/TCALL_Ger.pdf
    title: Manual
    language: [de]
```

Software lists the documents with the program and opens one when the user asks for it. How is its own decision: show it
itself, or hand it to the system's viewer (Preview on the Mac). It opens only the file types above, so a catalog from
somebody else cannot make it start a program. A `url` opens in the web browser.

`instructions` and `documents` go together: the instructions are the short text to read beside the running program, the
manual is the full one. A program that has only its manual needs no instructions; software then offers the manual in
their place.

## 7. Example

```yaml
format: vintage-program-catalog
format-version: 1
catalog-id: pc-1600-programs
catalog-name: PC-1600 programs

categories:
  games: Games

programs:
  - id: tetris
    name: Tetris
    tagline: Falling-blocks puzzle game
    abstract: |
      The classic game, turned on its side to fit the small screen of the PC-1600.
    screenshots:
      - file: Basic/Spiele/img/TETRIS.png
        caption: A piece falls to the left
    instructions: Basic/Spiele/TETRIS.md
    category: games
    authors: [Christian Vogg]
    language: [en]
    requires:
      machines: [PC-1600]
    load:
      - basic: Basic/Spiele/TETRIS.BAS
      - type: RUN
        mode: run
    tested: [emulator]
```

## 8. Checks

`check_catalog.py` compares headers for the PC-1600 only. Machine code for other machines is checked for its file, not
for its addresses.

## 9. Open points

1. **Reserve on a PC-1600 with a RAM module.** `NEW "S0:"` then reserves in the module, not at `C0C5`. Code at `C0C5`
   starts all the same, but nothing keeps a BASIC program loaded later off it.
2. **Several catalogs at once.** Software can open more than one. Whether a catalog can also include others is left
   until a collection is split.
