# Fast Grafik 3D Plot

The preset does everything by itself. These are the questions that it answers; to plot with other values, change them in the
`keys` of the preset.

| Prompt | What it means |
|---|---|
| `X-MAX`, `X-MIN` | the range of x, which runs along the paper |
| `Y-MAX`, `Y-MIN` | the range of y |
| `Z-MAX`, `Z-MIN` | the range of z |
| `DIF-X`, `DIF-Y` | the distance between the lines of the grid |
| `ZEILEN` | the number of printed lines |
| `STREIFEN` | the number of paper strips |
| `X-Y-WINKEL` | the angle between the x and the y axis |
| `VERDECKT ?` | 1 leaves hidden points out, 0 plots them |

`F-WERTE` is then the number of values to calculate.

## Your own function

The function stands in the second part of the program, from step 471, and has up to 87 steps. It finds x in register 40 and y in
register 41, leaves z in the display and ends with `GTO 288`. The calculator is in degrees.
