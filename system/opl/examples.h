// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Pete Walton
#pragma once
namespace opl {
struct Example { const char* name; const char* text; };
const Example EXAMPLES[] = {
{"Sketch.opl", R"~(REM Draw with the pen. The buttons are the Series 5's own toolbar.
INCLUDE "Const.oph"
INCLUDE "Toolbar.oph"

PROC Main:
  LOADM "Z:\System\Opl\Toolbar.opo"
  TBarLink:("Sketch")
ENDP

PROC Sketch:
  GLOBAL thick%, done%
  LOCAL ev&(16), k%
  thick% = 2
  TBarInit:("Sketch", gWIDTH, gHEIGHT)
  TBarButt:("t", 1, "Thicker", 0, 0, 0, 0)
  TBarButt:("n", 2, "Thinner", 0, 0, 0, 0)
  TBarButt:("w", 3, "Clear", 0, 0, 0, 0)
  TBarButt:("e", 4, "Close", 0, 0, 0, 0)
  TBarShow:
  gUSE 1 : gSETPENWIDTH thick%
  gIPRINT "Draw with the pen"
  WHILE NOT done%
    GETEVENT32 ev&()
    IF ev&(1) = KEvPtr&
      IF NOT TBarOffer%:(ev&(3), ev&(4), ev&(6), ev&(7))
        IF ev&(4) = KEvPtrPenDown&
          gAT ev&(6), ev&(7) : gLINEBY 0, 0
        ELSEIF ev&(4) = KEvPtrDrag&
          gLINETO ev&(6), ev&(7)
        ENDIF
      ENDIF
    ELSEIF ev&(1) = KKeyMenu32% OR ev&(1) = KKeySidebarMenu32%
      mINIT
      mCARD "Picture", "Clear", %w, "Save", %s
      mCARD "Pen", "Thicker", %t, "Thinner", %n
      mCARD "Sketch", "Close", %e
      k% = MENU
      IF k% : @%("cmd" + CHR$(k%)): : ENDIF
    ELSEIF ev&(1) = KKeyEsc%
      done% = KTrue%
    ENDIF
  ENDWH
ENDP

PROC cmdT%:
  thick% = MIN(thick% + 1, 20) : Pen:
ENDP
PROC cmdN%:
  thick% = MAX(thick% - 1, 1) : Pen:
ENDP
PROC Pen:
  gUSE 1 : gSETPENWIDTH thick% : gIPRINT "The pen's now " + NUM$(thick%, 2)
ENDP
PROC cmdW%:
  gUSE 1 : gCLS
ENDP
PROC cmdS%:
  gUSE 1 : gAT 0, 0 : gSAVEBIT "Sketch.mbm", gWIDTH - 70, gHEIGHT : gIPRINT "Saved as Sketch.mbm"
ENDP
PROC cmdE%:
  done% = KTrue%
ENDP
)~"},
{"Books.opl", R"~(REM What books there are, and who has them: a database, menus and dialogs.
INCLUDE "Const.oph"

PROC Main:
  LOCAL k%
  IF EXIST("Books.dat")
    OPEN "Books.dat", A, title$, who$, lent&
  ELSE
    CREATE "Books.dat", A, title$, who$, lent&
  ENDIF
  FIRST
  DO
    Show:
    k% = GET
    IF k% = 290
      mINIT
      mCARD "Book", "New", %n, "Change", %c, "Find", -%f, "Delete", %d
      mCARD "Books", "Close", %e
      k% = MENU
    ELSEIF k% < 27
      k% = k% + 96
    ENDIF
    IF k% = 257 : NEXT : IF EOF : LAST : ENDIF
    ELSEIF k% = 256 : BACK
    ELSEIF k% = %n : Book:(KTrue%)
    ELSEIF k% = %c : IF NOT EOF : Book:(KFalse%) : ENDIF
    ELSEIF k% = %f : Look:
    ELSEIF k% = %d : IF NOT EOF : Gone: : ENDIF
    ENDIF
  UNTIL k% = %e OR k% = 27
  CLOSE
ENDP

PROC Show:
  LOCAL y%, m%, d%
  gUPDATE OFF : gCLS
  gFONT KFontArialNormal18& : gAT 20, 30 : gPRINT "Books"
  gFONT KFontArialNormal15& : gAT 200, 30
  IF EOF
    gPRINT "There aren't any yet. Press Menu, and New"
  ELSE
    gPRINT POS, "of", COUNT
    gAT 20, 60 : gBOX 600, 110
    gFONT KFontTimesNormal27& : gAT 40, 100 : gPRINT A.title$
    gFONT KFontArialNormal15& : gAT 40, 140
    IF A.who$ = ""
      gPRINT "On the shelf"
    ELSE
      DAYSTODATE A.lent&, y%, m%, d%
      gPRINT "Lent to", A.who$, "on", d%, MONTH$(m%), y%
    ENDIF
  ENDIF
  gGREY 1 : gAT 20, 220 : gPRINT "Up and down: the others     Menu: what you can do     Esc: close" : gGREY 0
  gUPDATE ON
ENDP

PROC Book:(new%)
  LOCAL t$(80), w$(40), when&
  when& = DAYS(DAY, MONTH, YEAR)
  IF NOT new%
    t$ = A.title$ : w$ = A.who$
    IF A.lent& : when& = A.lent& : ENDIF
  ENDIF
  dINIT "A book"
  dEDIT t$, "Title", 30
  dEDIT w$, "Lent to", 20
  dDATE when&, "When", 0, DAYS(31, 12, 2099)
  dBUTTONS "Cancel", -27, "OK", 13
  IF DIALOG
    IF new% : INSERT : ELSE : MODIFY : ENDIF
    A.title$ = t$ : A.who$ = w$ : A.lent& = when&
    PUT
  ENDIF
ENDP

PROC Look:
  LOCAL f$(40)
  dINIT "Find a book"
  dEDIT f$, "Some of its title, or who has it", 20
  IF DIALOG
    FIRST
    IF FIND("*" + f$ + "*") = 0 : gIPRINT "There isn't one" : FIRST : ENDIF
  ENDIF
ENDP

PROC Gone:
  dINIT "Delete this book?"
  dTEXT "", A.title$, 2
  dBUTTONS "No", -%n, "Yes", %y
  IF DIALOG = %y : ERASE : IF EOF : LAST : ENDIF : ENDIF
ENDP
)~"},
{"Stars.opl", R"~(REM Stars going by, until something's pressed.
PROC Main:
  LOCAL x%(80), y%(80), far%(80), i%, n%
  n% = 80
  DEFAULTWIN 1
  gAT 0, 0 : gFILL gWIDTH, gHEIGHT, 0
  i% = 1
  WHILE i% <= n%
    x%(i%) = RND * 640 : y%(i%) = RND * 240 : far%(i%) = 1 + RND * 5 : i% = i% + 1
  ENDWH
  gCOLOR 255, 255, 255
  WHILE KEY = 0
    gUPDATE OFF
    i% = 1
    WHILE i% <= n%
      gAT x%(i%), y%(i%) : gFILL far%(i%) / 2 + 1, 1, 2
      x%(i%) = x%(i%) - far%(i%)
      IF x%(i%) < 0 : x%(i%) = 640 : y%(i%) = RND * 240 : ENDIF
      gAT x%(i%), y%(i%) : gFILL far%(i%) / 2 + 1, 1, 2
      i% = i% + 1
    ENDWH
    gUPDATE ON
    PAUSE 1
  ENDWH
ENDP
)~"},
};
}
