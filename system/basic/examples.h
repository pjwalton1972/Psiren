// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Pete Walton
// The BASIC programs with forms that come with Psiren, and with Psiren Studio.
#pragma once

namespace basic {
inline const struct Example { const char *name, *text; } EXAMPLES[] = {{"Tea.bas", R"BAS(REM > Tea
REM A timer for tea, made with a form. The form's in Tea.frm: what's on
REM it has the same names here with a % after them, and what to do about
REM each is below.
LIBRARY "FORMS"
PROCform("Tea.frm")
PROCrun(Main%)
END

DEF PROCMainShow
Left%=0:Whole%=1
PROCMinutesChange
ENDPROC

REM Shows how long there is, as 3:05
DEF PROCtell(S%)
PROCtext(Clock%,STR$(S% DIV 60)+":"+RIGHT$("0"+STR$(S% MOD 60),2))
ENDPROC

DEF PROCMinutesChange
IF Left%=0 THEN PROCtell(VALFNtext(Minutes%)*60)
ENDPROC

DEF PROCStartClick
IF Left% THEN
  PROCstop("Stopped")
ELSE
  Whole%=VALFNtext(Minutes%)*60
  Left%=Whole%
  Ends%=TIME+Whole%*100
  PROCtext(Start%,"Stop")
  PROCtext(Says%,"It's brewing")
  PROCset(Tick%,"Enabled",TRUE)
ENDIF
ENDPROC

DEF PROCstop(S$)
Left%=0
PROCset(Tick%,"Enabled",FALSE)
PROCset(Bar%,"Position",0)
PROCtext(Start%,"Start")
PROCtext(Says%,S$)
PROCMinutesChange
ENDPROC

REM The clock's looked at each time, so that it can't fall behind.
DEF PROCTickTimer
Left%=(Ends%-TIME+99) DIV 100
IF Left%<0 THEN Left%=0
PROCtell(Left%)
PROCset(Bar%,"Position",100-Left%*100 DIV Whole%)
IF Left%=0 THEN
  SOUND 1,-15,100,6:SOUND 1,0,0,4:SOUND 1,-15,100,6
  PROCstop("Your "+FNtext(Kind%)+" is ready")
ENDIF
ENDPROC
)BAS"}, {"Tea.frm", R"BAS(Form Main
  Text=Tea
  OnShow=MainShow
Label Label1
  Left=20
  Top=16
  Width=90
  Text=Making
ComboBox Kind
  Left=120
  Top=14
  Width=150
  Items=tea|green tea|coffee|egg
  ItemIndex=0
Label Label2
  Left=20
  Top=54
  Width=90
  Text=Minutes
ComboBox Minutes
  Left=120
  Top=52
  Width=150
  Items=1|2|3|4|5|6|8|10
  ItemIndex=3
  OnChange=MinutesChange
Button Start
  Left=120
  Top=100
  Width=150
  Height=34
  Text=Start
  Default=1
  OnClick=StartClick
Label Clock
  Left=310
  Top=20
  Width=300
  Height=70
  Align=centre
  Font=5
  Text=4:00
Label Says
  Left=310
  Top=106
  Width=300
  Height=28
  Align=centre
ProgressBar Bar
  Left=20
  Top=160
  Width=600
  Height=24
Timer Tick
  Interval=250
  Enabled=0
  OnTimer=TickTimer
)BAS"}, {"Dice.bas", R"BAS(REM > Dice
REM Two dice in a PaintBox, drawn with BASIC's own graphics. In there,
REM 0,0 is the bottom left corner and each dot is 2 units, both ways.
REM GCOL 0 is the paper, 7 is the ink, and those between are greys.
LIBRARY "FORMS"
PROCform("Dice.frm")
DIM Seen%(12)
A%=RND(6):B%=RND(6)
PROCrun(Main%)
END

DEF PROCRollClick
A%=RND(6):B%=RND(6)
Seen%(A%+B%)+=1
PROCrefresh(Table%)
PROCadd(Rolls%,STR$(A%)+" and "+STR$(B%)+" is "+STR$(A%+B%))
PROCindex(Rolls%,FNcount(Rolls%)-1)
PROCrefresh(Graph%)
ENDPROC

DEF PROCClearClick
Seen%()=0
PROCclear(Rolls%)
PROCrefresh(Graph%)
ENDPROC

DEF PROCTablePaint
PROCdie(20,20,A%)
PROCdie(200,20,B%)
ENDPROC

DEF PROCdie(X%,Y%,N%)
RECTANGLE FILL X%,Y%,150,150
GCOL 0
RECTANGLE FILL X%+6,Y%+6,138,138
GCOL 7
IF N% AND 1 THEN CIRCLE FILL X%+75,Y%+75,13
IF N%>1 THEN CIRCLE FILL X%+37,Y%+113,13:CIRCLE FILL X%+113,Y%+37,13
IF N%>3 THEN CIRCLE FILL X%+37,Y%+37,13:CIRCLE FILL X%+113,Y%+113,13
IF N%=6 THEN CIRCLE FILL X%+37,Y%+75,13:CIRCLE FILL X%+113,Y%+75,13
ENDPROC

REM How often each has come up.
DEF PROCGraphPaint
LOCAL I%,M%
M%=1
FOR I%=2 TO 12:IF Seen%(I%)>M% THEN M%=Seen%(I%)
NEXT
VDU 5
FOR I%=2 TO 12
  RECTANGLE FILL (I%-2)*46+6,30,32,Seen%(I%)*110 DIV M%
  MOVE (I%-2)*46+6,20:PRINT;I%;
NEXT
VDU 4
ENDPROC
)BAS"}, {"Dice.frm", R"BAS(Form Main
  Text=Dice
PaintBox Table
  Left=16
  Top=8
  Width=200
  Height=100
  OnPaint=TablePaint
Button Roll
  Left=16
  Top=116
  Width=120
  Height=34
  Text=Roll
  Default=1
  OnClick=RollClick
ListBox Rolls
  Left=290
  Top=8
  Width=334
  Height=92
Button Clear
  Left=16
  Top=164
  Width=120
  Height=34
  Text=Start again
  OnClick=ClearClick
PaintBox Graph
  Left=290
  Top=112
  Width=270
  Height=94
  OnPaint=GraphPaint
)BAS"}};
}
