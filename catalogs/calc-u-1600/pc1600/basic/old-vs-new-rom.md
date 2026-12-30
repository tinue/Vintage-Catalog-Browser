# Old and new ROM

There are two versions of the ROM in the plotter CE-1600P. The old one was found in a plotter of October 1986, the new
one in a plotter of March 1988. The strokes of the characters are stored in this ROM.

A comparison of the two ROMs showed that Sharp redrew some characters. This program prints them. Print them twice, once
with each ROM, and compare.

Only the ROM of the CE-1600P matters. The PC-1600 has an old and a new ROM too, but the paper is the same with either.

## Print with both ROMs

1. The program has just printed with the new ROM.
2. Switch to the old one: **Machine ▸ CE-1600P ROM ▸ Old**. The program stays in the memory and the paper in the plotter.
3. Type `RUN` and press `ENTER`. The second print comes below the first.
4. Switch back to **New** when you are done.

To see which ROM is in use, type `PRINT PEEK #(5,&7FFE)`: `4` is the old one, `5` the new one. This also works on a
real computer. There you need two plotters, since the ROM is built in.

## What to look for

The program first prints the characters whose lines differ, in the largest size, `CSIZE 9`: as a list and then in one
row. The list in small letters below holds the characters that look the same.

**The underscore shows the difference best.** In the new ROM it begins 3.6 mm further to the left. In the list, compare
it with the `é` below: in the old ROM both begin at the same place, in the new one the underscore begins before the `é`.

**All other differences are tiny**, one step of the plotter or 0.2 mm. A larger size doesn't help: the letters grow, but
the shift stays one step. You need a magnifying glass, or a large zoom on a picture of the paper.

| Characters | Codes | Difference on the paper |
|---|---|---|
| `_` | 95 | Begins further to the left, with the same length |
| `é` `è` | 130, 138 | The slanted lines at the corners of the `e` are shifted by one step |
| `ù` `ú` | 151, 163 | The slanted lines at the bottom of the `u` are shifted by one step |
| `ø` | 237 | The slanted line is shifted by one step |
| `≈` | 247 | The lower wave is shifted by one step. In the new ROM, both waves are the same |
| `à` `å` `á` `ò` `ó` `Å` | 133, 134, 160, 149, 162, 143 | None: the pen draws the same lines in another way |
| `°` | 248 | None: the pen only makes one more move without drawing |

These differences were measured in Calc-U-1600, which moves the pen exactly. On a real plotter, the characters that the
pen draws in another way may differ a little as well.
