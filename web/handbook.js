// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Pete Walton
// Psiren Studio's handbook. studio.js shows it, and tests/handbook.py tries every example in it.
//   # a chapter      = a page | other words to find it by      :: a command | what it does
//   [pascal] [basic] [all]  whose the lines after it are        four spaces: code      - a list
'use strict';
const HANDBOOK = String.raw`
# Beginning

= Your first app | start tutorial hello new begin
An app has a *form*, which is what's on the screen, and *code*, which says what happens. This one asks your name and says hello.
- Choose *Projects* at the top, and then *New app in Pascal* or *New app in BASIC*. Call it Hello.
- Drag an *Edit* and a *Button* on to the form. Or just tap them, and they find a place.
- Choose the button, and change its *Text* at the side to Say hello. Tick *Default*, so that Enter presses it.
- Double-click the button. That makes the code for when it's pressed, and puts you in it.
- Type this:
[pascal]
    ShowMessage('Hello, ' + Edit1.Text)
[basic]
    PROCmessage("Hello, "+FNtext(Edit1%))
[all]
- Press *Run*. It starts on an emulated Psion, and Esc leaves it.
*Shopping* and *Bill* are bigger examples in Pascal, and *Tea* and *Dice* in BASIC. They're under *Projects*.

= How the code and the form fit together | names handler event procedure variable
[pascal]
Everything on the form has a name, and that's a variable in your program. Its settings come after a dot.
    Label1.Text := 'Ready';
    Button1.Enabled := False
What it does is a procedure. When you double-click a button called Save, Studio makes *SaveClick* and joins them up:
    procedure SaveClick;
    begin
      Label1.Text := 'Saved'
    end;
*Main.Run* at the end of the program shows the form, and waits until it's closed. Until then, only your procedures run.
[basic]
Everything on the form has a name, and with a % after it that's a variable in your program: a number, which you give to the FORMS library's procedures.
    PROCtext(Label1%,"Ready")
    PROCset(Button1%,"Enabled",FALSE)
What it does is a PROC. When you double-click a button called Save, Studio makes *PROCSaveClick* and joins them up:
    DEF PROCSaveClick
    PROCtext(Label1%,"Saved")
    ENDPROC
*PROCrun(Main%)* shows the form, and waits until it's closed. Until then, only your PROCs run.
[all]
If you change something's name in Studio, the code is changed to match.

= Getting it on to a Psion | send link transfer card kpp shortcut
*Send* puts the app on the Psion, adds it to *Programs* there, and starts it if you like. It's done by Psiren Link, on a computer or an Android phone, which has Studio in it too. On the website, Send says how to get there.
By hand: choose *Projects* and *Get the finished app*, which gives one file. Put it in the APPS folder on the Psion's card, and add it to *Programs* with the Menu key there.
It needs Psiren 0.2.19 or newer on the Psion.

= Giving an app to someone | share app file finished copy friend source
*Projects, Get the finished app* puts everything in one .APP file: the program, its forms, its libraries or units, and its icon. That's all that anyone needs.
On a Psion, it goes in the APPS folder on the card. In Studio, *Open* in Projects has it apart again, to look at or change.
What it was written as is inside it, so anyone who has the app can read it. That's also how it goes on working if a newer Psiren needs it made again.
What the app keeps on the card isn't in the file, so each person has their own.
[pascal]
The Psion can make one too: *Compile, Make an app of it*, in Pascal there.
[basic]
The Psion can make one too: *Make an app of it*, from the Menu key in BASIC there.
[all]

= An icon for your app | picture draw dots logo programs
Choose *Projects* and *Draw an icon for it*. It's 24 dots each way, in the Psion's four shades, and it's shown beside the app's name in *Programs* on the Psion.
Draw with the mouse, the pen or a finger. *Fill* does everything of one shade that's joined together. *Use a picture* makes one from a photo or a drawing: something bold and simple works best.
From the keyboard, the arrow keys move and Space fills in a dot.
An app without an icon has the first letter of its name instead.

= When something's wrong | mistake error debug stop line
[pascal]
The code's checked by Psiren's own compiler as you type. The line at the bottom says what's wrong, and pressing it goes there. Only the first mistake is shown, so put that right and the next one comes up.
Something can still go wrong while it runs, such as a number that's outside an array. Then it stops, and Studio marks the line.
[basic]
BASIC isn't compiled, so Studio can only see what's plainly wrong: a missing ENDPROC, quote mark or bracket, or a PROC that isn't there. BASIC finds the rest when it gets to it. Then it stops, and Studio marks the line.
A name that's spelt wrongly gives *Unknown or missing variable*.
[all]
To see what's happening inside, put something in a Label as it goes.

= Studio's keys | shortcuts keyboard undo f9 f1
:: F9 | Runs it
:: F1 | The handbook, about the word that you're on
:: Ctrl+Z, Ctrl+Y | Undo, and do it again. It's for the form and the code together
:: Arrows | On the form: move what's chosen by a dot. With Ctrl it's 8 dots, and with Shift they change its size
:: Tab | On the form: chooses the next thing. In the code: two spaces
:: Enter | On the form: goes to the code for what's chosen
:: Ctrl+C, Ctrl+X, Ctrl+V, Ctrl+D | On the form: copy, cut, put it back, and another the same
:: Shift and a click | Chooses several. Dragging over empty form does too
:: Alt while dragging | Stops it lining up with the others

# What's on a form

= Form | main screen window box dialog showmodal
A form fills the screen, 640 dots by 216 under its title, or it's a smaller box in the middle: untick *Fills the screen*. The first is usually called Main.
[pascal]
:: Main.Run | Shows it until it's closed
:: Form2.ShowModal | Shows another in front, and gives the ModalResult of the button that closed it
:: Main.Close | Closes it
    if Form2.ShowModal = mrOk then Label1.Text := 'OK was pressed'
In *OnClose* (Being closed), this keeps it open:
    CanClose := Confirm('Leave?', 'It hasn''t been saved.')
In *OnKey*, LastKey is a key that nothing else on the form wanted.
[basic]
:: PROCform("Name.frm") | Loads one. It has to come after LIBRARY "FORMS"
:: PROCrun(Main%) | Shows it until it's closed
:: FNshow(Form2%) | Shows another in front, and gives the ModalResult of the button that closed it
:: PROCclose(Main%) | Closes it
    IF FNshow(Form2%)=1 THEN PROCtext(Label1%,"OK was pressed")
In *OnClose* (Being closed), this keeps it open:
    CanClose%=FNconfirm("Leave?","It hasn't been saved.")
In *OnKey*, Key% is a key that nothing else on the form wanted.
[all]
Leave one with Esc, or the last button with *Cancel* ticked. The Psion's own keys and icons close it too, if OnClose lets them.

= Settings that everything has | left top width height visible enabled font text caption
:: Name | What the code calls it
:: Text | The words on it
:: Left, Top | Where it is, in dots from the form's top left corner
:: Width, Height | How big it is
:: Visible | Whether it's there to be seen
:: Enabled | Whether it can be used. If not, it's grey
:: Font | 0 ordinary, 1 small, 2 bold, 3 big, 4 huge, and 5 the clock's, which only has numbers
[pascal]
    Label1.Text := 'Hello';
    Label1.Left := Label1.Left + 10;
    Button1.Visible := CheckBox1.Checked;
    if not Button1.Enabled then Button1.Enabled := True
:: SetFocus | Edit1.SetFocus puts the typing there
:: Refresh | PaintBox1.Refresh has it drawn again
[basic]
    PROCtext(Label1%,"Hello")
    PROCset(Label1%,"Left",FNget(Label1%,"Left")+10)
    PROCset(Button1%,"Visible",FNget(CheckBox1%,"Checked"))
    IF NOT FNget(Button1%,"Enabled") THEN PROCset(Button1%,"Enabled",TRUE)
:: FNtext(What%) | Its words
:: PROCtext(What%,"New words") | Changes them
:: FNget(What%,"Setting") | Any setting that's a number, or TRUE or FALSE
:: PROCset(What%,"Setting",Value%) | Changes one
:: PROCfocus(What%) | Puts the typing there

= Label | words title caption align
Words that can't be typed in. *Align* puts them at the left, the centre or the right. If they're too long for its width they go on to another line, if it's high enough.
[pascal]
    Label1.Text := 'You have ' + IntToStr(N) + ' left'
[basic]
    PROCtext(Label1%,"You have "+STR$(N%)+" left")

= Button | press click default cancel modalresult
Something to press. Double-click it for the code. *Default* has Enter press it from anywhere on the form, and *Cancel* does the same for Esc.
*ModalResult*, if it isn't 0, closes the form when it's pressed, and it's what the form gives back. 1 is usual for OK and 2 for Cancel, and then the button needs no code at all.
[pascal]
    procedure Button1Click;
    begin
      Button1.Text := 'Pressed'
    end;
[basic]
    DEF PROCButton1Click
    PROCtext(Button1%,"Pressed")
    ENDPROC

= Edit | type input box number password value
One line to type in. *Numbers* only lets numbers be typed, and *Password* shows dots. *OnChange* happens with every letter.
[pascal]
:: Edit1.Text | What's in it
:: Edit1.Value | The same, as a number. It's 0 if it isn't one
    Label1.Text := FixedToStr(Edit1.Value * 1.2, 2);
    Edit1.Text := '';
    Edit1.SetFocus
[basic]
:: FNtext(Edit1%) | What's in it
:: FNvalue(Edit1%) | The same, as a number. It's 0 if it isn't one
    PROCtext(Label1%,FNfixed(FNvalue(Edit1%)*1.2,2))
    PROCtext(Edit1%,"")
    PROCfocus(Edit1%)

= Memo | lines notes editor long text readonly
Lots of lines to type in, which scroll. *ReadOnly* is for showing something long.
[pascal]
:: Memo1.Text | All of it, up to 255 letters
:: Memo1.Lines | Each line, just as a list's Items are: Add, Clear, Count and so on
    Memo1.Lines.Clear;
    Memo1.Lines.Add('The first line');
    if Memo1.Lines.LoadFromFile('NOTES.TXT') then Label1.Text := IntToStr(Memo1.Lines.Count) + ' lines'
[basic]
A Memo's lines are looked after just as a list's are.
    PROCclear(Memo1%)
    PROCadd(Memo1%,"The first line")
    IF FNload(Memo1%,"NOTES.TXT") THEN PROCtext(Label1%,STR$(FNcount(Memo1%))+" lines")

= CheckBox | tick checked option on off
Something that's on or off. Its *Text* is beside it. *OnClick* happens when it's changed.
[pascal]
    if CheckBox1.Checked then Label1.Text := 'On' else Label1.Text := 'Off'
[basic]
    IF FNget(CheckBox1%,"Checked") THEN PROCtext(Label1%,"On") ELSE PROCtext(Label1%,"Off")

= RadioButton | choice option group checked
One of a few, where only one can be chosen. Those with the same *Group* number go together, so a form can have two sets of them. Tick *Checked* for the one that's chosen to begin with.
[pascal]
    if RadioButton1.Checked then Label1.Text := RadioButton1.Text
[basic]
    IF FNget(RadioButton1%,"Checked") THEN PROCtext(Label1%,FNtext(RadioButton1%))

= ListBox | list items itemindex add delete choose
A list to choose from, which scrolls if there's too much of it. *OnChange* happens when something's chosen, and *OnDblClick* for a second tap on it or Enter. The first is number 0, and *ItemIndex* is -1 if none is chosen.
[pascal]
:: ListBox1.Items.Add(S) | Puts another at the end
:: ListBox1.Items.Delete(I) | Takes one out
:: ListBox1.Items.Clear | Takes them all out
:: ListBox1.Items.Count | How many there are
:: ListBox1.Items[I] | One of them, to look at or change
:: ListBox1.Items.LoadFromFile(Name) | Fills it from a file, a line for each. True if it could
:: ListBox1.Items.SaveToFile(Name) | Keeps it in one. True if it could
:: ListBox1.ItemIndex | Which is chosen, and you can change it
    ListBox1.Items.Add(Edit1.Text);
    I := ListBox1.ItemIndex;
    if I >= 0 then Label1.Text := ListBox1.Items[I]
[basic]
:: PROCadd(List%,S$) | Puts another at the end
:: PROCdelete(List%,I%) | Takes one out
:: PROCclear(List%) | Takes them all out
:: FNcount(List%) | How many there are
:: FNitem(List%,I%) | One of them
:: PROCitem(List%,I%,S$) | Changes one
:: FNload(List%,"FILE.TXT") | Fills it from a file, a line for each. TRUE if it could
:: FNsave(List%,"FILE.TXT") | Keeps it in one. TRUE if it could
:: FNindex(List%) | Which is chosen
:: PROCindex(List%,I%) | Chooses one
    PROCadd(ListBox1%,FNtext(Edit1%))
    I%=FNindex(ListBox1%)
    IF I%>=0 THEN PROCtext(Label1%,FNitem(ListBox1%,I%))

= ComboBox | drop down list choose items itemindex
A list that takes only one line until it's opened. It works in the same way as a ListBox, and its Text is the one that's chosen.
[pascal]
    if ComboBox1.ItemIndex >= 0 then Label1.Text := 'You chose ' + ComboBox1.Text
[basic]
    IF FNindex(ComboBox1%)>=0 THEN PROCtext(Label1%,"You chose "+FNtext(ComboBox1%))

= ProgressBar | position min max percent
How far something's got. *Position* goes from *Min* to *Max*, which are 0 and 100 unless you change them. In the middle of something long, the screen has to be told to catch up:
[pascal]
    for I := 1 to 100 do begin
      ProgressBar1.Position := I;
      ShowProgress
    end
:: ShowProgress | Shows what's changed so far
[basic]
    FOR I%=1 TO 100
      PROCset(ProgressBar1%,"Position",I%)
      PROCupdate
    NEXT
:: PROCupdate | Shows what's changed so far

= GroupBox | frame border line round
A line round some others, with a title. It's only to look at: in Studio, dragging it takes what's inside with it.

= PaintBox | draw graphics picture canvas pen onpaint
Somewhere to draw. *OnPaint* is where it's done, and it happens whenever the box has to be drawn, so keep what it needs in variables. After changing them, have it drawn again.
[pascal]
0,0 is its top left corner. The drawing's done with the Psiren unit, so put Psiren in your *uses* line.
    procedure PaintBox1Paint;
    begin
      FillBox(0, 0, 100, 40, Light);
      FrameBox(0, 0, 100, 40, Solid);
      DrawText(8, 6, 'Hello', BoldText)
    end;
:: PaintBox1.Refresh | Has it drawn again
:: PaintBox1.StartDrawing, StopDrawing | For drawing in it from anywhere else, between the two
For the pen: *OnPenDown*, *OnPenMove* and *OnPenUp*, with PenX and PenY saying where it is.
    procedure PaintBox1PenMove;
    begin
      FillBox(PenX - 1, PenY - 1, 3, 3, Solid)
    end;
[basic]
0,0 is its bottom left corner, and each dot is 2 units both ways, so a box that's 200 dots wide is 400 units. The drawing's done with BASIC's own graphics. It's empty each time, and nothing goes outside it.
    DEF PROCPaintBox1Paint
    CIRCLE FILL 100,60,40
    GCOL 3:RECTANGLE FILL 160,20,80,80
    GCOL 7:VDU 5:MOVE 260,70:PRINT"Hello":VDU 4
    ENDPROC
:: PROCrefresh(Box%) | Has it drawn again
:: PROCdraw(Box%) | Has what's drawn after it go in the box, from anywhere else
For the pen: *OnPenDown*, *OnPenMove* and *OnPenUp*, with PenX% and PenY% saying where it is, in dots from the top left. Drawing in those needs it turned round:
    DEF PROCPaintBox1PenMove
    CIRCLE FILL PenX%*2,(FNget(PaintBox1%,"Height")-PenY%)*2,4
    ENDPROC

= Timer | clock interval tick every second
Does something every so often, while its form's in front. It can't be seen when it runs. *Interval* is in thousandths of a second, and *Enabled* starts and stops it.
Once a second is plenty for a clock. The faster it goes, the sooner the batteries run down.
[pascal]
    Timer1.Interval := 500;
    Timer1.Enabled := True
[basic]
    PROCset(Timer1%,"Interval",500)
    PROCset(Timer1%,"Enabled",TRUE)

= MenuItem | menu key ctrl shortcut
Something in the menu that the Psion's Menu key brings up. *Ctrl and* gives it a key: G is Ctrl+G. *OnClick* is what it does.

# Everyday jobs

= Say something, or ask | message dialog question confirm input askwords
[pascal]
:: ShowMessage(S) | A box with an OK button
:: Confirm(Title, Body) | Yes or No: True for yes
:: InputBox(Title, What, Usual) | Asks for some words. If they press Esc it gives Usual
    if Confirm('Empty the list?', 'Everything on it goes.') then ListBox1.Items.Clear;
    S := InputBox('Name', 'Who are you?', 'Pete')
[basic]
:: PROCmessage(S$) | A box with an OK button
:: FNconfirm(Title$,Body$) | Yes or No: TRUE for yes
:: FNinput(Title$,What$,Usual$) | Asks for some words. If they press Esc it gives Usual$
    IF FNconfirm("Empty the list?","Everything on it goes.") THEN PROCclear(ListBox1%)
    S$=FNinput("Name","Who are you?","Pete")

= Numbers and words | convert string integer real str val format decimal places
[pascal]
:: IntToStr(N) | A whole number as words
:: StrToInt(S) | And back. 0 if it isn't one
:: FloatToStr(R) | A number with a point
:: StrToFloat(S) | And back
:: FixedToStr(R, Places) | With so many places: FixedToStr(2.5, 2) is 2.50
:: UpperCase(S), LowerCase(S) | In capitals, or without
:: Trim(S) | Without the spaces at each end
    R := StrToFloat(Edit1.Text) / 4;
    Label1.Text := '£' + FixedToStr(R, 2) + ' each'
[basic]
:: STR$(N) | A number as words
:: VAL(S$) | And back. 0 if it isn't one
:: FNvalue(What%) | The number that's in an Edit
:: FNfixed(N,Places%) | With so many places: FNfixed(2.5,2) is 2.50
    R=VAL(FNtext(Edit1%))/4
    PROCtext(Label1%,"£"+FNfixed(R,2)+" each")

= Keep something for next time | save load file card remember settings
The easiest way is to let a list or a Memo do it. Put the first of these where the form comes up (*Has come up*), and the second wherever it's changed.
[pascal]
    if ListBox1.Items.LoadFromFile('MYLIST.TXT') then ;
    if not ListBox1.Items.SaveToFile('MYLIST.TXT') then ShowMessage('It couldn''t be kept')
For anything else, use a text file:
    procedure KeepScore(Score: Integer);
    var F: Text;
    begin
      Assign(F, 'SCORE.TXT');
      Rewrite(F);
      Writeln(F, Score);
      Close(F)
    end;
    function LastScore: Integer;
    var F: Text; N: Integer;
    begin
      N := 0;
      Assign(F, 'SCORE.TXT');
      {$I-} Reset(F); {$I+}
      if IOResult = 0 then begin
        Readln(F, N);
        Close(F)
      end;
      LastScore := N
    end;
Files go beside the program, in PASCAL, unless the name has another folder: 'WORDS/LIST.TXT'.
[basic]
    IF FNload(ListBox1%,"MYLIST.TXT") THEN
    ENDIF
    IF NOT FNsave(ListBox1%,"MYLIST.TXT") THEN PROCmessage("It couldn't be kept")
For anything else, use a file:
    DEF PROCkeepscore(S%)
    LOCAL F%
    F%=OPENOUT("SCORE.DAT")
    PRINT#F%,S%
    CLOSE#F%
    ENDPROC
    DEF FNlastscore
    LOCAL F%,S%
    F%=OPENIN("SCORE.DAT")
    IF F% THEN INPUT#F%,S%:CLOSE#F%
    =S%
Files go in BASIC on the card, unless the name has another folder: "WORDS/LIST.TXT".

= Another form | second dialog window modal showmodal
Press *Add another form*. It comes as a box with an OK button, whose ModalResult is 1. Put an Edit on it, and show it from the first form:
[pascal]
    if Form2.ShowModal = mrOk then Label1.Text := 'Done'
:: mrOk, mrCancel, mrYes, mrNo | 1, 2, 6 and 7, for ModalResult
[basic]
    IF FNshow(Form2%)=1 THEN PROCtext(Label1%,"Done")
[all]
What's on the second form can be looked at and changed from the first, whether it's showing or not. For something that only has to be said or asked, there are ready-made boxes: see *Say something, or ask*.

= A clock, or counting down | timer time seconds countdown
[pascal]
Put a Timer on the form with an Interval of 1000, and Dos in your *uses* line.
    procedure Timer1Timer;
    var H, M, S, C: Word;
    begin
      GetTime(H, M, S, C);
      Label1.Text := IntToStr(H) + ':' + Copy(IntToStr(100 + M), 2, 2)
    end;
[basic]
Put a Timer on the form with an Interval of 1000. TIME$ is the date and time, as Tue,29 Dec 2026.10:15:30, and TIME counts hundredths of a second.
    DEF PROCTimer1Timer
    PROCtext(Label1%,MID$(TIME$,17,5))
    ENDPROC
To count down, keep the TIME that it ends at, as *Tea* does. Taking one off at each tick falls behind.

= Chance | random dice shuffle rnd
[pascal]
:: Randomize | Once, at the beginning, so that it isn't the same each time
:: Random(N) | A whole number from 0 to N - 1
:: Random | A number from 0 up to 1
    N := Random(6) + 1
[basic]
:: RND(N%) | A whole number from 1 to N%
:: RND(1) | A number from 0 up to 1
    N%=RND(6)

= Sound | beep noise alarm speaker
The Psion can only beep, one note at a time.
[pascal]
In the Crt unit:
    Sound(880);
    Delay(200);
    NoSound
[basic]
    SOUND 1,-15,100,5
It's the channel, how loud (-15 is on, and 0 is off), the pitch (4 is a semitone, and 53 is middle C) and how long, in twentieths of a second.

= More code in another file | unit library share split
[pascal]
The + beside the files adds a *unit*. What's between interface and implementation can be used by the program, once the unit's name is in its *uses* line.
[basic]
The + beside the files adds a *library*, and puts LIBRARY in the program for it. All of its PROCs and FNs can be used by the program.

= Making it suit a Psion | battery speed screen contrast shades slow design
- The screen is 640 by 240 with four shades: paper, light, dark and ink. Light words on paper are hard to read outdoors.
- It's slow to change, so moving things blur. Change what has to be changed, and leave the rest.
- Nothing uses less battery than waiting. An app with a form does that by itself, and the processor stops until there's a key or the pen.
- Keep to a timer once a second or slower, and turn it off when it isn't needed.
- Everything should work with the keys as well as the pen. Tab and the arrows go round a form by themselves, in the order that things were put there: *In front* and *Behind* change that.
- Make what's to be tapped at least 24 dots high.
[pascal]
- Mains, in the Psiren unit, is True when it's plugged in.
[basic]
- There's about 3 MB for a program and everything it keeps.

# Drawing

[pascal]
= Psiren's own drawing | fillbox framebox drawtext dot shade psiren unit
Put Psiren in your *uses* line. In a PaintBox, places are from its top left corner. A shade is Clear, Light, Dark or Solid.
:: FillBox(X, Y, W, H, Shade) | A box, filled in
:: FrameBox(X, Y, W, H, Shade) | Only its edge
:: InvertBox(X, Y, W, H) | Turns the shades over, as for something that's chosen
:: Dot(X, Y, Shade) | One dot
:: DrawText(X, Y, S, Font) | Words. Fonts are NormalText, SmallText, BoldText, BigText, HugeText and ClockText
:: TextWide(S, Font) | How many dots wide they'd be
    procedure PaintBox1Paint;
    var I: Integer;
    begin
      for I := 0 to 9 do FillBox(I * 20, 80 - I * 8, 16, I * 8, Dark);
      DrawText(100 - TextWide('Sales', BoldText) div 2, 0, 'Sales', BoldText)
    end;

= Without a form | waitevent pen event taps titlebar menu whole screen
A program can draw the whole screen itself, with the Psiren unit. *Taps* does. It waits for something to happen, and then does something about it:
    program Doodle;
    uses Psiren;
    var E: Event;
    begin
      TitleBar('Doodle');
      FootNote('Draw with the pen. Esc leaves');
      repeat
        WaitEvent(E);
        if (E.Kind = PenDown) or (E.Kind = PenMove) then FillBox(E.X, E.Y, 3, 3, Solid)
      until (E.Kind = KeyEvent) and (E.Key = KeyEsc)
    end.
:: WaitEvent(E) | Stops the processor until there's a key or the pen. E.Kind is KeyEvent, PenDown, PenMove, PenUp or SecondEvent, once a second
:: GetEvent(E) | Doesn't wait: False if there's nothing
:: E.Key, E.Ch, E.X, E.Y, E.Shift, E.Ctrl | The key, its letter, where the pen is, and whether those are held. Keys are KeyEnter, KeyEsc, KeyUp and so on
:: TitleBar(S) | Clears the screen, with a title
:: FootNote(S) | A line along the bottom
:: Ask(Title, Body, Yes, No) | A question with one or two buttons: 1 for the first, and 0 for the other or Esc
:: AskWords(Title, What, S) | Asks for some words, and puts them in S. False if they pressed Esc
:: Menu(Choices) | A menu, of words with | between them. Which was chosen, from 1, or 0
:: SetClip(S), GetClip | What's been copied, which other programs share
:: Mains | Whether it's plugged in

= Turbo Pascal's Graph | initgraph circle line bar turbo
For lines, circles and patterns on the whole screen, as Turbo Pascal has them. It isn't for forms.
    program Rings;
    uses Graph, Crt;
    var D, M, I: Integer;
    begin
      D := Detect;
      InitGraph(D, M, '');
      for I := 1 to 11 do Circle(GetMaxX div 2, GetMaxY div 2, I * 10);
      if ReadKey = ' ' then ;
      CloseGraph
    end.
For all of its commands, see *The Graph unit*.
[basic]
= Lines and shapes | circle line rectangle draw move plot gcol graphics
These are for a PaintBox, or for the whole screen in a program without a form. X goes across from the left, and Y goes *up* from the bottom.
:: MOVE X,Y | Goes there without drawing
:: DRAW X,Y | A line to there, from where it was
:: LINE X1,Y1,X2,Y2 | A line between two places
:: RECTANGLE X,Y,W,H | A box. RECTANGLE FILL fills it in
:: CIRCLE X,Y,R | A circle. CIRCLE FILL fills it in
:: ELLIPSE X,Y,A,B | An oval, A across and B up. ELLIPSE FILL fills it in
:: POINT X,Y | One dot
:: FILL X,Y | Fills in from there to whatever's round it
:: ORIGIN X,Y | Has 0,0 somewhere else
:: GCOL N | What shade to use
:: POINT(X,Y) | What shade's there
:: PLOT K,X,Y | Everything else that BBC graphics can do, by number: PLOT 85 is a triangle, on the last two places
BY after MOVE, DRAW, POINT or FILL goes from the last place, instead of from 0,0.
    DEF PROCPaintBox1Paint
    LOCAL I%
    FOR I%=0 TO 9
      RECTANGLE FILL I%*40,0,32,I%*16
    NEXT
    LINE 0,0,400,0
    ENDPROC

= Shades | gcol colour grey palette
In a form there are 8 to choose from. GCOL 0 is the paper, GCOL 7 is the ink, and those between are greys: 4, 1, 5, 2, 6 and 3 get darker, in that order.
    DEF PROCPaintBox1Paint
    LOCAL I%
    FOR I%=0 TO 7
      GCOL I%:RECTANGLE FILL I%*40,20,40,60
    NEXT
    GCOL 7:RECTANGLE 0,20,320,60
    ENDPROC

= Words in a picture | vdu 5 print text letters
VDU 5 has PRINT put its letters where the graphics are, and VDU 4 puts that back. A letter is 16 units each way, and MOVE says where its top left goes.
    DEF PROCPaintBox1Paint
    VDU 5
    MOVE 20,100:PRINT"Sales"
    VDU 4
    ENDPROC
For bigger or prettier letters, put a Label beside it.

= Without a form | mode print mouse inkey screen game
A program can have the whole screen to itself, as on a BBC. MODE 27 fits the Psion exactly, with 16 colours as greys, and 1280 by 960 units. *MOUSE* is the pen.
    REM > Doodle
    MODE 27
    PRINT"Draw with the pen. Space leaves"
    REPEAT
      MOUSE X%,Y%,B%
      IF B% THEN CIRCLE FILL X%,Y%,4
    UNTIL INKEY(5)=32
    END
[all]

# The language, in brief

[pascal]
= The shape of a program | program uses var begin end semicolon
    program Counting;
    uses Forms;
    {$R Counting.frm}
    var
      Count: Integer;
    procedure Button1Click;
    begin
      Inc(Count);
      Label1.Text := IntToStr(Count)
    end;
    begin
      Main.Run
    end.
Things have to come before they're used, so your own procedures go above whatever calls them. Lines are joined with semicolons. { This is a note } and so is // this.

= Variables | var integer string real boolean array record const type
:: Integer | A whole number, from -32768 to 32767
:: LongInt | A bigger one, to about 2,000 million
:: Byte, Word, ShortInt | 0 to 255, 0 to 65535, and -128 to 127
:: Real, Double | A number with a point. They're the same here, with about 15 figures. Single has about 7
:: String | Words, up to 255 letters. String[20] has room for 20
:: Char | One letter
:: Boolean | True or False
:: array[1..10] of Integer | Ten of them: A[1] to A[10]
:: record | Several things kept together: P.Name, P.Age
:: set of | Some out of a few: if C in ['A'..'Z']
:: Text, file of | A file
    N := 5;
    S := 'Hello';
    R := N / 2;
    B := R > 2

= Choosing and repeating | if then else case for while repeat
    if N > 10 then Label1.Text := 'Big'
    else if N > 5 then Label1.Text := 'Middling'
    else Label1.Text := 'Small';
    case N of
      1: Label1.Text := 'One';
      2..5: Label1.Text := 'A few'
    else
      Label1.Text := 'Lots'
    end;
    for I := 1 to 10 do N := N + I;
    while N > 0 do N := N div 2;
    repeat
      N := N + 1
    until N = 10
For more than one thing, put begin and end round them. There's no semicolon before else.
:: Break | Leaves a loop
:: Continue | Goes on to its next turn
:: Exit | Leaves the procedure

= Procedures and functions | procedure function var result parameters
    function Tax(Amount: Real): Real;
    begin
      Tax := Amount * 0.2
    end;
    procedure SwapThem(var A, B: Integer);
    var T: Integer;
    begin
      T := A; A := B; B := T
    end;
A function gives back whatever its own name is set to. With *var*, a procedure can change what it's given. Without that it has a copy.

= What's different from Turbo Pascal | turbo borland 5.5 differences pc
- A Real is 8 bytes and so is a Double. Pointers are 4 bytes, and nothing has to fit in 64 KB.
- Arrays are checked, unless there's a {$R-}. A form is brought in by {$R Name.frm}.
- What's only for a PC isn't there: asm, inline, Mem, Port, Intr.
- PSIREN is defined, for {$IFDEF PSIREN}.
- Objects can have a *property*, as in Delphi.
[basic]
= The shape of a program | library procform end def rem
    REM > Counting
    LIBRARY "FORMS"
    PROCform("Counting.frm")
    Count%=0
    PROCrun(Main%)
    END
    
    DEF PROCButton1Click
    Count%+=1
    PROCtext(Label1%,STR$(Count%))
    ENDPROC
There are no line numbers to look after. END has to come before the first DEF, or it runs on into it. Several things can go on a line, with colons between them. BASIC's words are in capitals.

= Variables | integer string real array dim local names
:: N% | A whole number, to about 2,000 million
:: N | A number with a point, with about 9 figures
:: S$ | Words, up to 255 letters
:: DIM A%(10) | Eleven of them: A%(0) to A%(10)
:: LOCAL N% | One that's only for this PROC
Capitals matter: Count% and count% are different. A name can't begin with one of BASIC's words in capitals, such as ENDgame%.
    N%=5
    S$="Hello"
    R=N%/2
    N%+=1

= Choosing and repeating | if then else endif case when while repeat for
    IF N%>10 THEN S$="Big" ELSE S$="Small"
    IF N%>10 THEN
      S$="Big"
    ELSE
      S$="Small"
    ENDIF
    CASE N% OF
    WHEN 1:S$="One"
    WHEN 2,3,4:S$="A few"
    OTHERWISE:S$="Lots"
    ENDCASE
    FOR I%=1 TO 10:N%+=I%:NEXT
    WHILE N%>0:N%=N% DIV 2:ENDWHILE
    REPEAT
      N%+=1
    UNTIL N%=10
An IF with lines of its own has nothing after THEN.

= Procedures and functions | def proc fn endproc local return
    DEF PROCgreet(N$)
    LOCAL S$
    S$="Hello, "+N$
    PROCmessage(S$)
    ENDPROC
    DEF FNtax(A)
    =A*0.2
A function ends at a line that begins with =, and that's what it gives. Everything's shared with the rest of the program, unless it's LOCAL or in the brackets. With RETURN before a name in the brackets, it can change what it's given.

= What's different on the Psion | bbc archimedes risc os sys differences
- It's Acorn's own BASIC V, so what works on an Archimedes in BASIC works here. RISC OS's desktop isn't there, and neither is a 6502.
- LIBRARY takes plain text files as well as saved programs. LIBRARY "FORMS" is built in.
- Files are in the card's BASIC folder. Another folder is "WORDS/NAME.TXT", with a / and not a full stop.
- While there's a form, PRINT has nowhere to go except in a PaintBox after VDU 5.
- Esc closes a form. While your own code's busy, Esc stops it with an error, as ever.
[all]

# Word by word

[pascal]
= Words and letters | string copy pos length delete insert concat
:: Length(S) | How many letters
:: Copy(S, From, Count) | Some of them. The first is 1
:: Pos(Part, S) | Where one is in another, or 0
:: Delete(S, From, Count) | Takes some out of S
:: Insert(Part, S, At) | Puts some into S
:: Concat(A, B) | Joins them, as A + B does
:: UpCase(C) | One letter as a capital
:: Str(N, S) | Puts a number in S as words. Str(R:0:2, S) has two places
:: Val(S, N, Code) | Gets a number from S. Code is 0 if it was one
:: Chr(N), Ord(C) | A letter from its number, and back
:: S[I] | One letter of it
    S := Copy('Psion', 1, 3);
    I := Pos('s', S);
    Val('42', N, I)

= Sums | sqrt sin round trunc abs maths
:: +, -, *, / | / always gives a Real
:: div, mod | Whole numbers divided, and what's left over
:: and, or, xor, not | For True and False, or for the bits of whole numbers
:: shl, shr | Moves the bits along
:: Abs(X), Sqr(X), Sqrt(X) | Without its minus, times itself, and the square root
:: Round(R), Trunc(R) | The nearest whole number, and without what's after the point
:: Int(R), Frac(R) | What's before the point and after it, still Reals
:: Sin, Cos, ArcTan | In radians
:: Exp(X), Ln(X), Pi | As you'd expect
:: Odd(N) | True for 1, 3, 5
:: Inc(N), Dec(N) | One more, one less. Inc(N, 5) is five more
:: Succ(X), Pred(X) | The next, and the one before
:: Low(A), High(A) | An array's first and last
:: Hi(N), Lo(N), Swap(N) | A Word's top byte, its bottom one, and the two changed over
:: Random(N), Randomize, RandSeed | Chance
:: MaxInt, MaxLongInt | 32767 and 2147483647

= Files | assign reset rewrite append readln writeln eof ioresult
:: Assign(F, Name) | Says which file F is
:: Reset(F) | Opens it to read
:: Rewrite(F) | Makes a new one, in place of any that's there
:: Append(F) | Opens a Text file to add to its end
:: Readln(F, S), Read(F, C) | Gets a line, or part of one
:: Writeln(F, S), Write(F, S) | Puts one
:: Eof(F), Eoln(F) | At the end of the file, or the line
:: SeekEof(F), SeekEoln(F) | The same, after any spaces
:: Close(F) | Finishes with it. What's written isn't safe until then
:: Flush(F) | Has a Text file written as far as it's got
:: IOResult | After {$I-}: 0 if the last thing worked
:: Erase(F), Rename(F, Name) | Deletes it, or gives it another name
:: Seek(F, N), FilePos(F), FileSize(F) | Going to a record, where it is, and how many there are
:: Truncate(F) | Cuts it off where it is
:: BlockRead(F, B, N, Got), BlockWrite(F, B, N, Got) | A lot at a time, for a file of no type
:: SetTextBuf(F, B) | A bigger buffer for a Text file
:: ChDir(S), MkDir(S), RmDir(S), GetDir(D, S) | Folders
:: FileMode | How Reset opens a file: 0 to read, 2 for both

= Memory and the rest | new dispose getmem halt exit sizeof
:: New(P), Dispose(P) | Makes something for a pointer, and gives it back
:: GetMem(P, N), FreeMem(P, N) | So many bytes
:: Mark(P), Release(P) | Gives back everything since
:: MemAvail, MaxAvail | How much there is, and the biggest piece
:: SizeOf(X) | How many bytes it takes
:: FillChar(X, N, V), Move(A, B, N) | Fills or copies bytes
:: Addr(X), Assigned(P), nil | Where it is, whether P has something, and nothing
:: TypeOf(X), Fail | For objects
:: Halt(N), RunError(N), ExitCode, ExitProc | Stops the program, and what's done as it does
:: ParamCount, ParamStr(N) | What it was run with
:: Include(S, X), Exclude(S, X) | Puts something in a set, or takes it out

= The Crt unit | clrscr gotoxy textcolor readkey delay sound keypressed
For programs that write on a screen of 80 letters by 25, without a form. Sound and Delay are useful in any.
:: ClrScr, ClrEol | Clears the screen, or the rest of the line
:: GotoXY(X, Y), WhereX, WhereY | Where the next letter goes. The first is 1, 1
:: TextColor(C), TextBackground(C) | 16 colours, shown as greys: Black, Red, White and so on
:: HighVideo, LowVideo, NormVideo | Brighter, dimmer, and as it was
:: Window(X1, Y1, X2, Y2) | Only uses that part
:: InsLine, DelLine | Puts in a line, or takes one out
:: TextMode(M) | BW40 and CO40 have bigger letters
:: ReadKey, KeyPressed | Waits for a key, and whether there's been one
:: Delay(Ms) | Waits, in thousandths of a second
:: Sound(Hz), NoSound | Starts a beep, and stops it
:: AssignCrt(F) | A Text file that's the screen

= The Dos unit | date time findfirst directory getdate disk
:: GetDate(Y, M, D, W) | The date. W is the day of the week, and Sunday is 0
:: GetTime(H, M, S, C) | The time. C is hundredths of a second
:: FindFirst(Path, Attr, R), FindNext(R) | Goes through the files in a folder. DosError is 0 while there are more
:: DiskFree(0), DiskSize(0) | The card, in bytes
:: PackTime(D, N), UnpackTime(N, D) | A file's time, as parts and as a number
:: FExpand(S), FSplit(S, D, N, E), FSearch(S, L) | A file's whole name, in parts, or looked for
:: GetEnv(S) | From DOS's environment
    procedure ListFiles;
    var R: SearchRec;
    begin
      FindFirst('*.TXT', AnyFile, R);
      while DosError = 0 do begin
        ListBox1.Items.Add(R.Name);
        FindNext(R)
      end
    end;

= The Graph unit | initgraph line circle bar text fill pattern colour
:: InitGraph(D, M, ''), CloseGraph | Begins and ends. D is Detect
:: GraphResult, GraphErrorMsg(N) | Whether that worked
:: GetMaxX, GetMaxY, GetMaxColor | The last of each: 639, 239 and 15
:: Line, LineTo, LineRel, MoveTo, MoveRel | Lines
:: Rectangle, Bar, Bar3D, DrawPoly, FillPoly | Boxes, and shapes with corners
:: Circle, Arc, Ellipse, FillEllipse, PieSlice, Sector | Round ones. Angles are in degrees
:: PutPixel(X, Y, C), GetPixel(X, Y) | One dot
:: FloodFill(X, Y, Border) | Fills in as far as that colour
:: SetColor, SetBkColor, SetFillStyle, SetFillPattern, SetLineStyle, SetWriteMode | How it's drawn
:: OutText, OutTextXY, SetTextStyle, SetTextJustify, SetUserCharSize | Words
:: TextWidth(S), TextHeight(S) | How big they'd be
:: SetViewPort, ClearViewPort, ClearDevice, GraphDefaults | Part of the screen, and clearing it
:: ImageSize, GetImage, PutImage | Copying part of it
:: SetActivePage, SetVisualPage | Drawing on one screen while another shows
:: SetPalette, SetAllPalette, SetRGBPalette, GetPalette, GetPaletteSize | Which grey each colour is
:: GetX, GetY, GetColor, GetBkColor, GetFillSettings, GetLineSettings, GetTextSettings, GetViewSettings, GetArcCoords, GetFillPattern | How things are now
:: DetectGraph, GetGraphMode, SetGraphMode, GetModeName, GetModeRange, GetMaxMode, GetDriverName, RestoreCrtMode, GetAspectRatio, SetAspectRatio | For Turbo Pascal's sake

= Pascal's own words | keywords reserved goto with object constructor
:: program, unit, uses, interface, implementation | The parts of a file
:: const, type, var, label | What's declared
:: begin, end | Round several things that count as one
:: if, then, else, case, of | Choosing
:: for, to, downto, do, while, repeat, until | Repeating
:: procedure, function, forward | Your own. Forward promises one that comes later
:: with | with P do Name := 'Pete' saves saying P each time
:: goto | Goes to a label
:: array, record, set, file, string, packed | Kinds of things
:: object, constructor, destructor, virtual, inherited, private, property | Objects
:: in | Whether something's in a set
:: absolute | A variable in the same place as another
[basic]
= The FORMS library | procform procrun fntext procset fnconfirm forms library
It's built in, and LIBRARY "FORMS" is all it needs. If your program has a PROC or FN of its own with the same name, yours is used.
:: PROCform, PROCrun, FNshow, PROCclose | Forms: see *Form*
:: FNtext, PROCtext, FNvalue, FNget, PROCset | Words and settings: see *Settings that everything has*
:: PROCadd, PROCdelete, PROCclear, FNcount, FNitem, PROCitem, FNindex, PROCindex, FNload, FNsave | Lists: see *ListBox*
:: PROCmessage, FNconfirm, FNinput | See *Say something, or ask*
:: PROCfocus(What%) | Puts the typing there
:: PROCrefresh(Box%), PROCdraw(Box%) | See *PaintBox*
:: PROCupdate | Shows what's changed so far
:: FNfixed(N,Places%) | A number with so many places
:: Key% | The last key that OnKey was for
:: PenX%, PenY% | Where the pen is
:: Sender% | Which thing it's all about, if several share a PROC
:: CanClose% | Make this FALSE in OnClose to keep the form open

= Words and letters | string left mid right instr len chr asc
:: LEN(S$) | How many letters
:: LEFT$(S$,N%), RIGHT$(S$,N%) | The first few, and the last few
:: MID$(S$,From%,N%) | Some from the middle. The first is 1
:: INSTR(S$,Part$) | Where one is in another, or 0
:: STR$(N), STR$~(N%) | A number as words, or in hexadecimal
:: VAL(S$) | Words as a number
:: CHR$(N%), ASC(S$) | A letter from its number, and back
:: STRING$(N%,S$) | The same again, so many times
:: EVAL(S$) | Works out what's in a string, as if it were in the program
:: +, += | Joins them: S$+="more"
LEFT$, MID$ and RIGHT$ can also be on the left of =, to change part of a string.
    S$=LEFT$("Psion",3)
    I%=INSTR(S$,"s")
    MID$(S$,1,1)="K"

= Sums | sqr sin int abs maths div mod
:: +, -, *, /, ^ | ^ is to the power of
:: DIV, MOD | Whole numbers divided, and what's left over
:: AND, OR, EOR, NOT | For TRUE and FALSE, or for the bits of whole numbers
:: <<, >>, >>> | Moves the bits along
:: ABS, SGN, INT, SQR | Without its minus, -1 0 or 1, the whole number below, and the square root
:: SIN, COS, TAN, ASN, ACS, ATN | In radians
:: RAD, DEG, PI | Degrees to radians, and back
:: LN, LOG, EXP | Logarithms, to e and to 10, and back
:: RND(N%), RND(1), RND(-N%) | Chance: 1 to N%, 0 to 1, and beginning again from N%
:: SUM(A%()), SUMLEN(A$()), MOD(A()) | All of an array added up, how long its strings are together, and the root of its squares
:: TRUE, FALSE | -1 and 0
:: &FF, %1010 | Hexadecimal, and binary
:: @% | How PRINT and STR$ show numbers

= Files | openin openout print# input# eof close
:: OPENIN(N$), OPENOUT(N$), OPENUP(N$) | Opens one to read, makes a new one, or both reads and writes. 0 if it isn't there
:: PRINT#F%,A%,S$ | Puts things in it, for INPUT# to get
:: INPUT#F%,A%,S$ | Gets them back, in the same order
:: BPUT#F%,S$ | Puts a line of plain text
:: GET$#F% | Gets a line of plain text
:: BPUT#F%,N%, BGET#F% | One byte
:: EOF#F% | TRUE at the end
:: PTR#F%, EXT#F% | Where it is, and how long the file is. Both can be changed
:: CLOSE#F% | Finishes with it. What's written isn't safe until then
:: OSCLI("DELETE "+N$) | Any star command. *CAT, *DELETE, *RENAME, *COPY, *TYPE, *LOAD, *SAVE and *CDIR are about files
    F%=OPENOUT("LINES.TXT")
    BPUT#F%,"The first line"
    CLOSE#F%
    F%=OPENIN("LINES.TXT")
    WHILE NOT EOF#F%
      S$=GET$#F%
    ENDWHILE
    CLOSE#F%

= Time, keys and the pen | time inkey get mouse wait
:: TIME | Counts hundredths of a second. It can be set
:: TIME$ | The date and time, as Tue,29 Dec 2026.10:15:30
:: GET, GET$ | Waits for a key
:: INKEY(N%), INKEY$(N%) | Waits so many hundredths of a second for one: -1 or "" if there wasn't
:: INKEY(-99) | Whether Space is down now. Other keys have other numbers, as on a BBC
:: INPUT A% | Has something typed
:: ADVAL(-1) | How many keys are waiting to be read
:: MOUSE X%,Y%,B% | Where the pen is, and B% is 4 while it's down
:: WAIT | Waits for the screen

= Printing | print tab cls colour mode vdu
For programs without a form.
:: PRINT A;" ";B | A semicolon has the next thing straight after. At the end, it stays on the line
:: TAB(X%), TAB(X%,Y%), SPC(N%) | In PRINT: goes to a place, or leaves spaces
:: CLS, CLG | Clears the words, or the graphics
:: COLOUR N%, GCOL N% | What colour words and graphics are. 128 more is for behind them
:: TINT | Goes after a colour, in the modes with 256
:: MODE N% | 0 to 15 are a BBC's and an Archimedes'. 25 to 28 fit the Psion, with 2, 4, 16 and 256 colours
:: VDU A,B,C | Sends codes to the screen. VDU 23 makes letters, 24 and 28 make windows, 5 joins words to graphics
:: ON, OFF | Shows or hides the cursor
:: POS, VPOS, COUNT, WIDTH | Where the cursor is, how much is on the line, and how long lines are

= Repeating, choosing and going | if case for while repeat goto on error
:: IF, THEN, ELSE, ENDIF | Choosing
:: CASE, OF, WHEN, OTHERWISE, ENDCASE | One of several
:: FOR, TO, STEP, NEXT | Counting
:: REPEAT, UNTIL | Until something's so. It's always done once
:: WHILE, ENDWHILE | While it is
:: DEF, PROC, FN, ENDPROC, LOCAL, RETURN | Your own
:: END, STOP, QUIT | Finishes, stops with a message, or leaves BASIC
:: ON ERROR | What to do about a mistake, instead of stopping: ON ERROR LOCAL is for this PROC, and ON ERROR OFF puts it back
:: ERR, ERL, REPORT, REPORT$ | Its number, its line, and what it was
:: ERROR N%,S$ | Makes one of your own
:: GOTO, GOSUB, ON | They need line numbers, so they're best left
    ON ERROR LOCAL S$="It isn't there":ENDPROC

= Arrays and data | dim data read restore swap
:: DIM A%(10), DIM N$(5,5) | Makes one. It begins at 0
:: DIM(A%(),1) | How big it is
:: A%()=0, A%()+=1 | All of it at once
:: DATA, READ, RESTORE | A list that's in the program, getting the next from it, and going back to the start
:: SWAP A,B | Changes them over
:: LET | Isn't needed
    DATA 3,1,2
    RESTORE
    FOR I%=1 TO 3:READ N%:NEXT

= Sound | sound envelope voice tempo beats
The Psion can only beep, so the lowest channel's note is what you hear.
:: SOUND C,A,P,D | Channel, how loud, pitch, and how long in twentieths of a second. SOUND OFF and SOUND ON are for all of it
:: ENVELOPE | 14 numbers. Only what they do to the pitch can be heard
:: BEATS, BEAT, TEMPO | Keeping time
:: VOICE, VOICES, STEREO | They do nothing here

= The insides | sys call usr assembler memory library
:: LIBRARY N$, INSTALL, OVERLAY | Another file's PROCs and FNs
:: SYS "Name",A TO B | Asks the system for something. Only some of RISC OS's calls are here
:: ?A%, !A%, $A% | A byte, a word or a string in memory
:: DIM B% 100 | Some memory, and where it is
:: [ and ] | ARM assembler goes between them. The 5mx's processor does ARMv4T, with no floating point
:: CALL A%, USR(A%) | Runs it
:: PAGE, TOP, LOMEM, HIMEM, END | Where the program and its variables are
:: OPT, TRACE, CLEAR, CHAIN, REM | How assembler's shown, showing lines as they run, forgetting every variable, running another program, and a note

= At the prompt | list run save load edit renumber commands
On the Psion, BASIC has a prompt as well. These are for there, and not for programs.
:: EDIT | The whole program, to change as you like. Ctrl+R there runs it
:: RUN, NEW, OLD | Runs it, clears it, and gets it back
:: LIST, LISTO | Shows it. LISTO 3 sets it out more clearly
:: LOAD, SAVE, APPEND | SAVE "NAME" keeps it in BASIC on the card
:: TEXTLOAD, TEXTSAVE | The same, as plain text
:: AUTO, RENUMBER, DELETE | Line numbers
:: LVAR, HELP, CRUNCH | Every variable, help about a word, and taking out spaces
:: TWIN, TWINO | Acorn's old editor, which isn't here. Use EDIT
`;
if (typeof module !== 'undefined') module.exports = HANDBOOK;
