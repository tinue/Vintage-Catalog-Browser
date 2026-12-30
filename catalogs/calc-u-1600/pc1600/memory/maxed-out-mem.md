# Maximum memory

The example has divided the 64 KB module in slot 2: 32 KB belong to BASIC, and the other 32 KB are the RAM disk `S2:`.
The display shows the free memory, 77370 bytes, and `LOOP.BAS`, a short program saved on the RAM disk.

## First "F", then "M"

Dividing a new module takes two commands, in this order:

1. `INIT"S2:","F"` **formats** the whole module as a RAM disk.
2. `INIT"S2:","M"` gives the first half back to BASIC as **memory**. The second half stays a RAM disk.

`"M"` doesn't create a RAM disk. It can only make one smaller that is already there, and a new module has none: the
computer has added it to BASIC's memory when it was switched on. This is what each order gives:

| Commands | Free memory (`MEM`) | RAM disk (`DSKF"S2:"`) |
|---|---|---|
| None, new module | 77370 | None, `ERROR 160` |
| Only `"M"` | 77370 | None, `ERROR 160` |
| Only `"F"` | 44602 | 62464 |
| **`"F"`, then `"M"`** | **77370** | **30208** |
| `"M"`, then `"F"` | 44602 | 62464 |

- **`"M"` on a new module looks as if it had worked.** There is no error message, and `MEM` shows the 77370 bytes you
  expect. Only when you use the disk, for example with `SAVE"S2:LOOP.BAS"`, does `ERROR 160` tell you that there is none.
- **`"M"` first and `"F"` second** isn't the same either: `"F"` always takes the whole module for the RAM disk, and
  BASIC loses the 32 KB.

## Try it yourself

`INIT` refuses with `ERROR 103` as long as there is a program in memory or a file on the RAM disk. The example has
already cleared the memory, so only the file has to go. **`KILL` deletes it for good.**

```
KILL"S2:LOOP.BAS"
INIT"S2:","F"
MEM
DSKF"S2:"
```

Now the whole module is a RAM disk: 44602 bytes of memory and 62464 bytes on the disk. Then give half of it back:

```
INIT"S2:","M"
MEM
DSKF"S2:"
```

The memory is back at 77370 bytes, and 30208 bytes are left on the disk.

## If it doesn't work

| Display | Reason | What to do |
|---|---|---|
| `ERROR 160` | There is no RAM disk | `INIT"S2:","F"`, then `INIT"S2:","M"` |
| `ERROR 103` | A program is in memory, or a file is on the disk | Save what you need elsewhere. Delete the files with `KILL`, and the program with `NEW` in PRO mode. Then begin again with `"F"` |

After an error, press `CL` before you type the next line.
