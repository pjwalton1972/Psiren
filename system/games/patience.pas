program Patience;
{ The one that everybody knows. The cards and the table are in Cards.pas:
  this is only what's different about it. }
uses Psiren, Cards;

const Stock = Sides; Waste = Sides + 1;

type
  TPatience = object(TCardGame)
    procedure Deal; virtual;
    function Movable(P, I: Integer): Boolean; virtual;
    function Fits(Card, Count, P, Target: Integer): Boolean; virtual;
    procedure Tidy; virtual;
    function Tapped(P: Integer): Boolean; virtual;
    procedure DrawSide(P: Integer); virtual;
    function Choices: string; virtual;
    procedure Chosen(N: Integer); virtual;
    function Rules: string; virtual;
  end;

procedure TPatience.Deal;
var Pack: array[1..52] of Byte; I, J, K, T: Integer;
begin
  for I := 1 to 52 do Pack[I] := I;
  for I := 52 downto 2 do begin
    J := Random(I) + 1; T := Pack[I]; Pack[I] := Pack[J]; Pack[J] := T
  end;
  K := 0;
  for I := 0 to 6 do with R.Now[Columns + I] do begin
    N := I + 1; Down := I;
    for J := 1 to N do begin Inc(K); C[J] := Pack[K] end
  end;
  with R.Now[Stock] do begin
    N := 24; Down := 24;
    for J := 1 to 24 do C[J] := Pack[K + J]
  end
end;

{ Whatever's face up is in order already, so all of it can go. }
function TPatience.Movable;
begin
  if P >= Columns then Movable := (I > R.Now[P].Down) and (I <= R.Now[P].N)
  else Movable := (P <> Stock) and (I > 0) and (I = R.Now[P].N)
end;

function TPatience.Fits;
var On: Integer;
begin
  Fits := False;
  with R.Now[Target] do begin
    if N > 0 then On := C[N];
    if Target < Sides then
      Fits := (Count = 1) and (Suit(Card) = Target) and (Rank(Card) = N + 1)
    else if Target >= Columns then
      if N = 0 then Fits := Rank(Card) = 13
      else Fits := (N > Down) and (Red(Card) <> Red(On)) and (Rank(Card) = Rank(On) - 1)
  end
end;

procedure TPatience.Tidy;
var P: Integer; Hidden, Any: Boolean;
begin
  Hidden := R.Now[Stock].N + R.Now[Waste].N > 0;
  for P := Columns to Columns + 6 do with R.Now[P] do begin
    if (N > 0) and (N = Down) then Dec(Down);
    if Down > 0 then Hidden := True
  end;
  { With nothing hidden it's won, so it finishes by itself. }
  if not Hidden then repeat
    Any := False;
    for P := Columns to Columns + 6 do if Home(P) then begin Any := True; Show end
  until not Any
end;

{ Turning over some more. }
function TPatience.Tapped;
var K, C: Integer;
begin
  Tapped := P = Stock;
  if P <> Stock then Exit;
  if R.Now[Stock].N + R.Now[Waste].N = 0 then Exit;
  Remember;
  if R.Now[Stock].N = 0 then
    with R.Now[Waste] do begin
      for K := 1 to N do R.Now[Stock].C[K] := C[N + 1 - K];
      R.Now[Stock].N := N; R.Now[Stock].Down := N; N := 0
    end
  else for K := 1 to 1 + 2 * R.Extra do if R.Now[Stock].N > 0 then begin
    C := R.Now[Stock].C[R.Now[Stock].N];
    Dec(R.Now[Stock].N); Dec(R.Now[Stock].Down);
    Inc(R.Now[Waste].N); R.Now[Waste].C[R.Now[Waste].N] := C
  end;
  Inc(R.Moves); Show
end;

procedure TPatience.DrawSide;
var K, M, Y: Integer;
begin
  if P = Stock then begin
    if R.Now[P].N > 0 then DrawBack(4, 4, CardHigh, CardHigh)
    else begin
      DrawGap(4, 4, CardHigh, -1);
      if R.Now[Waste].N > 0 then DrawText(12, 28, 'Again', SmallText)
    end
  end else if P = Waste then with R.Now[P] do begin
    if R.Now[Stock].N = 0 then DrawSide(Stock);            { which says whether there are any }
    M := Min3(N); Y := 80;
    for K := N - M + 1 to N do if K > 0 then begin
      if K = N then begin DrawCard(4, Y, CardHigh, CardHigh, C[K]); Inc(Y, CardHigh) end
      else begin DrawCard(4, Y, CardHigh, 18, C[K]); Inc(Y, 18) end
    end;
    FillBox(4, Y, CardWide, ScreenHeight - Y, Clear)
  end
end;

function TPatience.Choices;
begin
  if R.Extra = 0 then Choices := 'Turn three at a time|' else Choices := 'Turn one at a time|'
end;

procedure TPatience.Chosen;
begin
  R.Extra := 1 - R.Extra; Changed := True
end;

function TPatience.Rules;
begin
  Rules := 'Build each suit up from the ace, at the right. In the columns, go down in turn: a red on a black. A gap takes a king. Tap a card and it goes where it can, or drag it.'
end;

var Game: TPatience;
begin
  Game.Init('Patience', 'PATIENCE.SAV', 7, 74, 63);
  Game.Play
end.
