// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Pete Walton
// The ordinary procedures of each unit, declared in Pascal. runtime.cpp has them in the same order.
static const char SYSTEM_UNIT[] = R"(
const MaxInt=32767;MaxLongInt=2147483647;
type PathStr=string[79];
var Input,Output:text;ExitCode:integer;RandSeed:longint;InOutRes:integer;FileMode:byte;ErrorAddr:pointer;HeapError:pointer;ExitProc:pointer;
procedure Assign(var f;n:string);external;
procedure Reset_(var f;size:word;kind:byte);external;
procedure Rewrite_(var f;size:word;kind:byte);external;
procedure Append(var f:text);external;
procedure Close(var f);external;
procedure Flush(var f:text);external;
procedure Erase(var f);external;
procedure Rename(var f;n:string);external;
function Eof_(var f):boolean;external;
function Eoln_(var f:text):boolean;external;
function SeekEof_(var f:text):boolean;external;
function SeekEoln_(var f:text):boolean;external;
procedure Seek(var f;n:longint);external;
function FilePos(var f):longint;external;
function FileSize(var f):longint;external;
procedure Truncate(var f);external;
procedure BlockRead_(var f;var b;n:word;var got:word);external;
procedure BlockWrite_(var f;var b;n:word;var got:word);external;
procedure SetTextBuf_(var f:text;var b;size:word);external;
procedure ChDir(s:string);external;
procedure MkDir(s:string);external;
procedure RmDir(s:string);external;
procedure GetDir(d:byte;var s:string);external;
function IOResult:integer;external;
function Copy(s:string;i,n:integer):string;external;
procedure Delete(var s:string;i,n:integer);external;
procedure Insert_(s:string;var d:string;i,most:integer);external;
function Pos(t,s:string):integer;external;
function UpCase(c:char):char;external;
procedure FillChar(var b;n:word;v:byte);external;
procedure Move(var a,b;n:word);external;
function Random_(n:longint):longint;external;
function RandomReal:real;external;
procedure Randomize;external;
function Sin(x:real):real;external;
function Cos(x:real):real;external;
function ArcTan(x:real):real;external;
function Exp(x:real):real;external;
function Ln(x:real):real;external;
function Sqrt(x:real):real;external;
function Int(x:real):real;external;
function Frac(x:real):real;external;
function MemAvail:longint;external;
function MaxAvail:longint;external;
procedure Mark(var p:pointer);external;
procedure Release(var p:pointer);external;
function ParamCount:word;external;
function ParamStr(n:word):string;external;
procedure Halt_(n:word);external;
procedure RunError_(n:word);external;
)";
static const char CRT_UNIT[] = R"(
const Black=0;Blue=1;Green=2;Cyan=3;Red=4;Magenta=5;Brown=6;LightGray=7;DarkGray=8;LightBlue=9;LightGreen=10;LightCyan=11;LightRed=12;
LightMagenta=13;Yellow=14;White=15;Blink=128;BW40=0;CO40=1;C40=1;BW80=2;CO80=3;C80=3;Mono=7;Font8x8=256;
var CheckBreak,CheckEOF,CheckSnow,DirectVideo:boolean;LastMode,WindMin,WindMax:word;TextAttr:byte;
procedure ClrScr;external;
procedure ClrEol;external;
procedure InsLine;external;
procedure DelLine;external;
procedure GotoXY(x,y:byte);external;
function WhereX:byte;external;
function WhereY:byte;external;
procedure Window(a,b,c,d:byte);external;
procedure TextColor(c:byte);external;
procedure TextBackground(c:byte);external;
procedure HighVideo;external;
procedure LowVideo;external;
procedure NormVideo;external;
procedure TextMode(m:word);external;
function KeyPressed:boolean;external;
function ReadKey:char;external;
procedure Delay(ms:word);external;
procedure Sound(hz:word);external;
procedure NoSound;external;
procedure AssignCrt(var f:text);external;
)";
static const char DOS_UNIT[] = R"(
const ReadOnly=1;Hidden=2;SysFile=4;VolumeID=8;Directory=16;Archive=32;AnyFile=63;
type ComStr=string[127];DirStr=string[67];NameStr=string[8];ExtStr=string[4];
SearchRec=record Fill:array[1..32] of byte;Attr:byte;Time:longint;Size:longint;Name:string[12] end;
DateTime=record Year,Month,Day,Hour,Min,Sec:word end;
var DosError:integer;
procedure GetDate(var y,m,d,w:word);external;
procedure GetTime(var h,m,s,c:word);external;
procedure FindFirst(p:string;a:word;var s:SearchRec);external;
procedure FindNext(var s:SearchRec);external;
procedure PackTime(var d:DateTime;var t:longint);external;
procedure UnpackTime(t:longint;var d:DateTime);external;
function DiskFree(d:byte):longint;external;
function DiskSize(d:byte):longint;external;
function FExpand(p:string):string;external;
function FSearch(p,l:string):string;external;
procedure FSplit(p:string;var d:DirStr;var n:NameStr;var e:ExtStr);external;
function GetEnv(s:string):string;external;
)";
static const char GRAPH_UNIT[] = R"(
const Detect=0;CGA=1;MCGA=2;EGA=3;EGA64=4;EGAMono=5;IBM8514=6;HercMono=7;ATT400=8;VGA=9;PC3270=10;CurrentDriver=-128;
CGAC0=0;CGAC1=1;CGAC2=2;CGAC3=3;CGAHi=4;EGALo=0;EGAHi=1;VGALo=0;VGAMed=1;VGAHi=2;
grOk=0;grNoInitGraph=-1;grNotDetected=-2;grFileNotFound=-3;grInvalidDriver=-4;grNoLoadMem=-5;grNoScanMem=-6;grNoFloodMem=-7;grFontNotFound=-8;grNoFontMem=-9;grInvalidMode=-10;grError=-11;
Black=0;Blue=1;Green=2;Cyan=3;Red=4;Magenta=5;Brown=6;LightGray=7;DarkGray=8;LightBlue=9;LightGreen=10;LightCyan=11;LightRed=12;LightMagenta=13;Yellow=14;White=15;MaxColors=15;
SolidLn=0;DottedLn=1;CenterLn=2;DashedLn=3;UserBitLn=4;NormWidth=1;ThickWidth=3;
DefaultFont=0;TriplexFont=1;SmallFont=2;SansSerifFont=3;GothicFont=4;HorizDir=0;VertDir=1;UserCharSize=0;
ClipOn=true;ClipOff=false;TopOn=true;TopOff=false;
EmptyFill=0;SolidFill=1;LineFill=2;LtSlashFill=3;SlashFill=4;BkSlashFill=5;LtBkSlashFill=6;HatchFill=7;XHatchFill=8;InterleaveFill=9;WideDotFill=10;CloseDotFill=11;UserFill=12;
NormalPut=0;CopyPut=0;XorPut=1;OrPut=2;AndPut=3;NotPut=4;LeftText=0;CenterText=1;RightText=2;BottomText=0;TopText=2;
type PaletteType=record Size:byte;Colors:array[0..MaxColors] of shortint end;
LineSettingsType=record LineStyle,Pattern,Thickness:word end;
TextSettingsType=record Font,Direction,CharSize,Horiz,Vert:word end;
FillSettingsType=record Pattern,Color:word end;
FillPatternType=array[1..8] of byte;
PointType=record X,Y:integer end;
ViewPortType=record X1,Y1,X2,Y2:integer;Clip:boolean end;
ArcCoordsType=record X,Y,XStart,YStart,XEnd,YEnd:integer end;
procedure InitGraph(var d,m:integer;p:string);external;
procedure CloseGraph;external;
function GraphResult:integer;external;
function GraphErrorMsg(n:integer):string;external;
procedure DetectGraph(var d,m:integer);external;
function GetGraphMode:integer;external;
procedure SetGraphMode(m:integer);external;
procedure RestoreCrtMode;external;
procedure GraphDefaults;external;
function GetMaxX:integer;external;
function GetMaxY:integer;external;
function GetMaxColor:word;external;
function GetX:integer;external;
function GetY:integer;external;
procedure ClearDevice;external;
procedure ClearViewPort;external;
procedure SetViewPort(a,b,c,d:integer;e:boolean);external;
procedure GetViewSettings(var v:ViewPortType);external;
procedure SetActivePage(p:word);external;
procedure SetVisualPage(p:word);external;
procedure PutPixel(x,y:integer;c:word);external;
function GetPixel(x,y:integer):word;external;
procedure MoveTo(x,y:integer);external;
procedure MoveRel(x,y:integer);external;
procedure Line(a,b,c,d:integer);external;
procedure LineTo(x,y:integer);external;
procedure LineRel(x,y:integer);external;
procedure SetLineStyle(s,p,t:word);external;
procedure GetLineSettings(var l:LineSettingsType);external;
procedure SetWriteMode(m:integer);external;
procedure Rectangle(a,b,c,d:integer);external;
procedure Bar(a,b,c,d:integer);external;
procedure Bar3D(a,b,c,d:integer;p:word;t:boolean);external;
procedure DrawPoly(n:word;var p);external;
procedure FillPoly(n:word;var p);external;
procedure Circle(x,y:integer;r:word);external;
procedure Arc(x,y:integer;s,e,r:word);external;
procedure Ellipse(x,y:integer;s,e,a,b:word);external;
procedure FillEllipse(x,y:integer;a,b:word);external;
procedure PieSlice(x,y:integer;s,e,r:word);external;
procedure Sector(x,y:integer;s,e,a,b:word);external;
procedure GetArcCoords(var a:ArcCoordsType);external;
procedure FloodFill(x,y:integer;b:word);external;
procedure SetFillStyle(p,c:word);external;
procedure SetFillPattern(p:FillPatternType;c:word);external;
procedure GetFillSettings(var f:FillSettingsType);external;
procedure GetFillPattern(var p:FillPatternType);external;
procedure SetColor(c:word);external;
function GetColor:word;external;
procedure SetBkColor(c:word);external;
function GetBkColor:word;external;
procedure SetPalette(n:word;c:shortint);external;
procedure SetAllPalette(var p);external;
procedure GetPalette(var p:PaletteType);external;
function GetPaletteSize:integer;external;
procedure SetRGBPalette(n,r,g,b:integer);external;
procedure OutText(s:string);external;
procedure OutTextXY(x,y:integer;s:string);external;
procedure SetTextStyle(f,d,c:word);external;
procedure SetTextJustify(h,v:word);external;
procedure GetTextSettings(var t:TextSettingsType);external;
procedure SetUserCharSize(a,b,c,d:word);external;
function TextWidth(s:string):word;external;
function TextHeight(s:string):word;external;
function ImageSize(a,b,c,d:integer):word;external;
procedure GetImage(a,b,c,d:integer;var i);external;
procedure PutImage(x,y:integer;var i;m:word);external;
procedure GetAspectRatio(var x,y:word);external;
procedure SetAspectRatio(x,y:word);external;
function GetDriverName:string;external;
function GetModeName(m:integer):string;external;
function GetMaxMode:integer;external;
procedure GetModeRange(d:integer;var a,b:integer);external;
function RegisterBGIdriver(p:pointer):integer;external;
function RegisterBGIfont(p:pointer):integer;external;
)";
// Psiren's own: how its programs look, with its letters, menus and pen.
static const char PSIREN_UNIT[] = R"(
const NoEvent=0;KeyEvent=1;PenDown=2;PenMove=3;PenUp=4;SecondEvent=5;
KeyEnter=10;KeyTab=9;KeyEsc=27;KeyBack=8;KeyUp=1114112;KeyDown=1114113;KeyLeft=1114114;KeyRight=1114115;KeyHome=1114116;KeyEnd=1114117;KeyPageUp=1114118;KeyPageDown=1114119;KeyDelete=1114120;KeyMenu=1114368;
NormalText=0;SmallText=1;BoldText=2;BigText=3;HugeText=4;ClockText=5;
ScreenWidth=640;ScreenHeight=240;Clear=0;Light=1;Dark=2;Solid=3;
type Event=record Kind,X,Y:integer;Key:longint;Ch:char;Shift,Ctrl:boolean end;
procedure WaitEvent(var e:Event);external;
function GetEvent(var e:Event):boolean;external;
procedure FillBox(x,y,w,h,shade:integer);external;
procedure FrameBox(x,y,w,h,shade:integer);external;
procedure InvertBox(x,y,w,h:integer);external;
procedure Dot(x,y,shade:integer);external;
procedure DrawText(x,y:integer;s:string;font:integer);external;
function TextWide(s:string;font:integer):integer;external;
procedure TitleBar(s:string);external;
procedure FootNote(s:string);external;
function Ask(title,body,yes,no:string):integer;external;
function Menu(choices:string):integer;external;
function AskWords(title,what:string;var s:string):boolean;external;
procedure SetClip(s:string);external;
function GetClip:string;external;
function Mains:boolean;external;
)";
// Forms: programs with buttons and so on, made as Lazarus's are. The first has what Psiren does for it (kit.h), and the second's what programs use.
static const char KIT_UNIT[] = R"(
procedure KitText(s:string);external;
function KitLoad:integer;external;
procedure KitShow(h:integer);external;
procedure KitHide(h:integer);external;
function KitWait(var what:integer):integer;external;
function KitGet(h:integer):string;external;
procedure KitSet(h:integer;s:string);external;
function KitNumber(h,n:integer):longint;external;
procedure KitSetNumber(h,n:integer;v:longint);external;
procedure KitAdd(h:integer;s:string;same:boolean);external;
procedure KitClear(h:integer);external;
procedure KitDelete(h,i:integer);external;
function KitItem(h,i,part:integer):string;external;
procedure KitSetItem(h,i:integer;s:string);external;
procedure KitDrawIn(h:integer);external;
procedure KitFocus(h:integer);external;
procedure KitAgain(h:integer);external;
procedure KitDraw;external;
)";
static const char FORMS_UNIT[] = R"(unit Forms;
interface
type
TEvent=procedure;
TComponent=object
Handle:integer;Tag:longint;
OnClick,OnChange,OnDblClick,OnPaint,OnTimer,OnShow,OnClose,OnKey,OnPenDown,OnPenMove,OnPenUp:TEvent;
function GetText:string;
procedure SetText(s:string);
function GetNumber(n:integer):longint;
procedure SetNumber(n:integer;v:longint);
function GetFlag(n:integer):boolean;
procedure SetFlag(n:integer;v:boolean);
procedure SetFocus;
procedure Refresh;
property Text:string read GetText write SetText;
property Caption:string read GetText write SetText;
property Left:longint index 1 read GetNumber write SetNumber;
property Top:longint index 2 read GetNumber write SetNumber;
property Width:longint index 3 read GetNumber write SetNumber;
property Height:longint index 4 read GetNumber write SetNumber;
property Visible:boolean index 5 read GetFlag write SetFlag;
property Enabled:boolean index 6 read GetFlag write SetFlag;
end;
PComponent=^TComponent;
TStrings=object
Handle:integer;
procedure Add(s:string);
procedure Clear;
procedure Delete(i:integer);
function Get(i:integer):string;
procedure Put(i:integer;s:string);
function Count:integer;
function LoadFromFile(n:string):boolean;
function SaveToFile(n:string):boolean;
property Strings[i:integer]:string read Get write Put;default;
end;
TLabel=object(TComponent) end;
TButton=object(TComponent) end;
TGroupBox=object(TComponent) end;
TMenuItem=object(TComponent) end;
TEdit=object(TComponent)
function GetValue:real;
procedure SetValue(v:real);
property Value:real read GetValue write SetValue;
end;
TMemo=object(TComponent) Lines:TStrings;end;
TCheckBox=object(TComponent) property Checked:boolean index 7 read GetFlag write SetFlag;end;
TRadioButton=object(TCheckBox) end;
TListBox=object(TComponent) Items:TStrings;
property ItemIndex:longint index 8 read GetNumber write SetNumber;end;
TComboBox=object(TListBox) end;
TProgressBar=object(TComponent)
property Position:longint index 10 read GetNumber write SetNumber;
property Min:longint index 11 read GetNumber write SetNumber;
property Max:longint index 12 read GetNumber write SetNumber;end;
TPaintBox=object(TComponent)
procedure StartDrawing;
procedure StopDrawing;
end;
TTimer=object(TComponent)
property Interval:longint index 15 read GetNumber write SetNumber;end;
TForm=object(TComponent)
Closing:boolean;ModalResult:integer;
procedure Run;
function ShowModal:integer;
procedure Close;
end;
const mrNone=0;mrOk=1;mrCancel=2;mrYes=6;mrNo=7;
var Sender:PComponent;LastKey:longint;PenX,PenY:integer;CanClose:boolean;
procedure ShowMessage(s:string);
function Confirm(title,body:string):boolean;
function InputBox(title,what,usual:string):string;
function IntToStr(n:longint):string;
function StrToInt(s:string):longint;
function FloatToStr(v:real):string;
function FixedToStr(v:real;places:integer):string;
function StrToFloat(s:string):real;
function UpperCase(s:string):string;
function LowerCase(s:string):string;
function Trim(s:string):string;
procedure ShowProgress;
procedure FormText(s:string);
function FormLoad:integer;
procedure FormJoin(var c:TComponent;h:integer);
implementation
uses Forms_,Psiren;
var All:array[1..400] of PComponent;
procedure Fire(e:TEvent);begin if Assigned(e) then e end;
function TComponent.GetText;begin GetText:=KitGet(Handle) end;
procedure TComponent.SetText;begin KitSet(Handle,s) end;
function TComponent.GetNumber;begin GetNumber:=KitNumber(Handle,n) end;
procedure TComponent.SetNumber;begin KitSetNumber(Handle,n,v) end;
function TComponent.GetFlag;begin GetFlag:=KitNumber(Handle,n)<>0 end;
procedure TComponent.SetFlag;begin KitSetNumber(Handle,n,Ord(v)) end;
procedure TComponent.SetFocus;begin KitFocus(Handle) end;
procedure TComponent.Refresh;begin KitAgain(Handle) end;
procedure TStrings.Add;begin KitAdd(Handle,s,false) end;
procedure TStrings.Clear;begin KitClear(Handle) end;
procedure TStrings.Delete;begin KitDelete(Handle,i) end;
function TStrings.Get;begin Get:=KitItem(Handle,i,0) end;
procedure TStrings.Put;begin KitSetItem(Handle,i,s) end;
function TStrings.Count;begin Count:=KitNumber(Handle,9) end;
function TStrings.LoadFromFile;
var f:text;s:string;more:boolean;
begin
LoadFromFile:=false;Assign(f,n);
{$I-} Reset(f); {$I+}
if IOResult=0 then begin
Clear;
while not Eof(f) do begin
more:=false;
repeat Read(f,s);KitAdd(Handle,s,more);more:=true until Eoln(f);
ReadLn(f)
end;
Close(f);LoadFromFile:=true
end
end;
function TStrings.SaveToFile;
var f:text;s:string;i,k:integer;
begin
SaveToFile:=false;Assign(f,n);
{$I-} Rewrite(f); {$I+}
if IOResult=0 then begin
for i:=0 to Count-1 do begin
k:=0;
repeat s:=KitItem(Handle,i,k);Write(f,s);Inc(k) until Length(s)<250;
WriteLn(f)
end;
{$I-} Close(f); {$I+}
SaveToFile:=IOResult=0
end
end;
function TEdit.GetValue;begin GetValue:=StrToFloat(Text) end;
procedure TEdit.SetValue;begin Text:=FloatToStr(v) end;
procedure TPaintBox.StartDrawing;begin KitDraw;KitDrawIn(Handle) end;
procedure TPaintBox.StopDrawing;begin KitDrawIn(0) end;
procedure TForm.Close;begin CanClose:=true;Fire(OnClose);if CanClose then Closing:=true end;
procedure TForm.Run;
var h,w:integer;p:PComponent;
begin
Closing:=false;ModalResult:=0;KitShow(Handle);
repeat
h:=KitWait(w);
if h>0 then begin
p:=All[h];Sender:=p;
LastKey:=KitNumber(0,1);PenX:=KitNumber(0,2);PenY:=KitNumber(0,3);
case w of
1:begin ModalResult:=KitNumber(h,16);Fire(p^.OnClick);if ModalResult<>0 then Closing:=true end;
2:Fire(p^.OnChange);
3:if Assigned(p^.OnDblClick) then p^.OnDblClick else Fire(p^.OnClick);
4:begin KitDrawIn(h);Fire(p^.OnPaint);KitDrawIn(0) end;
5:Fire(p^.OnTimer);
6:Fire(p^.OnShow);
7:Close;
8:Fire(p^.OnKey);
9:begin KitDrawIn(h);Fire(p^.OnPenDown);KitDrawIn(0) end;
10:begin KitDrawIn(h);Fire(p^.OnPenMove);KitDrawIn(0) end;
11:begin KitDrawIn(h);Fire(p^.OnPenUp);KitDrawIn(0) end
end end
until Closing;
KitHide(Handle)
end;
function TForm.ShowModal;begin Run;ShowModal:=ModalResult end;
procedure ShowMessage;begin KitDraw;if Ask('',s,'OK','')=0 then end;
function Confirm;begin KitDraw;Confirm:=Ask(title,body,'Yes','No')=1 end;
function InputBox;var s:string;begin s:=usual;if AskWords(title,what,s) then InputBox:=s else InputBox:=usual end;
function IntToStr;var s:string;begin Str(n,s);IntToStr:=s end;
function FixedToStr;var s:string;begin Str(v:0:places,s);FixedToStr:=s end;
function FloatToStr;
var s:string;
begin
Str(v:0:6,s);
while s[Length(s)]='0' do Delete(s,Length(s),1);
if s[Length(s)]='.' then Delete(s,Length(s),1);
if s='-0' then s:='0';
FloatToStr:=s
end;
function StrToFloat;
var t:string;i,c:integer;v:real;
begin
t:='';
for i:=1 to Length(s) do if s[i] in ['0'..'9','.','-'] then t:=t+s[i];
Val(t,v,c);
if (c<>0) or (t='') then v:=0;
StrToFloat:=v
end;
function StrToInt;begin StrToInt:=Trunc(StrToFloat(s)) end;
function UpperCase;var i:integer;begin for i:=1 to Length(s) do s[i]:=UpCase(s[i]);UpperCase:=s end;
function LowerCase;var i:integer;begin for i:=1 to Length(s) do if s[i] in ['A'..'Z'] then s[i]:=Chr(Ord(s[i])+32);LowerCase:=s end;
function Trim;
begin
while (s<>'') and (s[1]<=' ') do Delete(s,1,1);
while (s<>'') and (s[Length(s)]<=' ') do Delete(s,Length(s),1);
Trim:=s
end;
procedure ShowProgress;begin KitDraw end;
procedure FormText;begin KitText(s) end;
function FormLoad;begin FormLoad:=KitLoad end;
procedure FormJoin;begin c.Handle:=h;All[h]:=@c end;
end.
)";
