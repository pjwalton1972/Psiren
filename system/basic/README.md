# BBC BASIC V

`acorn` has the source of Acorn's BBC BASIC V 1.87, just as [RISC OS Open](https://gitlab.riscosopen.org/RiscOS/Sources/Programmer/BASIC) has it, under the Apache License 2.0 (`acorn/LICENSE`),
without what isn't used here. `makebasic.py` turns it into something that the GNU assembler can read, when Psiren's built. On the way it's changed in these ways:

* its messages are inside it, in English (Acorn's own choice of that, `OWNERRORS`), and there's no module header for RISC OS to call it by;
* `LOAD` and `CHAIN` take programs that are plain text, as `TEXTLOAD` does;
* `LIBRARY` and `INSTALL` say so before they load anything, so that `bbc.cpp` can make a program out of plain text;
* the part of its assembler for floating point and NEON instructions is left out, as the 5mx has none.

What it asks of RISC OS is done by `../bbc.cpp`, with `../bbc.S`, and the screen by `../vdu.cpp`. Those are Psiren's own, under the GPL, version 3 or later. `calls.inc` is made by `makebasic.py`. `forms.inc` is
the library for forms, and `tokens.h` makes programs from text and back, both for that and for Psiren Studio.
