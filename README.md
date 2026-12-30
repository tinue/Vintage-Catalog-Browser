# Vintage Catalog Browser

A desktop program to browse a catalog of programs for vintage pocket computers and calculators and start them in the emulators
Calc-U-1600 (Sharp) and Calc-U-59 (TI-58, TI-58C and TI-59).

Open a catalog with **File > Open Catalog…** (a `*.catalog.yaml` file). The program remembers it. After you change the
file in another program, choose **File > Reload**.

**Launch** gives the program to the installed Calc-U-1600 or Calc-U-59, whichever has its machine. It uses the preset that the catalog names, or makes one from the
entry's `requires` and `load` keys. Only these formal keys count. If the entry has
steps by hand (`note`), Launch loads the program and does not start it: the window lists what you do, in order. If nothing
can be loaded, Launch is off and the line below the button says why. Launching works on macOS only.

**Your marks**, for each program or edition, are saved in the catalog file at once:

- **Rating**: click a star; click the same one again to take the rating away. Programs with 5 stars are the *Favorites*.
- **Work status**: the four buttons below Launch say how far launch, program, documentation and pictures are, and the
  line below them takes a note. The list shows the status of the whole program.

If the file can't be written, the window says so. Launching still works.

**Launches** are counted when the emulator has opened the program. Launching never changes the catalog file: the count is in
the browser's settings, `~/Library/Application Support/Vintage-Catalog-Browser/Vintage-Catalog-Browser.ini`, together with the
recent catalogs and the window's place. It belongs to the catalog's `catalog-id`, so it stays when you move the file.

**The menus** have everything that the buttons do: *View* changes between list, displays and the tabs, *Program* launches,
edits and rates the program that is shown.

## Filter by type of program

| Type of program | Shows the entries that |
|---|---|
| With a program | load at least one program |
| BASIC, Machine code | load such a program, whatever else they load |
| Keystroke program | have a preset for a TI-58, TI-58C or TI-59, which holds the program |
| Preset only | load none: they only set up a machine or type commands |

The steps of Launch decide this. An entry that loads no file but types numbered lines in PRO mode has a BASIC program too;
**Source** shows these lines, but they are edited as steps in Setup. *With their own preset* finds the entries that name a
preset file.

## Authors and links

**About** names the authors, the version, the year in which it came out and where a program is from, as far as the catalog knows it. *Homepage*, *Download* and *From*
open in your web browser when you click them. A program that was copied out of a post or typed in from a magazine has no
*Download*; *From* then links to the post or names the magazine.

## Edit a program

**Edit**, under the stars, opens a form for the tab you are in. **Save** (Cmd+S) writes it, **Cancel** gives it up. If you
go elsewhere with changes, the window asks first.

| Tab | What you edit |
|---|---|
| About | Screenshots, name, tagline, description, category, authors, links and so on. For a program with editions, the form shows what belongs to all of them and what only to this one |
| Instructions | The text of the Markdown file. Without one, **Write instructions** makes a new file, **Link a file…** names one that is there |
| Source | The text of the listing (`.bas`) or assembly source (`.asm`): the files of the steps, or the source files that Setup names. Machine code and tokenized BASIC have no text to edit |
| Preset | The text of the preset file. Setup names the files, adds and removes them. Launch uses a preset in place of the steps, so the two can differ |
| Related Files | Nothing: they are only to read. Whatever else belongs to the program, such as a module definition or a disk that a preset needs. Setup names them |
| Manual | The list of manuals: files or web addresses |
| Setup | Machines, the steps of Launch (a calculator has none: its preset is the program), hardware, source files, presets, related files and whether the program was started with these steps |

- **Paste screenshot**, on About, or Cmd+V anywhere in that form, adds the picture that is on the clipboard: in Calc-U-1600,
  choose **Edit > Copy Screen**, then paste here and type a caption. Save writes its dots as a PNG file beside the program's other
  pictures, or into a folder `img` beside the program. × takes a picture out of the catalog; its file stays.
- For a program of a calculator, copy the paper of the printer in Calc-U-59 and paste that.
- A picture with as many dots as a display has, or a whole multiple, holds just the dots. The browser draws them with the
  gaps and the colours that Calc-U-1600 uses for the machine. Any other picture is shown as it is. The sizes: 156 x 32
  (PC-1600), 156 x 7 (PC-1500), 120 x 7 (PC-1403, 1460), 80 x 7 (PC-1401, 1402, 1421), 150 x 32 (PC-1350, 1360) and
  120 x 14 (PC-1261, 1475). Copy Screen works for the PC-1500 and PC-1600 only.
- **Raw YAML** shows the lines of the entry in the catalog file, with their numbers there. It is only to read.
- **Change link…**, on Instructions and Source, names another file. If Setup names source files, change them there. Files are never moved or deleted.
- When you change the steps, the machines, the needs or the list of presets in Setup, *Started like this on* is cleared. Tick it again after
  a test. Another file for Launch clears it too.
- You decide which files are the source and which are related: name them in Setup, under *Source files* and *Related files*. The
  browser does not look into a preset or any other file for them. Without source files, those of the steps are the source.
- Only UTF-8 files can be edited. Their line ends stay as they are.

Marks and Edit change only the lines concerned in the catalog file: comments, order and everything else stay. If somebody
else has changed the same entry or text file while you were editing, the window asks before it replaces that.

## Build

You need CMake, Ninja and Qt 6.5 or later. With Qt's PDF module, manuals also appear inside the window.

```sh
cmake -B build -G Ninja && cmake --build build
ctest --test-dir build
open build/Vintage-Catalog-Browser.app
```

## Release

With [ReleaseIt](https://github.com/tinue/ReleaseIt); `release.yaml` is its configuration. For macOS on Apple Silicon only
so far, built on the Mac itself.

| Command | What it does |
|---|---|
| `release --local` | Builds the app, signs and notarizes it and installs it in `/Applications`. Nothing goes to GitHub |
| `release` | Runs the tests, does the same and publishes the DMG as a pre-release on GitHub |
| `packaging/macos/make-dmg.sh --no-notarize` | Makes the DMG only, signed: to try the packaging |

**About** shows the version and its build, such as `0.9.0 (pre-7fb686d)`. The version is `APP_VERSION` in `CMakeLists.txt`.
The build is the commit, from the local git at each build. It has no `pre-` once the version's entry in `CHANGELOG.md` has
a date or the commit has the tag `v0.9.0`, and it ends in `-dirty` if there were changes that are not committed.

The app runs on the macOS that its Qt was built for, and later. Homebrew's Qt is for the macOS of the Mac that builds.

## The catalog format

[docs/program-catalog/catalog-format.md](docs/program-catalog/catalog-format.md) is the specification. The folder also has
the JSON schema and `check_catalog.py`, which checks a catalog.

## The catalogs here

`catalogs/` has the catalogs of the example programs of [Calc-U](https://github.com/tinue/Calc-U), with their instructions and
pictures: `calc-u-1600` and `calc-u-59`. The programs themselves stay in Calc-U. The catalogs look for them in
`~/Development/calc-u/Calc-U`; if your checkout is elsewhere, change the line `examples` under `folders` at the top of the
catalog file.

Calc-U's tests check that the catalogs name every example.

## Checks on a whole catalog

| Command | What it does |
|---|---|
| `tools/compare_catalog.py build/catalog-tool CATALOG` | Compares what the browser reads with what PyYAML reads |
| `build/catalog-tool presets CATALOG FOLDER` | Writes the preset of every program, and why the others have none |
| `tools/run_presets.py CALCU FOLDER` | Runs these presets in Calc-U's command line harness and lists errors |
| `CATALOG_FILE=CATALOG build/CatalogTest editsARealCatalog` | Edits every program of the catalog in memory and checks that nothing else changes. `CATALOG_PART=0/6` to `5/6` split it, to run at the same time |
| `CATALOG_FILE=CATALOG CATALOG_SHOTS=FOLDER QT_QPA_PLATFORM=cocoa build/WindowTest shots` | Saves pictures of the window, light and dark. `CATALOG_LOOK=light` or `dark` for one of them |
| `CATALOG_FILE=CATALOG CATALOG_LAUNCH=1 QT_QPA_PLATFORM=cocoa build/WindowTest reallyLaunches` | Launches two programs in the installed Calc-U-1600; quit it at the end. |

## License

Copyright 2026 Martin Erzberger. Free software under the [GNU General Public License](LICENSE), version 3 or (at your
option) any later version.

The fonts in `fonts/` keep their own license, the SIL Open Font License 1.1: [Archivo](fonts/Archivo-OFL.txt) and
[IBM Plex Mono](fonts/IBMPlexMono-OFL.txt).
