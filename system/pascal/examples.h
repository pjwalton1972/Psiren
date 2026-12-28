// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Pete Walton
// The Pascal programs that come with Psiren, and with Psiren Studio.
#pragma once

namespace kept {
// What there is to look at to begin with.
inline const struct Example { const char *name, *text; } EXAMPLES[] = {{"Shopping.pas", R"(program Shopping;
{ A shopping list, made with a form. The form's in Shopping.frm: what's
  on it has the same names here, and what to do about each is below. }
uses Forms;
{$R Shopping.frm}

const
  Done = ' (got)';
  Kept = 'SHOPPING.TXT';

function Got(I: Integer): Boolean;
begin
  Got := Pos(Done, List.Items[I]) > 0
end;

{ Says how many are left, and which buttons are any use. }
procedure Update;
var I, N: Integer;
begin
  N := 0;
  for I := 0 to List.Items.Count - 1 do if not Got(I) then Inc(N);
  if List.Items.Count = 0 then Left_.Text := 'Type something to buy, and press Enter'
  else if N = 0 then Left_.Text := 'That''s everything'
  else Left_.Text := IntToStr(N) + ' to get';
  GotIt.Enabled := List.ItemIndex >= 0;
  Remove.Enabled := List.ItemIndex >= 0;
  if (List.ItemIndex >= 0) and Got(List.ItemIndex) then GotIt.Text := 'Not got it' else GotIt.Text := 'Got it'
end;

procedure Changed;
begin
  if not List.Items.SaveToFile(Kept) then ShowMessage('It couldn''t be kept on the card');
  Update
end;

procedure MainShow;
begin
  if List.Items.LoadFromFile(Kept) then ;
  Update
end;

procedure AddItClick;
begin
  if Trim(What.Text) <> '' then begin
    List.Items.Add(Trim(What.Text));
    List.ItemIndex := List.Items.Count - 1;
    What.Text := '';
    Changed
  end;
  What.SetFocus
end;

procedure ListChange;
begin
  Update
end;

procedure GotItClick;
var I: Integer;
begin
  I := List.ItemIndex;
  if Got(I) then List.Items[I] := Copy(List.Items[I], 1, Pos(Done, List.Items[I]) - 1)
  else List.Items[I] := List.Items[I] + Done;
  Changed
end;

procedure RemoveClick;
begin
  List.Items.Delete(List.ItemIndex);
  Changed
end;

procedure TidyClick;
var I: Integer;
begin
  for I := List.Items.Count - 1 downto 0 do if Got(I) then List.Items.Delete(I);
  Changed
end;

procedure EmptyClick;
begin
  if Confirm('Empty the list?', 'Everything on it goes.') then begin
    List.Items.Clear;
    Changed
  end
end;

begin
  Main.Run
end.
)"}, {"Shopping.frm", R"(Form Main
  Text=Shopping
  OnShow=MainShow
Label Label1
  Left=16
  Top=10
  Width=70
  Text=To buy
Edit What
  Left=86
  Top=8
  Width=290
  Text=
Button AddIt
  Left=386
  Top=7
  Width=84
  Text=Add
  Default=1
  OnClick=AddItClick
ListBox List
  Left=16
  Top=44
  Width=454
  Height=136
  OnChange=ListChange
  OnDblClick=GotItClick
Button GotIt
  Left=490
  Top=44
  Width=130
  Text=Got it
  Enabled=0
  OnClick=GotItClick
Button Remove
  Left=490
  Top=80
  Width=130
  Text=Take it off
  Enabled=0
  OnClick=RemoveClick
Label Left_
  Left=16
  Top=188
  Width=454
  Font=1
MenuItem Tidy
  Text=Take off what's been got
  Key=T
  OnClick=TidyClick
MenuItem Empty
  Text=Empty the list
  OnClick=EmptyClick
)"}, {"Bill.pas", R"(program SplitBill;
{ Splits a bill between some people, as they're typed in and tapped. }
uses Forms, Psiren;
{$R Bill.frm}

const
  Tips: array[0..4] of Real = (0, 10, 12.5, 15, 20);
var
  N: Integer;

procedure WorkItOut;
var Total, Share: Real;
begin
  if N = 0 then N := 4;
  Total := Cost.Value * (1 + Tips[Tip.ItemIndex] / 100);
  Share := Total / N;
  if ToTen.Checked then Share := Int(Share * 10 + 0.9999) / 10
  else if ToPound.Checked then Share := Int(Share + 0.9999)
  else Share := Int(Share * 100 + 0.9999) / 100;
  Each.Text := '£' + FixedToStr(Share, 2) + ' each';
  Sums.Text := 'With the tip it''s £' + FixedToStr(Total, 2) + '. Everybody''s £' + FixedToStr(Share, 2) + ' makes £' + FixedToStr(Share * N, 2) + '.';
  People.Text := IntToStr(N);
  Fewer.Enabled := N > 1;
  More.Enabled := N < 12;
  Table.Refresh
end;

procedure FewerClick;
begin
  Dec(N); WorkItOut
end;

procedure MoreClick;
begin
  Inc(N); WorkItOut
end;

{ Somebody for each of them, in the PaintBox. }
procedure TablePaint;
var I, X: Integer;
begin
  for I := 0 to N - 1 do begin
    X := I * 28 + 4;
    FillBox(X + 6, 14, 10, 2, Solid); FillBox(X + 4, 16, 14, 10, Solid); FillBox(X + 6, 26, 10, 2, Solid);
    FillBox(X + 2, 32, 18, 4, Dark); FillBox(X, 36, 22, 26, Dark)
  end;
  FillBox(0, 62, 340, 4, Solid)
end;

begin
  Main.Run
end.
)"}, {"Bill.frm", R"(Form Main
  Text=Split the bill
  OnShow=WorkItOut
Label Label1
  Left=16
  Top=14
  Width=110
  Text=The bill, £
Edit Cost
  Left=130
  Top=12
  Width=120
  Numbers=1
  Text=48.60
  OnChange=WorkItOut
Label Label2
  Left=16
  Top=50
  Width=110
  Text=A tip of
ComboBox Tip
  Left=130
  Top=48
  Width=120
  Items=Nothing|10%|12.5%|15%|20%
  ItemIndex=1
  OnChange=WorkItOut
Label Label3
  Left=16
  Top=86
  Width=110
  Text=People
Button Fewer
  Left=130
  Top=84
  Width=36
  Text=-
  OnClick=FewerClick
Button More
  Left=214
  Top=84
  Width=36
  Text=+
  OnClick=MoreClick
Label People
  Left=168
  Top=86
  Width=44
  Align=centre
  Font=2
  Text=4
GroupBox Rounding
  Left=16
  Top=120
  Width=234
  Height=90
  Text=Each pays
RadioButton ToPenny
  Left=30
  Top=139
  Width=200
  Text=To the penny
  Checked=1
  OnClick=WorkItOut
RadioButton ToTen
  Left=30
  Top=161
  Width=200
  Text=Up to the next 10p
  OnClick=WorkItOut
RadioButton ToPound
  Left=30
  Top=183
  Width=200
  Text=Up to the next £1
  OnClick=WorkItOut
Label Each
  Left=280
  Top=8
  Width=340
  Height=44
  Font=4
Label Sums
  Left=280
  Top=60
  Width=340
  Height=48
PaintBox Table
  Left=280
  Top=116
  Width=344
  Height=94
  OnPaint=TablePaint
)"}, {"Taps.pas", R"(program Taps;
{ An app for Psiren: it counts taps, and leaves a dot where each was.
  Everything in the Psiren unit is in here somewhere, or near enough. }
uses Psiren;
var
  E: Event;
  Count: Integer;
  Name, S: string;

procedure Paint;
begin
  FillBox(0, 0, ScreenWidth, ScreenHeight, Clear);
  TitleBar('Taps');
  Str(Count, S);
  DrawText(20, 30, Name + ' has tapped this many times', NormalText);
  FrameBox(20, 56, TextWide(S, HugeText) + 20, 44, Solid);
  DrawText(30, 60, S, HugeText);
  FootNote('Tap anywhere    Menu for more    Esc leaves')
end;

begin
  Name := 'Somebody'; Count := 0;
  Paint;
  repeat
    WaitEvent(E);  { the Psion sleeps until something happens }
    case E.Kind of
      PenDown: begin Inc(Count); Paint; FillBox(E.X - 3, E.Y - 3, 7, 7, Dark) end;
      PenMove: FillBox(E.X - 1, E.Y - 1, 3, 3, Solid);
      KeyEvent:
        if E.Key = KeyMenu then
          case Menu('Who is it?|Start again|About') of
            1: if AskWords('Taps', 'Your name', Name) then Paint else Paint;
            2: if Ask('Start again?', 'The count goes back to nothing.', 'Yes', 'No') = 1 then begin Count := 0; Paint end;
            3: Ask('Taps', 'Written in Pascal, on a Psion.', 'OK', '')
          end
    end
  until (E.Kind = KeyEvent) and (E.Key = KeyEsc)
end.
)"}, {"Curves.pas", R"(program Curves;
{ Lissajous figures, with the Graph unit. Any key draws another. }
uses Graph, Crt;
var
  Driver, Mode, A, B, I: Integer;
  T, CX, CY: Real;
begin
  Driver := Detect;
  InitGraph(Driver, Mode, '');
  if GraphResult <> grOk then Halt(1);
  Randomize;
  CX := GetMaxX / 2; CY := GetMaxY / 2;
  repeat
    ClearDevice;
    A := Random(5) + 1; B := Random(5) + 2;
    SetColor(DarkGray);
    Line(0, GetMaxY div 2, GetMaxX, GetMaxY div 2);
    Line(GetMaxX div 2, 0, GetMaxX div 2, GetMaxY);
    SetColor(White);
    MoveTo(Round(CX), Round(CY));
    for I := 1 to 360 do begin
      T := I * Pi / 180;
      LineTo(Round(CX + Sin(A * T) * CX * 0.9), Round(CY + Sin(B * T) * CY * 0.9))
    end;
    OutTextXY(4, 4, 'Esc leaves')
  until ReadKey = #27;
  CloseGraph
end.
)"}};
}
