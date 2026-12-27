# Sharp Catalog Browser

A desktop program to browse a catalog of programs for Sharp pocket computers and start them in Calc-U-1600.

Open a catalog with **File > Open Catalog…** (a `*.catalog.yaml` file). The program remembers it. After you edit the
catalog, choose **File > Reload**.

**Launch** gives the program to the installed Calc-U-1600. It uses the preset that the catalog names, or makes one from the
entry's `requires` and `load` keys. Only these formal keys count. If the entry has
steps by hand (`note`), Launch loads the program and does not start it: the window lists what you do, in order. If nothing
can be loaded, Launch is off and the line below the button says why. Launching works on macOS only.

**Your marks**, for each program or edition, are saved in the catalog file at once:

- **Rating**: click a star; click the same one again to take the rating away. Programs with 5 stars are the *Favorites*.
- **Work status**: the four buttons below Launch say how far launch, program, documentation and pictures are, and the
  line below them takes a note. The list shows the status of the whole program.
- **Launches** are counted when Calc-U-1600 has opened the program.

Nothing else in the file changes, and what somebody else wrote into it meanwhile stays. If the file can't be written, the
window says so. Launching still works.

## Build

You need CMake, Ninja and Qt 6.5 or later. With Qt's PDF module, manuals also appear inside the window.

```sh
cmake -B build -G Ninja && cmake --build build
ctest --test-dir build
open build/Sharp-Catalog-Browser.app
```

## The catalog format

[docs/program-catalog/catalog-format.md](docs/program-catalog/catalog-format.md) is the specification. The folder also has
the JSON schema and `check_catalog.py`, which checks a catalog.

## Checks on a whole catalog

| Command | What it does |
|---|---|
| `tools/compare_catalog.py build/catalog-tool CATALOG` | Compares what the browser reads with what PyYAML reads |
| `build/catalog-tool presets CATALOG FOLDER` | Writes the preset of every program, and why the others have none |
| `tools/run_presets.py CALCU FOLDER` | Runs these presets in Calc-U's command line harness and lists errors |
| `CATALOG_FILE=CATALOG CATALOG_SHOTS=FOLDER QT_QPA_PLATFORM=cocoa build/WindowTest shots` | Saves pictures of the window, light and dark |
| `CATALOG_FILE=CATALOG CATALOG_LAUNCH=1 QT_QPA_PLATFORM=cocoa build/WindowTest reallyLaunches` | Launches two programs in the installed Calc-U-1600; quit it at the end. It counts these launches in the catalog |

## License

Copyright 2026 Martin Erzberger. Free software under the [GNU General Public License](LICENSE), version 3 or (at your
option) any later version.

The fonts in `fonts/` keep their own license, the SIL Open Font License 1.1: [Archivo](fonts/Archivo-OFL.txt) and
[IBM Plex Mono](fonts/IBMPlexMono-OFL.txt).
