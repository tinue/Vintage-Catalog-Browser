# Memory test

The display shows the result of two passes: `0` means that the memory is good, `1` a fault, `2` that the test did not
run. To test again, type `X=2` and then the `CALL` of your computer from the table below; `X` shows the result.

## One source for all editions

The test runs on the PC-1500 and the PC-1500A, with different modules or none. Still there is only one source,
`memtest.asm`. The assembler, cuasm, makes the right program for each setup from it.

### What differs

The test itself is the same everywhere. It asks the computer where the free memory begins and ends, so it needs no
list of memory sizes. Only the place of the program differs, because each setup has its free memory elsewhere:

| Setup | Program starts at | First | Then |
|---|---|---|---|
| PC-1500 | `&40C5` | `NEW&417D` | `CALL&40C5,X` |
| PC-1500 with CE-155 | `&38C5` | `NEW&397D` | `CALL&38C5,X` |
| PC-1500 with CE-161 | `&00C5` | `NEW&017D` | `CALL&C5,X` |
| PC-1500 with CE-1638 or CE-163F | `&0112` | `NEW&01CA` | `CALL&112,X` |
| PC-1500A, any module or none | `&7C01` | | `CALL&7C01,X` |

`NEW` keeps BASIC away from the program, or the test would overwrite itself. The PC-1500A doesn't need it: its
machine-language area is out of BASIC's reach.

The program can't simply be moved, because it contains its own addresses. So it has to be assembled for each place.

### Name the setup: `.machine` and `.mem`

Two lines of the source say what it is assembled for:

```
            .machine pc1500
            .mem     ce155
```

`.machine` names the computer, `.mem` the memory module. Without a module, there is no `.mem` line; in `memtest.asm` it
has a `;` in front, which makes it a comment. Neither line puts a byte into the program. They are there for the
conditions below, and for the tools that load the program: these see which computer it is for.

### Choose the address: `.if`

The next lines ask for these names and set the start address (`.org`):

```
            .if     machine(pc1500a)
            .org    0x7C01
            .elif   mem(ce163f) || mem(ce1638)
            .org    0x0112
            .elif   mem(ce161)
            .org    0x00C5
            .elif   mem(ce155)
            .org    0x38C5
            .elif   mem(ce151)
            .assert 0, "no place for the CE-151 yet"
            .else
            .org    0x40C5
            .endif
```

- cuasm goes from top to bottom and takes the first condition that is true. It skips all other branches as if they
  weren't there. `||` means *or*.
- The PC-1500A comes first, so there the module makes no difference.
- `.else` is the PC-1500 without a module.
- `.assert 0` stops with an error message. This is better than a program for the CE-151 at a wrong address.

The conditions work while the program is assembled, not while it runs. The finished program contains only the one
address that was chosen, and is just as short as one written for this setup alone: 184 bytes in every edition.

Any line can stand in such a condition, not only an address. Further down, the source uses one for the hint to type
`NEW`, which it leaves out for the PC-1500A:

```
            .if     !machine(pc1500a)
            .usage  "NEW &{CODE_END}"
            .endif
            .usage  "X=[number of passes]: CALL &{ENTRY},X"
```

`!` means *not*. cuasm fills in the values in braces, so the hint is right for every setup.

### Assemble for another setup

You don't have to change the source. Whoever calls cuasm can name the machine and the module, and this counts in place
of the lines in the source:

| Where | PC-1500A | PC-1500 with CE-155 |
|---|---|---|
| Command line | `cuasm --machine pc1500a memtest.asm` | `cuasm --mem ce155 memtest.asm` |
| Preset, under `program:` | `machine: pc1500a` | `mem: ce155` |

The editions of this example are made in the second way: their presets all load `memtest.asm` and differ in these lines.

For a module that the source doesn't know yet, add another `.elif` with its address. All names, and what else a
condition can do, are in the [description of the cuasm syntax](https://github.com/tinue/Calc-U-Asm/blob/main/docs/syntax.md#10-conditional-assembly).
