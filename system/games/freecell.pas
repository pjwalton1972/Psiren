program FreeCell;
{ All face up, and nearly all of them can be won. The cards and the table
  are in Cards.pas: this is only what's different about it. }
uses Psiren, Cards;

type
  TFreeCell = object(TCardGame)
    procedure Deal; virtual;
    function Movable(P, I: Integer): Boolean; virtual;
    function Fits(Card, Count, P, Target: Integer): Boolean; virtual;
    procedure Tidy; virtual;
    procedure DrawSide(P: Integer); virtual;
    function Choices: string; virtual;
    procedure Chosen(N: Integer); virtual;
    function Rules: string; virtual;
  end;

var Wanted: Longint;

{ The deals have the same numbers as everyone else's. }
procedure TFreeCell.Deal;
const Order: array[0..3] of Byte = (Clubs, Diamonds, Hearts, Spades);
var Pack: array[0..51] of Byte; I, J, Left: Integer; Seed: Longint;
begin
  if Wanted = 0 then Wanted := Random(32000) + 1;
  R.Number := Wanted; Wanted := 0; Seed := R.Number;
  for I := 0 to 51 do Pack[I] := Order[I mod 4] * 13 + I div 4 + 1;
  Left := 52;
  for I := 0 to 51 do begin
    Seed := (Seed * 214013 + 2531011) and $7FFFFFFF;
    J := (Seed shr 16) mod Left; Dec(Left);
    with R.Now[Columns + I mod 8] do begin Inc(N); C[N] := Pack[J] end;
    Pack[J] := Pack[Left]
  end
end;

function TFreeCell.Movable;
var K: Integer;
begin
  Movable := False;
  with R.Now[P] do begin
    if (I < 1) or (I > N) or (P < Sides) then Exit;
    for K := I to N - 1 do
      if (Red(C[K]) = Red(C[K + 1])) or (Rank(C[K]) <> Rank(C[K + 1]) + 1) then Exit
  end;
  Movable := True
end;

{ One at a time really, by way of what's free: so how many depends on that. }
function TFreeCell.Fits;
var On, K, Room: Integer;
begin
  Fits := False;
  with R.Now[Target] do begin
    if N > 0 then On := C[N];
    if Target < Sides then
      Fits := (Count = 1) and (Suit(Card) = Target) and (Rank(Card) = N + 1)
    else if Target < Columns then
      Fits := (Count = 1) and (N = 0)
    else begin
      Room := 1;
      for K := Sides to Sides + 3 do if R.Now[K].N = 0 then Inc(Room);
      for K := Columns to Columns + 7 do if (R.Now[K].N = 0) and (K <> Target) then Room := Room * 2;
      if Count <= Room then
        Fits := (N = 0) or (Red(Card) <> Red(On)) and (Rank(Card) = Rank(On) - 1)
    end
  end
end;

{ Those that nothing could need any more go home by themselves. }
procedure TFreeCell.Tidy;
var P, C, K: Integer; Any: Boolean;
begin
  repeat
    Any := False;
    for P := Sides to Columns + 7 do if R.Now[P].N > 0 then begin
      C := R.Now[P].C[R.Now[P].N]; K := Rank(C);
      if (K <= 2) or (R.Now[(Suit(C) + 1) mod 4].N >= K - 1) and (R.Now[(Suit(C) + 3) mod 4].N >= K - 1) then
        if Home(P) then begin Any := True; Show end
    end
  until not Any
end;

procedure TFreeCell.DrawSide;
begin
  with R.Now[P] do
    if N = 0 then DrawGap(4, 4 + (P - Sides) * 59, ShortHigh, -1)
    else DrawCard(4, 4 + (P - Sides) * 59, ShortHigh, ShortHigh, C[1])
end;

function TFreeCell.Choices;
begin Choices := 'Choose one by its number|' end;

procedure TFreeCell.Chosen;
var S: string; V: Longint; Bad: Integer;
begin
  S := Numbered(R.Number);
  if AskWords(Title, 'Which game, from 1 to 32000', S) then begin
    Val(S, V, Bad);
    if (Bad = 0) and (V >= 1) and (V <= 32000) then begin Wanted := V; NewGame; Exit end;
    Ask(Title, 'It should be a number from 1 to 32000.', 'OK', '')
  end;
  ShowAll
end;

function TFreeCell.Rules;
begin
  Rules := 'Build each suit up from the ace, at the right. In the columns, go down in turn: a red on a black. The four at the left hold a card each, and a gap takes anything. Tap a card, or drag it.'
end;

var Game: TFreeCell;
begin
  Wanted := 0;
  Game.Init('FreeCell', 'FREECELL.SAV', 8, 63, 57);
  Game.Play
end.
