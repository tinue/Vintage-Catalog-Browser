# DiskWorks

DiskWorks copies, renames, deletes, views and starts the files of a drive. Launch opens it with two drives side by
side: the RAM disk `S2:` on the left and the floppy disk `X:` on the right.

The `»` marks the active side, and the file beside it is the current file. Keys and functions work on the active side.
The bottom line shows the functions of `F1` to `F6`, then the active drive and the other one, to which files are copied.

## Moving around

| Key | Action |
|---|---|
| `KBII` | jumps to the other side |
| `↓` `↑` | next, previous file |
| `←` `→` | first, last file |
| `SPACE` | marks the file, or removes the mark |
| `RCL`, `⇕` | inverts all marks, removes all marks |
| `BS` | shows one drive with the file sizes, or both sides again |
| `ENTER` | starts the program; `Y` confirms |
| `MODE` | cancels a question or an input; in the list it ends DiskWorks |

## Functions

They work on the marked files. If none is marked, they take the current file or ask for a name.

| Key | Action |
|---|---|
| `F1` `INF` | shows the free space and the number of files |
| `F2` `CPY` | copies to the other side; `ENTER` keeps the name of a single file, `Y` starts copying marked ones |
| `F3` `KIL` | deletes files, after a question |
| `F4` `MSK` | shows only some files, such as `*.BAS`; `ENTER` without a mask shows all |
| `DEF`, then `F2` `NAM` | renames files |

`DEF` switches between the two levels of the menu.

When files are marked, `KIL` asks `Confirm each? [Y/N]`. **`N` deletes all of them at once**; `MODE` cancels.

## Macros

A macro is one key that presses a row of others. These five come with the example:

| Key | Action |
|---|---|
| `V` | views the current file; `↓` and `↑` scroll, `SML` switches between text and hexadecimal, `MODE` goes back |
| `E` | leaves DiskWorks and lists the current BASIC program, ready to edit |
| `P` | prints the current BASIC program on the plotter and returns to DiskWorks |
| `S` | saves all files of `S2:` to the floppy disk |
| `R` | restores: copies all files of the floppy disk to `S2:` |

- `S` and `R` ask before they overwrite a file: `Y` for yes, `N` for no, `A` for this one and all others.
- After `R` the floppy disk is on the left. `KBII` makes `S2:` the active side again.
- After `V` the menu is on its second level. `DEF` switches back.
- To return after `E`, press `MODE` for RUN mode, save the program, such as with `SAVE"S2:BIO.BAS"`, and type
  `CALL &D000`.

The macros are in the file `DWX.CFG` on `S2:`. The manual explains how to write your own.

## Keeping your files

Every launch starts with the original RAM disk and floppy disk. To keep a changed one, use **Name & Save** in
Calc-U-1600.
