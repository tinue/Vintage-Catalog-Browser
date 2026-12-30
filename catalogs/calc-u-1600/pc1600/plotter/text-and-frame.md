# Text sizes and frame

This is a test for the plotters CE-1600P and CE-150. It prints text in several sizes with all four pens, and then the
largest square that the plotter can draw. The paper shows at a glance whether the plotter works well, and with a ruler
you can measure how exact it is.

It is just as useful on your real computer as in Calc-U-1600.

## Run it on a real computer

Put in paper and all four pens. Then type the commands below in RUN mode, and wait after each one until the plotter
stops. The list is for the CE-1600P. For the CE-150, change two commands:

| | CE-1600P on the PC-1600 | CE-150 on the PC-1600 | CE-150 on the PC-1500 |
|---|---|---|---|
| Size of the square | `X=960` | `X=216` | `X=216` |
| Command that draws it | `LLINE` | `LLINE` | `LINE` |

```
CSIZE 2
COLOR 0
LPRINT "BLACK"
COLOR 1
LPRINT "BLUE"
COLOR 2
LPRINT "GREEN"
COLOR 3
LPRINT "RED"
COLOR 0
CSIZE 9
LPRINT "9!!"
GRAPH
SORGN
X=960
LLINE -(X,0)-(X,-X)-(0,-X)-(0,0)
TEXT
```

This is a short form of what the example prints. If you use single sheets in the CE-1600P instead of a roll, type
`PAPER C` first.

## Check the paper

| Look at | It should be | Likely reason if not |
|---|---|---|
| The four colours | Each pen writes, without gaps | The pen is dry or empty |
| The start of the text lines | All exactly below each other | The pen carriage lost steps |
| The corner at the top left | The line ends exactly where it began | The carriage or the paper slipped |
| The left and right side | Straight and complete | The carriage hits something, or the paper runs crooked |
| The two diagonals | Equally long | The paper runs crooked |

## Measure the square

One step of the plotter is 0.2 mm according to Sharp. So the sides should have these lengths:

| Plotter | Steps | Length |
|---|---|---|
| CE-1600P | 960 | 192 mm |
| CE-150 | 216 | 43.2 mm |

Expect small differences: on a real CE-1600P, a ruler showed 190 mm instead of 192 mm. Measure width and height
separately. The pen carriage makes the width, and the paper feed the height.

If a drawing has to be exact, calculate with your own values. Divide the steps by the length you measured. With 960
steps and 190 mm, this gives 5.05 steps for each millimetre. A line of 100 mm then needs 505 steps, not 500.
