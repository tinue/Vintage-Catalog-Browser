# Flash of the CE-163F

The CE-163F has 16 banks of 16 KB. Banks 0 to 7 are RAM, banks 8 to 15 are flash memory: it keeps its contents without
a battery, but a `POKE` alone can't change it. The example has already written one byte to the flash memory and erased
it again. Here you repeat this by hand and see what each step does.

Type every line as it stands and press `ENTER`. RUN and PRO mode both work. After a `PEEK` just type the next line; the
value disappears by itself.

> **Only do this on a module whose bank 9 you don't need.** Step 5 erases the first 4 KB of the bank: the beginning of a
> program there, and the routine at `&E3` that switches to another bank. Never try it in bank 8, which holds the
> firmware.

## 1. Go to bank 9

```
POKE &6809,0
PEEK &200
```

The computer sees one bank at a time, at the addresses `&0` to `&3FFF`. A `POKE` changes the bank. Only its address
counts, not the value: its last hexadecimal digit is the bank number. The rest depends on the computer:

| Computer | Bank 0 | Bank 9 |
|---|---|---|
| PC-1500A | `POKE &6800,0` | `POKE &6809,0` |
| PC-1500 | `POKE &5800,0` | `POKE &5809,0` |

The example runs on the PC-1500A, and so all lines here are for the PC-1500A. On a PC-1500, use the addresses of the
second row to change the bank; all other lines stay the same.

The display shows `255`. Erased flash memory has all bits set to 1, and that is 255 in every byte.

## 2. Try a plain POKE

```
POKE &200,&5A
PEEK &200
```

Still `255`, and no error message: the flash chip ignores the `POKE`. This protects it from programs that go wrong.

## 3. Unlock the chip and write

```
POKE &1555,&AA
POKE &2AAA,&55
POKE &1555,&A0
POKE &200,&5A
PEEK &200
```

Now the display shows `90`, which is `&5A`. The first three lines store nothing. The chip recognises them as a command:

| Line | Meaning |
|---|---|
| `&AA` to `&1555`, `&55` to `&2AAA` | Unlock |
| `&A0` to `&1555` | Command: write one byte |
| `&5A` to `&200` | The byte and its address |

The chip is locked again after this one byte. The next byte needs all four lines again.

## 4. Write over it

```
POKE &1555,&AA
POKE &2AAA,&55
POKE &1555,&A0
POKE &200,&0F
PEEK &200
```

This step is not in the example. You would expect `15`, but the display shows `10`. Writing can only turn a 1 into
a 0, never a 0 into a 1. What remains are the bits that are 1 in both values:

| Value | Bits |
|---|---|
| `&5A` = 90 | `0101 1010` |
| `&0F` = 15 | `0000 1111` |
| Result = 10 | `0000 1010` |

To store any value you like, you have to erase first.

## 5. Erase the sector

```
POKE &1555,&AA
POKE &2AAA,&55
POKE &1555,&80
POKE &1555,&AA
POKE &2AAA,&55
POKE &200,&30
PEEK &200
```

The display shows `255` again. Erasing needs the unlock lines twice:

| Line | Meaning |
|---|---|
| `&AA` to `&1555`, `&55` to `&2AAA` | Unlock |
| `&80` to `&1555` | Command: prepare to erase |
| `&AA` to `&1555`, `&55` to `&2AAA` | Unlock again |
| `&30` to `&200` | Erase the sector that contains `&200` |

The chip can't erase a single byte, only a sector of 4 KB: here everything from `&0` to `&FFF` in bank 9.

## 6. Go back to bank 0

```
POKE &6800,0
```

This too is for the PC-1500A; on a PC-1500 it is `POKE &5800,0`. Take care not to type `&6808` or `&5808`: that is
bank 8 with the firmware.

BASIC keeps its program in bank 0, so go back there before you enter or run one. This is also why you type all the
lines by hand: a program that changes the bank takes itself out of the memory while it runs.

## If a value is wrong

- After an `ERROR`, press `CL` and type the line again.
- If you left out or mistyped a line of a sequence, start again with its first line.
- If `PEEK &200` shows `255` after step 3, go to bank 9 again (`POKE &6809,0` on the PC-1500A, `POKE &5809,0`
  on the PC-1500) and repeat the step.
- To begin afresh, start the example again: the module is then as new, unless you saved it.

The steps were tried in Calc-U-1600, not on a real CE-163F.
