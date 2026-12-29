// Made by makegames.py: change the files beside it instead.
const char CARDS_PAS[] = R"~(unit Cards;
{ A pack of cards, a table to put them on, and all that Patience and
  FreeCell have in common. Each game says what may be moved, and where. }
interface
uses Psiren;

const
  CardWide = 52; CardHigh = 70; ShortHigh = 56;  { those at the sides are short }
  Homes = 0; Sides = 4; Columns = 8;             { which piles are which }
  Spades = 0; Hearts = 1; Clubs = 2; Diamonds = 3;
  Most = 24; Kept = 400;

type
  TPile = record
    N, Down: Byte;                  { how many, and how many face down }
    C: array[1..Most] of Byte       { a card is 1 to 52 }
  end;
  TTable = array[0..15] of TPile;
  TRecord = record                  { what's kept on the card between games }
    Mark: Longint;
    Now, First: TTable;
    Moves, Number, Extra, Played, Won, Run, Best: Longint;
    Over: Boolean
  end;

  TCardGame = object
    R: TRecord;
    Title, FileName: string;
    ColumnCount, ColumnX, ColumnStep, Undos: Integer;
    Changed, Leaving: Boolean;
    constructor Init(ATitle, AFile: string; ACount, AX, AStep: Integer);
    { What a game has to say for itself. }
    procedure Deal; virtual;
    function Movable(P, I: Integer): Boolean; virtual;
    function Fits(Card, Count, P, Target: Integer): Boolean; virtual;
    procedure Tidy; virtual;
    function Tapped(P: Integer): Boolean; virtual;
    procedure DrawSide(P: Integer); virtual;
    function Choices: string; virtual;
    procedure Chosen(N: Integer); virtual;
    function Rules: string; virtual;
    { And what they all do. }
    procedure Place(P: Integer; var X, Y: Integer);
    function CardY(P, I: Integer): Integer;
    procedure DrawPile(P: Integer);
    procedure Show;
    procedure ShowAll;
    procedure Remember;
    procedure Shift(P, I, Target: Integer);
    function Attempt(P, I, Target: Integer): Boolean;
    function Automatic(P, I: Integer): Boolean;
    function Home(P: Integer): Boolean;
    procedure Undo;
    procedure Hint;
    procedure NewGame;
    procedure Again;
    procedure Score;
    procedure Finished;
    procedure Load;
    procedure Save;
    procedure Play;
  private
    HeldP, HeldI, FromX, FromY, OffX, OffY, BoxX, BoxY: Integer;
    Dragging: Boolean;
    function Hit(X, Y: Integer; var P, I: Integer): Boolean;
    procedure Outline(X, Y: Integer);
    procedure Press(X, Y: Integer);
    procedure Slide(X, Y: Integer);
    procedure LetGo(X, Y: Integer);
    procedure Button(K: Integer);
    procedure AfterMove;
    procedure Fall;
    procedure Options;
    procedure Key(K: Longint);
  end;

function Suit(Card: Integer): Integer;
function Rank(Card: Integer): Integer;
function Red(Card: Integer): Boolean;
function Numbered(N: Longint): string;
function Min3(N: Integer): Integer;
procedure DrawCard(X, Y, High, Seen, Card: Integer);
procedure DrawBack(X, Y, High, Seen: Integer);
procedure DrawGap(X, Y, High, ASuit: Integer);

implementation

type
  TSprite = record                  { a shape, as lines across it }
    N: Integer;
    X, Y, W, S: array[1..150] of Byte
  end;

const
  BigSuit = 0; SmallSuit = 4; Letters = 7; Crown = 10;  { which shapes are which }
  Names: array[0..3] of string[8] = ('New', 'Undo', 'Hint', 'Menu');
  StripX = 526; StripWide = 46;

var
  Shapes: array[0..23] of TSprite;
  Seen: TTable;
  Before: array[1..Kept] of TTable;
  Strip: string;

function Suit; begin Suit := (Card - 1) div 13 end;
function Rank; begin Rank := (Card - 1) mod 13 + 1 end;
function Red; begin Red := Odd((Card - 1) div 13) end;
function Numbered; var S: string; begin Str(N, S); Numbered := S end;

function Min3; begin if N > 3 then Min3 := 3 else if N < 1 then Min3 := 1 else Min3 := N end;

{ ---- the shapes }

procedure Run(var A: TSprite; X, Y, W, S: Integer);
begin
  Inc(A.N);
  A.X[A.N] := X; A.Y[A.N] := Y; A.W[A.N] := W; A.S[A.N] := S
end;

procedure Picture(var A: TSprite; P: string);
var I, X, Y, W: Integer; C: Char;
begin
  A.N := 0; X := 0; Y := 0; I := 1;
  while I <= Length(P) do begin
    C := P[I]; W := 1;
    if C = '/' then begin Inc(Y); X := 0; Inc(I) end
    else begin
      while (I + W <= Length(P)) and (P[I + W] = C) do Inc(W);
      if C = '#' then Run(A, X, Y, W, Solid) else if C = '+' then Run(A, X, Y, W, Dark);
      Inc(X, W); Inc(I, W)
    end
  end
end;

function Ball(X, Y, R4: Integer): Boolean;
begin Ball := X * X + Y * Y <= R4 end;

function Heart(X, Y: Integer): Boolean;
begin
  Heart := Ball(X * 2 + 11, Y * 2 + 11, 150) or Ball(X * 2 - 11, Y * 2 + 11, 150)
    or ((Y >= -4) and (Y <= 12) and (Abs(X) * 16 <= (12 - Y) * 11 + 8))
end;

function Inside(ASuit, X, Y: Integer): Boolean;
var Stem: Boolean;
begin
  Stem := (Y >= 4) and (Y <= 12) and (Abs(X) <= 1 + Ord(Y > 9) + 2 * Ord(Y > 11));
  case ASuit of
    Spades: Inside := Stem or Heart(X, -Y - 1) and (Y < 11);
    Hearts: Inside := Heart(X, Y);
    Clubs: Inside := Stem or Ball(X * 2, Y * 2 + 13, 140) or Ball(X * 2 + 12, Y * 2 - 4, 140) or Ball(X * 2 - 12, Y * 2 - 4, 140) or (Abs(X) + Abs(Y) < 4);
  else
    Inside := Abs(X) * 4 + Abs(Y) * 3 <= 37
  end
end;

procedure Make;
var I, X, Y, W, S, Last: Integer;
  function Shade: Integer;
  begin
    if not Inside(I, X, Y) then Shade := Clear
    else if not Odd(I) then Shade := Solid
    else if Inside(I, X - 1, Y) and Inside(I, X + 1, Y) and Inside(I, X, Y - 1) and Inside(I, X, Y + 1) then Shade := Light
    else Shade := Solid
  end;
begin
  for I := 0 to 3 do begin
    Shapes[I].N := 0;
    for Y := -12 to 12 do begin
      Last := Clear; W := 0;
      for X := -13 to 13 do begin
        if X = 13 then S := Clear else S := Shade;
        if S <> Last then begin
          if Last <> Clear then Run(Shapes[I], X - W + 12, Y + 12, W, Last);
          Last := S; W := 0
        end;
        Inc(W)
      end
    end
  end;
  Picture(Shapes[4], '....#..../...###.../..#####../.#######./#########/#########/.##.#.##./....#..../..#####..');
  Picture(Shapes[5], '.##...##./#..#.#..#/#...#...#/#.......#/#.......#/.#.....#./..#...#../...#.#.../....#....');
  Picture(Shapes[6], '...###.../..#####../..#####../.##.#.##./#########/#########/.##.#.##./....#..../..#####..');
  Picture(Shapes[7], '....#..../...#.#.../..#...#../.#.....#./#.......#/.#.....#./..#...#../...#.#.../....#....');
  Picture(Shapes[8], '...#.../..###../..#.#../.##.##./.#...#./##...##/#######/#.....#/#.....#');
  Picture(Shapes[9], '.#####./##...##/.....##/....##./...##../..##.../.##..../##...../#######');
  Picture(Shapes[10], '######./.....##/.....##/....##./..####./.....##/.....##/##...##/.#####.');
  Picture(Shapes[11], '....##./...###./..####./.##.##./##..##./#######/....##./....##./....##.');
  Picture(Shapes[12], '#######/##...../##...../######./.....##/.....##/.....##/##...##/.#####.');
  Picture(Shapes[13], '..####./.##..../##...../######./##...##/##...##/##...##/##...##/.#####.');
  Picture(Shapes[14], '#######/.....##/....##./....##./...##../...##../..##.../..##.../..##...');
  Picture(Shapes[15], '.#####./##...##/##...##/.#####./##...##/##...##/##...##/##...##/.#####.');
  Picture(Shapes[16], '.#####./##...##/##...##/##...##/.######/.....##/.....##/....##./.####..');
  Picture(Shapes[17], '.##..####./###.##..##/.##.##..##/.##.##..##/.##.##..##/.##.##..##/.##.##..##/.##.##..##/####.####.');
  Picture(Shapes[18], '...####/.....##/.....##/.....##/.....##/.....##/##...##/##...##/.#####.');
  Picture(Shapes[19], '.#####./##...##/##...##/##...##/##...##/##...##/##.#.##/##..##./.###.##');
  Picture(Shapes[20], '##...##/##..##./##.##../####.../###..../####.../##.##../##..##./##...##');
  { what a Jack, a Queen and a King wear }
  Picture(Shapes[21], '..............###/............##../..#########..../.###########.../#############../+++++++++++++');
  Picture(Shapes[22], '........#......../..#....###....#../.###...###...###./..#+..+###+..+#../..##++#####++##../...###########.../...+++++++++++...');
  Picture(Shapes[23], '#.......#.......#/##.....###.....##/###...##.##...###/####.##...##.####/#################/#################/+++++++++++++++++')
end;

{ ---- cards. Seen is how much of one isn't covered by the next. }

procedure Edge(X, Y, High, Seen, Inside: Integer);
var H: Integer;
begin
  H := Seen; if H > High then H := High;
  FillBox(X, Y, CardWide, 1, Solid);
  FillBox(X, Y + 1, 1, H - 1, Solid); FillBox(X + CardWide - 1, Y + 1, 1, H - 1, Solid);
  FillBox(X + 1, Y + 1, CardWide - 2, H - 1, Inside);
  if Seen >= High then FillBox(X, Y + High - 1, CardWide, 1, Solid)
end;

procedure DrawShape(N, X, Y, High: Integer);
var I: Integer;
begin
  for I := 1 to Shapes[N].N do
    if Shapes[N].Y[I] < High then FillBox(X + Shapes[N].X[I], Y + Shapes[N].Y[I], Shapes[N].W[I], 1, Shapes[N].S[I])
end;

procedure DrawCard;
var K, D, Q: Integer;
begin
  Edge(X, Y, High, Seen, Clear);
  K := Rank(Card); D := 0; if K = 10 then D := 3;
  DrawShape(Letters + K, X + 4, Y + 2, Seen - 2);
  DrawShape(SmallSuit + Suit(Card), X + 14 + D, Y + 2, Seen - 2);
  if Seen >= High then begin
    Q := Y + 16 + (High - ShortHigh) div 2;
    if K > 10 then begin
      DrawShape(Crown + K, X + 18, Q - 1, 99);
      DrawShape(BigSuit + Suit(Card), X + 14, Q + 9, 99)
    end else DrawShape(BigSuit + Suit(Card), X + 14, Q + 4, 99)
  end
end;

procedure DrawBack;
begin
  Edge(X, Y, High, Seen, Dark);
  if Seen > 10 then FrameBox(X + 4, Y + 4, CardWide - 8, High - 8, Light);
  if Seen > 30 then begin FrameBox(X + 8, Y + 8, CardWide - 16, High - 16, Light); DrawShape(BigSuit + Diamonds, X + 14, Y + High div 2 - 12, 99) end
end;

procedure DrawGap;
begin
  FillBox(X, Y, CardWide, High, Clear);
  FrameBox(X, Y, CardWide, High, Light); FrameBox(X + 1, Y + 1, CardWide - 2, High - 2, Light);
  if ASuit >= 0 then DrawShape(SmallSuit + ASuit, X + 22, Y + High div 2 - 4, 99)
end;

{ ---- the table }

constructor TCardGame.Init;
begin
  Title := ATitle; FileName := AFile; ColumnCount := ACount; ColumnX := AX; ColumnStep := AStep;
  Undos := 0; Changed := False; Leaving := False; Dragging := False; HeldP := -1;
  FillChar(R, SizeOf(R), 0);
  Randomize
end;

procedure TCardGame.Deal; begin end;
function TCardGame.Movable; begin Movable := False end;
function TCardGame.Fits; begin Fits := False end;
procedure TCardGame.Tidy; begin end;
function TCardGame.Tapped; begin Tapped := False end;
procedure TCardGame.DrawSide; begin end;
function TCardGame.Choices; begin Choices := '' end;
procedure TCardGame.Chosen; begin end;
function TCardGame.Rules; begin Rules := '' end;

procedure TCardGame.Place;
begin
  if P >= Columns then begin X := ColumnX + (P - Columns) * ColumnStep; Y := 4 end
  else if P >= Sides then begin X := 4; Y := 4 + (P - Sides) * 59 end
  else begin X := 584; Y := 4 + P * 59 end
end;

{ Columns close up as they get longer, so that they always fit. }
function TCardGame.CardY;
var D, U, Room: Integer;
begin
  with R.Now[P] do begin
    D := 8; if Down + N > 12 then D := 5;
    Room := 232 - CardHigh - Down * D;
    U := 18;
    if N - Down > 1 then if Room div (N - Down - 1) < U then U := Room div (N - Down - 1);
    if I <= Down then CardY := 4 + (I - 1) * D
    else CardY := 4 + Down * D + (I - Down - 1) * U
  end
end;

procedure TCardGame.DrawPile;
var X, Y, I, A, B: Integer;
begin
  Place(P, X, Y);
  with R.Now[P] do
    if P >= Columns then begin
      if P - Columns >= ColumnCount then Exit;
      if N = 0 then begin DrawGap(X, Y, CardHigh, -1); B := Y + CardHigh end;
      for I := 1 to N do begin
        A := CardY(P, I);
        if I < N then B := CardY(P, I + 1) - A else B := CardHigh;
        if I <= Down then DrawBack(X, A, CardHigh, B) else DrawCard(X, A, CardHigh, B, C[I]);
        B := A + B
      end;
      FillBox(X, B, CardWide, ScreenHeight - B, Clear)
    end
    else if P >= Sides then DrawSide(P)
    else if N = 0 then DrawGap(X, Y, ShortHigh, P)
    else DrawCard(X, Y, ShortHigh, ShortHigh, C[N])
end;

procedure TCardGame.Show;
var P, I: Integer; S: string; Same: Boolean;
begin
  for P := 0 to 15 do begin
    Same := (Seen[P].N = R.Now[P].N) and (Seen[P].Down = R.Now[P].Down);
    if Same then for I := 1 to Seen[P].N do if Seen[P].C[I] <> R.Now[P].C[I] then Same := False;
    if not Same then begin DrawPile(P); Seen[P] := R.Now[P] end
  end;
  S := Numbered(R.Moves);
  if S <> Strip then begin
    Strip := S;
    FillBox(StripX, 178, StripWide, 20, Clear);
    DrawText(StripX + (StripWide - TextWide(S, SmallText)) div 2, 178, S, SmallText)
  end
end;

procedure TCardGame.ShowAll;
var K: Integer; S: string;
begin
  FillBox(0, 0, ScreenWidth, ScreenHeight, Clear);
  for K := 0 to 3 do begin
    FrameBox(StripX, 4 + K * 38, StripWide, 32, Solid);
    DrawText(StripX + (StripWide - TextWide(Names[K], SmallText)) div 2, 10 + K * 38, Names[K], SmallText)
  end;
  S := 'moves';
  DrawText(StripX + (StripWide - TextWide(S, SmallText)) div 2, 194, S, SmallText);
  if R.Number > 0 then begin
    S := 'No. ' + Numbered(R.Number);
    if TextWide(S, SmallText) > StripWide + 6 then S := Numbered(R.Number);
    DrawText(StripX + (StripWide - TextWide(S, SmallText)) div 2, 216, S, SmallText)
  end;
  Strip := '';
  for K := 0 to 15 do Seen[K].N := 99;
  Show
end;

{ ---- moves }

procedure TCardGame.Remember;
begin
  if Undos = Kept then begin Move(Before[2], Before[1], SizeOf(TTable) * (Kept - 1)); Dec(Undos) end;
  Inc(Undos); Before[Undos] := R.Now;
  Changed := True
end;

procedure TCardGame.Shift;
var K, M: Integer;
begin
  M := R.Now[P].N;
  for K := I to M do begin Inc(R.Now[Target].N); R.Now[Target].C[R.Now[Target].N] := R.Now[P].C[K] end;
  R.Now[P].N := I - 1
end;

procedure TCardGame.AfterMove;
begin
  Inc(R.Moves);
  Tidy; Show;
  if R.Now[0].N + R.Now[1].N + R.Now[2].N + R.Now[3].N = 52 then Finished
end;

function TCardGame.Attempt;
begin
  Attempt := False;
  if P = Target then Exit;
  if not Movable(P, I) then Exit;
  if not Fits(R.Now[P].C[I], R.Now[P].N - I + 1, P, Target) then Exit;
  Remember; Shift(P, I, Target); AfterMove;
  Attempt := True
end;

function TCardGame.Home;
var C: Integer;
begin
  Home := False;
  if (R.Now[P].N > 0) and (R.Now[P].N > R.Now[P].Down) then begin
    C := R.Now[P].C[R.Now[P].N];
    if Fits(C, 1, P, Homes + Suit(C)) then begin Shift(P, R.Now[P].N, Homes + Suit(C)); Home := True end
  end
end;

{ A tap: the best place for it. }
function TCardGame.Automatic;
var T, C: Integer;
begin
  Automatic := True;
  if Movable(P, I) then begin
    C := R.Now[P].C[I];
    if (I = R.Now[P].N) and (P >= Sides) then if Attempt(P, I, Homes + Suit(C)) then Exit;
    for T := Columns to Columns + ColumnCount - 1 do if R.Now[T].N > 0 then if Attempt(P, I, T) then Exit;
    if (P < Columns) or (I > 1) then
      for T := Columns to Columns + ColumnCount - 1 do if R.Now[T].N = 0 then if Attempt(P, I, T) then Exit;
    if P >= Columns then for T := Sides to Columns - 1 do if Attempt(P, I, T) then Exit
  end;
  Automatic := False
end;

procedure TCardGame.Undo;
begin
  if Undos = 0 then Exit;
  R.Now := Before[Undos]; Dec(Undos); Inc(R.Moves); Changed := True;
  Show
end;

procedure Blink(X, Y, W, H: Integer);
var Till: Longint; E: Event; K: Integer;
begin
  for K := 1 to 2 do begin
    InvertBox(X, Y, W, H);
    for Till := 1 to 60 do InvertBox(X, Y, W, H);
    InvertBox(X, Y, W, H)
  end
end;

{ Something that's worth doing, if there is anything. }
procedure TCardGame.Hint;
var P, I, T, K, X, Y, X2, Y2, C: Integer;
  procedure Point;
  var Y1, H: Integer;
  begin
    Place(P, X, Y); Y1 := Y; H := ShortHigh;
    if P >= Columns then begin Y1 := CardY(P, I); H := CardY(P, R.Now[P].N) + CardHigh - Y1 end
    else if P = Sides + 1 then if ColumnCount = 7 then Y1 := 80 + 18 * (Min3(R.Now[P].N) - 1);
    Place(T, X2, Y2); K := ShortHigh;
    if T >= Columns then begin K := CardHigh; if R.Now[T].N > 0 then Y2 := CardY(T, R.Now[T].N) end;
    Blink(X, Y1, CardWide, H); Blink(X2, Y2, CardWide, K)
  end;
begin
  for P := Sides to Columns + ColumnCount - 1 do begin          { home }
    I := R.Now[P].N;
    if I > 0 then if Movable(P, I) then begin
      T := Homes + Suit(R.Now[P].C[I]);
      if Fits(R.Now[P].C[I], 1, P, T) then begin Point; Exit end
    end
  end;
  for K := 1 to 2 do for P := Sides to Columns + ColumnCount - 1 do if R.Now[P].N > 0 then begin
    I := R.Now[P].N;
    if P >= Columns then while (I > 1) and Movable(P, I - 1) do Dec(I);
    if Movable(P, I) then begin
      C := R.Now[P].C[I];
      { On to another, or into a gap if that uncovers something. }
      for T := Columns to Columns + ColumnCount - 1 do
        if (T <> P) and ((R.Now[T].N > 0) = (K = 1)) and ((K = 1) or (P < Columns) or (I > 1)) then
          if Fits(C, R.Now[P].N - I + 1, P, T) then begin Point; Exit end
    end
  end;
  if ColumnCount = 7 then begin
    if R.Now[Sides].N + R.Now[Sides + 1].N > 0 then begin Blink(4, 4, CardWide, CardHigh); Exit end
  end else for P := Columns to Columns + ColumnCount - 1 do begin
    I := R.Now[P].N;
    for T := Sides to Sides + 3 do if I > 0 then if Fits(R.Now[P].C[I], 1, P, T) then begin Point; Exit end
  end;
  Ask('There''s nothing left to do', 'Undo goes back as far as you like, or start another.', 'OK', '');
end;

{ ---- games }

procedure TCardGame.NewGame;
begin
  if (R.Moves > 0) and not R.Over then R.Run := 0;
  FillChar(R.Now, SizeOf(TTable), 0);
  Deal;
  R.First := R.Now; R.Moves := 0; R.Over := False; Undos := 0; Changed := True;
  Inc(R.Played);
  ShowAll
end;

procedure TCardGame.Again;
begin
  Remember; R.Now := R.First; R.Moves := 0;
  if R.Over then begin R.Over := False; Inc(R.Played) end;
  ShowAll
end;

procedure TCardGame.Score;
var S: string;
begin
  S := 'You''ve won ' + Numbered(R.Won) + ' of ' + Numbered(R.Played) + '.';
  if R.Run > 1 then S := S + ' That''s ' + Numbered(R.Run) + ' in a row.';
  if R.Best > 0 then S := S + ' The fewest moves was ' + Numbered(R.Best) + '.';
  Ask(Title, S, 'OK', '')
end;

procedure TCardGame.Finished;
begin
  if R.Over then Exit;
  R.Over := True; Inc(R.Won); Inc(R.Run); Changed := True; Undos := 0;
  if (R.Best = 0) or (R.Moves < R.Best) then R.Best := R.Moves;
  Save; Fall;
  if Ask('That''s all of them!', 'It took ' + Numbered(R.Moves) + ' moves.', 'Another', 'Not now') = 1 then NewGame
  else ShowAll
end;

{ They've earned it. Any key or a tap stops it. }
procedure TCardGame.Fall;
var K, S, X, Y, VX, VY: Integer; E: Event;
begin
  for K := 13 downto 1 do for S := 0 to 3 do begin
    X := 584; Y := 4 + S * 59;
    VX := -(3 + Random(7)); VY := -Random(6);
    repeat
      DrawCard(X, Y, ShortHigh, ShortHigh, S * 13 + K);
      Inc(X, VX); Inc(Y, VY); Inc(VY);
      if Y > ScreenHeight - ShortHigh then begin Y := ScreenHeight - ShortHigh; VY := -(VY * 4 div 5) end;
      if Y < 0 then Y := 0;
      while GetEvent(E) do if (E.Kind = PenDown) or (E.Kind = KeyEvent) then Exit
    until X < 0
  end
end;

procedure TCardGame.Load;
var F: file of TRecord;
begin
  Assign(F, FileName);
  {$I-} Reset(F);
  if IOResult = 0 then begin
    Read(F, R);
    if (IOResult <> 0) or (R.Mark <> 20261229) then FillChar(R, SizeOf(R), 0);
    Close(F); if IOResult = 0 then
  end;
  {$I+}
  if R.Mark = 0 then begin R.Mark := 20261229; R.Extra := 0; NewGame end else ShowAll
end;

procedure TCardGame.Save;
var F: file of TRecord;
begin
  if not Changed then Exit;
  Changed := False;
  Assign(F, FileName);
  {$I-} Rewrite(F);
  if IOResult = 0 then begin Write(F, R); if IOResult = 0 then; Close(F); if IOResult = 0 then end
  {$I+}
end;

{ ---- the pen }

function TCardGame.Hit;
var A, B, K, H: Integer;
begin
  Hit := True;
  for P := 0 to Columns + ColumnCount - 1 do begin
    Place(P, A, B); I := R.Now[P].N;
    if (X >= A) and (X < A + CardWide) then
      if P >= Columns then begin
        if I = 0 then begin if Y < B + CardHigh then Exit end
        else if Y < CardY(P, I) + CardHigh then begin
          while (I > 1) and (Y < CardY(P, I)) do Dec(I);
          Exit
        end
      end else begin
        H := ShortHigh;
        if ColumnCount = 7 then
          if P = Sides then H := CardHigh
          else if P = Sides + 1 then begin B := 80; H := CardHigh + 18 * (Min3(I) - 1) end;
        if (Y >= B) and (Y < B + H) then Exit
      end
  end;
  Hit := False; P := -1
end;

procedure TCardGame.Outline;
var A, B, H: Integer;
begin
  A := X; B := Y;
  if A < 0 then A := 0; if A > ScreenWidth - CardWide then A := ScreenWidth - CardWide;
  if B < 0 then B := 0; if B > ScreenHeight - 50 then B := ScreenHeight - 50;
  H := CardHigh; if B + H > ScreenHeight then H := ScreenHeight - B;
  InvertBox(A, B, CardWide, 3); InvertBox(A, B + H - 3, CardWide, 3);
  InvertBox(A, B + 3, 3, H - 6); InvertBox(A + CardWide - 3, B + 3, 3, H - 6)
end;

procedure TCardGame.Button;
begin
  InvertBox(StripX, 4 + K * 38, StripWide, 32);
  case K of
    0: if (R.Moves = 0) or R.Over then NewGame else if Ask('Start another?', 'This one goes.', 'Yes', 'No') = 1 then NewGame;
    1: Undo;
    2: Hint;
    3: begin InvertBox(StripX, 4 + K * 38, StripWide, 32); Options; Exit end
  end;
  InvertBox(StripX, 4 + K * 38, StripWide, 32);
  if K = 0 then ShowAll
end;

procedure TCardGame.Press;
var A, B: Integer;
begin
  HeldP := -1; Dragging := False;
  if (X >= StripX) and (X < StripX + StripWide) and (Y < 4 + 4 * 38) then begin Button((Y - 4) div 38); Exit end;
  if not Hit(X, Y, HeldP, HeldI) then begin HeldP := -1; Exit end;
  if Tapped(HeldP) then begin HeldP := -1; Exit end;
  if (HeldP < Columns) and (HeldI > 0) then HeldI := R.Now[HeldP].N;
  if HeldI = 0 then HeldP := -1
  else if not Movable(HeldP, HeldI) then HeldP := -1
  else begin
    FromX := X; FromY := Y; Place(HeldP, A, B);
    if HeldP >= Columns then B := CardY(HeldP, HeldI)
    else if (HeldP = Sides + 1) and (ColumnCount = 7) then B := 80 + 18 * (Min3(HeldI) - 1);
    OffX := X - A; OffY := Y - B
  end
end;

procedure TCardGame.Slide;
begin
  if HeldP < 0 then Exit;
  if Dragging then Outline(BoxX, BoxY)
  else if Abs(X - FromX) + Abs(Y - FromY) < 8 then Exit;
  Dragging := True; BoxX := X - OffX; BoxY := Y - OffY;
  Outline(BoxX, BoxY)
end;

procedure TCardGame.LetGo;
var T, A, B, Best, Far, D: Integer;
begin
  if HeldP < 0 then Exit;
  if not Dragging then begin
    if not Automatic(HeldP, HeldI) then begin
      Place(HeldP, A, B); if HeldP >= Columns then B := CardY(HeldP, HeldI)
      else if (HeldP = Sides + 1) and (ColumnCount = 7) then B := 80 + 18 * (Min3(HeldI) - 1);
      Blink(A, B, CardWide, 14)
    end
  end else begin
    Outline(BoxX, BoxY); Dragging := False;
    { The nearest place that will have it. }
    Best := -1; Far := 45;
    for T := 0 to Columns + ColumnCount - 1 do if T <> HeldP then begin
      Place(T, A, B);
      if T >= Columns then D := Abs(BoxX - A)
      else D := Abs(BoxX - A) + Abs(BoxY - B) div 3;
      if D < Far then if Fits(R.Now[HeldP].C[HeldI], R.Now[HeldP].N - HeldI + 1, HeldP, T) then begin Best := T; Far := D end
    end;
    { Any of the home piles will do for it. }
    if (Best < 0) and (BoxX > 540) and (HeldI = R.Now[HeldP].N) then Best := Homes + Suit(R.Now[HeldP].C[HeldI]);
    if Best >= 0 then if Attempt(HeldP, HeldI, Best) then
  end;
  HeldP := -1
end;

procedure TCardGame.Options;
var N: Integer;
begin
  N := Menu('Start another|Start this one again|How I''m doing|How to play|' + Choices + 'Leave');
  case N of
    1: Button(0);
    2: Again;
    3: Score;
    4: Ask(Title, Rules, 'OK', '');
    5: if Choices = '' then Leaving := True else Chosen(1);
    6: Leaving := True
  end;
end;

{ With no pen: a number taps the bottom of a column, and letters press buttons. }
procedure TCardGame.Key;
var P, I: Integer;
begin
  if K = KeyMenu then Options
  else if K = KeyEsc then Leaving := True
  else if (K = KeyBack) or (K = Ord('u')) or (K = Ord('U')) then Undo
  else if (K = Ord('n')) or (K = Ord('N')) then Button(0)
  else if (K = Ord('h')) or (K = Ord('H')) or (K = Ord('?')) then Hint
  else if (K = 32) or (K = KeyEnter) then begin if Tapped(Sides) then end
  else if (K = Ord('0')) or (K = Ord('w')) then begin
    I := R.Now[Sides + 1].N; if I > 0 then if Automatic(Sides + 1, I) then
  end
  else if (K > Ord('0')) and (K <= Ord('0') + ColumnCount) then begin
    P := Columns + K - Ord('1'); I := R.Now[P].N;
    if I > 0 then begin
      while (I > 1) and Movable(P, I - 1) do Dec(I);
      while I <= R.Now[P].N do if Automatic(P, I) then Exit else Inc(I)
    end
  end
end;

procedure TCardGame.Play;
var E: Event;
begin
  Load;
  repeat
    WaitEvent(E);                   { the Psion sleeps until something happens }
    case E.Kind of
      PenDown: Press(E.X, E.Y);
      PenMove: Slide(E.X, E.Y);
      PenUp: LetGo(E.X, E.Y);
      KeyEvent: Key(E.Key);
      SecondEvent: Save
    end
  until Leaving;
  Save
end;

begin
  Make
end.
)~";
const char PATIENCE_PAS[] = R"~(program Patience;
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
)~";
const char PATIENCE_ICN[] = R"~(........................
.#############..........
.#...........#..........
.#.+++++++++.#..........
.#.+++++++++.#..........
.#.++++++##############.
.#.++++++#............#.
.#.++++++#............#.
.#.++++++#............#.
.#.++++++#............#.
.#.++++++#......#.....#.
.#.++++++#.....###....#.
.#.++++++#....#####...#.
.#.++++++#...#######..#.
.#.++++++#..#########.#.
.#.++++++#..#########.#.
.#.......#...##.#.##..#.
.#########......#.....#.
.........#....#####...#.
.........#............#.
.........#............#.
.........#............#.
.........##############.
........................
)~";
const char FREECELL_PAS[] = R"~(program FreeCell;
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
)~";
const char FREECELL_ICN[] = R"~(........................
.##########..----------.
.#...##...#..-........-.
.#..####..#..-........-.
.#.######.#..-........-.
.##########..-........-.
.##########..-........-.
.###.##.###..-........-.
.#...##...#..-........-.
.#..####..#..-........-.
.##########..----------.
........................
........................
.----------..##########.
.-........-..#.##..##.#.
.-........-..##..##..##.
.-........-..##......##.
.-........-..##......##.
.-........-..#.#....#.#.
.-........-..#..#..#..#.
.-........-..#...##...#.
.-........-..#........#.
.----------..##########.
........................
)~";
const char MINES_OPL[] = R"~(REM Minesweeper. Tap to open, and hold the pen down a moment to put a flag there.
INCLUDE "Const.oph"
CONST KFlag% = 10
CONST KCover% = 11
CONST KBang% = 12
CONST KWrong% = 13

PROC Mines:
  GLOBAL m%(600), open%(600), q%(600)
  GLOBAL w%, h%, z%, mines%, left%, covered%, over%, began&, flags%, tiles%, cx%, cy%, keys%
  GLOBAL gone%, near%(8), level%, best&(3)
  Remembered:
  RANDOMIZE Now&:
  gFONT KFontArialNormal13&
  NewGame:
  Play:
  Remember:
ENDP

REM ---- a game

PROC NewGame:
  LOCAL i%, y%, x%
  IF tiles% : gCLOSE tiles% : tiles% = 0 : ENDIF
  IF level% = 1 : w% = 14 : h% = 9 : z% = 26 : mines% = 15
  ELSEIF level% = 2 : w% = 25 : h% = 12 : z% = 20 : mines% = 50
  ELSE w% = 32 : h% = 15 : z% = 16 : mines% = 90
  ENDIF
  near%(1) = -w% - 3 : near%(2) = -w% - 2 : near%(3) = -w% - 1 : near%(4) = -1
  near%(5) = 1 : near%(6) = w% + 1 : near%(7) = w% + 2 : near%(8) = w% + 3
  i% = 1
  WHILE i% <= (w% + 2) * (h% + 2) : m%(i%) = 0 : open%(i%) = 1 : i% = i% + 1 : ENDWH
  y% = 1
  WHILE y% <= h%
    x% = 1
    WHILE x% <= w% : open%(At%:(x%, y%)) = 0 : x% = x% + 1 : ENDWH
    y% = y% + 1
  ENDWH
  left% = mines% : covered% = w% * h% : over% = 0 : began& = 0 : cx% = (w% + 1) / 2 : cy% = (h% + 1) / 2
  Tiles:
  gUPDATE OFF : gCLS
  y% = 0
  WHILE y% < h%
    x% = 0
    WHILE x% < w% : gAT x% * z%, y% * z% : gCOPY tiles%, KCover% * z%, 0, z%, z%, 3 : x% = x% + 1 : ENDWH
    y% = y% + 1
  ENDWH
  Side:
  gUPDATE ON
ENDP

PROC At%:(x%, y%)
  RETURN y% * (w% + 2) + x% + 1
ENDP

REM The mines go down after the first tap, so that's always safe, and so is what's round it.
PROC Lay:(first%)
  LOCAL n%, a%, i%, ok%
  WHILE n% < mines%
    a% = At%:(INT(RND * w%) + 1, INT(RND * h%) + 1)
    ok% = m%(a%) <> 9 AND a% <> first%
    i% = 1
    WHILE ok% AND i% <= 8 : IF a% = first% + near%(i%) : ok% = 0 : ENDIF : i% = i% + 1 : ENDWH
    IF ok%
      m%(a%) = 9 : n% = n% + 1 : i% = 1
      WHILE i% <= 8
        IF m%(a% + near%(i%)) <> 9 : m%(a% + near%(i%)) = m%(a% + near%(i%)) + 1 : ENDIF
        i% = i% + 1
      ENDWH
    ENDIF
  ENDWH
  began& = Now&:
ENDP

PROC Now&:
  RETURN DATETOSECS(YEAR, MONTH, DAY, HOUR, MINUTE, SECOND)
ENDP

REM Opens one, and all those beside it if none of them can be a mine, and so on.
PROC Dig:(a%)
  LOCAL n%, b%, i%, c%
  IF open%(a%) : RETURN : ENDIF
  IF began& = 0 : Lay:(a%) : ENDIF
  IF m%(a%) = 9 : Lost:(a%) : RETURN : ENDIF
  n% = 1 : q%(1) = a% : open%(a%) = 1
  WHILE n%
    b% = q%(n%) : n% = n% - 1 : covered% = covered% - 1
    Tile:(b%, m%(b%))
    IF m%(b%) = 0
      i% = 1
      WHILE i% <= 8
        c% = b% + near%(i%)
        IF open%(c%) = 0 : open%(c%) = 1 : n% = n% + 1 : q%(n%) = c% : ENDIF
        i% = i% + 1
      ENDWH
    ENDIF
  ENDWH
  IF covered% = mines% AND over% = 0 : Won: : ENDIF
ENDP

REM A tap on a number that has all its flags opens the rest round it.
PROC Round:(a%)
  LOCAL i%, n%
  i% = 1
  WHILE i% <= 8 : IF open%(a% + near%(i%)) = 2 : n% = n% + 1 : ENDIF : i% = i% + 1 : ENDWH
  IF n% <> m%(a%) OR n% = 0 : RETURN : ENDIF
  i% = 1
  WHILE i% <= 8 AND over% = 0 : Dig:(a% + near%(i%)) : i% = i% + 1 : ENDWH
ENDP

PROC Flag:(a%)
  IF open%(a%) = 0 : open%(a%) = 2 : left% = left% - 1 : Tile:(a%, KFlag%)
  ELSEIF open%(a%) = 2 : open%(a%) = 0 : left% = left% + 1 : Tile:(a%, KCover%)
  ENDIF
  Count:
ENDP

PROC Choose:(x%, y%, flag%)
  LOCAL a%
  IF over% : NewGame: : RETURN : ENDIF
  IF x% < 1 OR y% < 1 OR x% > w% OR y% > h% : RETURN : ENDIF
  a% = At%:(x%, y%)
  gUPDATE OFF
  IF open%(a%) = 1 : Round:(a%)
  ELSEIF flag% : Flag:(a%)
  ELSE Dig:(a%)
  ENDIF
  gUPDATE ON
ENDP

PROC Lost:(a%)
  LOCAL x%, y%, b%
  over% = 1 : y% = 1
  WHILE y% <= h%
    x% = 1
    WHILE x% <= w%
      b% = At%:(x%, y%)
      IF m%(b%) = 9 AND open%(b%) <> 2 : Tile:(b%, 9) : ENDIF
      IF m%(b%) <> 9 AND open%(b%) = 2 : Tile:(b%, KWrong%) : ENDIF
      x% = x% + 1
    ENDWH
    y% = y% + 1
  ENDWH
  Tile:(a%, KBang%)
  Say:("Bang!", "Tap for", "another")
ENDP

PROC Won:
  LOCAL t&, x%, y%, b%
  t& = MAX(Now&: - began&, 1) : over% = 2 : left% = 0 : y% = 1
  WHILE y% <= h%
    x% = 1
    WHILE x% <= w%
      b% = At%:(x%, y%)
      IF m%(b%) = 9 : Tile:(b%, KFlag%) : ENDIF
      x% = x% + 1
    ENDWH
    y% = y% + 1
  ENDWH
  Count:
  IF best&(level%) = 0 OR t& < best&(level%)
    best&(level%) = t& : Remember: : Say:("All clear!", Took$:(t&), "Your best")
  ELSE
    Say:("All clear!", Took$:(t&), "Best " + Took$:(best&(level%)))
  ENDIF
ENDP

PROC Took$:(t&)
  RETURN GEN$(t& / 60, 5) + ":" + RIGHT$("0" + GEN$(t& - t& / 60 * 60, 2), 2)
ENDP

REM ---- how it looks. Everything that a square can be is drawn once, in a bitmap.

PROC Tiles:
  LOCAL i%, x%, c%, n%, y%, f&
  tiles% = gCREATEBIT(z% * 14, z%, 1)
  f& = KFontArialBold13&
  IF z% = 26 : f& = KFontArialNormal22& : ELSEIF z% = 20 : f& = KFontArialNormal15& : ENDIF
  gFONT f& : gSTYLE 1
  i% = 0 : c% = z% / 2
  WHILE i% < 14
    x% = i% * z%
    IF i% = KFlag% OR i% = KCover% OR i% = KWrong%
      gCOLOR 170, 170, 170 : gAT x%, 0 : gFILL z%, z%, 0
      gCOLOR 255, 255, 255 : gAT x%, 0 : gFILL z% - 1, 2, 0 : gAT x%, 0 : gFILL 2, z% - 1, 0
      gCOLOR 85, 85, 85 : gAT x%, z% - 2 : gFILL z%, 2, 0 : gAT x% + z% - 2, 0 : gFILL 2, z%, 0
    ELSE
      gCOLOR 170, 170, 170 : gAT x%, z% - 1 : gFILL z%, 1, 0 : gAT x% + z% - 1, 0 : gFILL 1, z%, 0
      IF i% = KBang% : gCOLOR 85, 85, 85 : gAT x%, 0 : gFILL z% - 1, z% - 1, 0 : ENDIF
    ENDIF
    gCOLOR 0, 0, 0
    IF i% > 0 AND i% < 9
      gAT x%, z% / 2 + gTEXTUP%: / 2 : gPRINTB CHR$(48 + i%), z% - 1, 3
    ELSEIF i% = 9 OR i% = KBang%
      gAT x% + c% - 1, c% - 1 : gCIRCLE z% / 4, 1
      gAT x% + c% - 1, 2 : gLINEBY 0, z% - 5 : gAT x% + 2, c% - 1 : gLINEBY z% - 5, 0
    ELSEIF i% = KFlag% OR i% = KWrong%
      n% = z% / 5 : y% = -n%
      gAT x% + c% - n%, 3 : gFILL 2, z% - 8, 0
      gAT x% + c% - n% - 2, z% - 5 : gFILL n% * 2 + 2, 1, 0
      WHILE y% <= n%
        gAT x% + c% - n% + 2, 3 + n% + y% : gFILL (n% + 1 - ABS(y%)) * 2, 1, 0
        y% = y% + 1
      ENDWH
      IF i% = KWrong% : gAT x% + 3, 3 : gLINEBY z% - 7, z% - 7 : gAT x% + z% - 5, 3 : gLINEBY 7 - z%, z% - 7 : ENDIF
    ENDIF
    i% = i% + 1
  ENDWH
  gUSE 1 : gSTYLE 0
ENDP

PROC gTEXTUP%:
  LOCAL i&(48)
  gINFO32 i&()
  RETURN i&(5) - i&(3) / 6
ENDP

PROC Tile:(a%, what%)
  LOCAL y%
  y% = (a% - 1) / (w% + 2)
  gAT (a% - 2 - y% * (w% + 2)) * z%, (y% - 1) * z%
  gCOPY tiles%, what% * z%, 0, z%, z%, 3
ENDP

PROC Side:
  LOCAL i%
  i% = 1
  WHILE i% <= 4
    Press:(i%, i% = 2 AND flags%)
    i% = i% + 1
  ENDWH
  Count:
ENDP

PROC Press:(i%, down%)
  LOCAL t$(8)
  IF i% = 1 : t$ = "New" : ELSEIF i% = 2 : t$ = "Flags" : ELSEIF i% = 3 : t$ = "Menu" : ELSE t$ = "Leave" : ENDIF
  gFONT KFontArialNormal15&
  gAT 530, i% * 34 - 30 : gBUTTON t$, 2, 100, 30, down%
ENDP

PROC Count:
  gFONT KFontArialNormal15& : gAT 520, 160 : gPRINTB GEN$(left%, 4) + " to find", 120, 3
ENDP

PROC Say:(a$, b$, c$)
  gFONT KFontArialBold13& : gAT 520, 186 : gPRINTB a$, 120, 3
  gFONT KFontArialNormal13& : gAT 520, 206 : gPRINTB b$, 120, 3 : gAT 520, 224 : gPRINTB c$, 120, 3
ENDP

REM ---- the pen and the keys

PROC Play:
  LOCAL ev&(16), x%, y%, t&, down%, b%
  WHILE gone% = 0
    GETEVENT32 ev&()
    IF ev&(1) = KEvPtr& AND ev&(3) = 1
      IF ev&(4) = KEvPtrPenDown&
        x% = ev&(6) : y% = ev&(7) : t& = ev&(2) : down% = 1
        IF keys% : Cursor: : keys% = 0 : ENDIF
        IF x% >= 520
          down% = 0 : b% = (y% + 30) / 34
          IF b% >= 1 AND b% <= 4 AND x% >= 530 AND x% < 630 : Button:(b%) : ELSEIF over% : NewGame: : ENDIF
        ENDIF
      ELSEIF ev&(4) = KEvPtrPenUp& AND down%
        down% = 0
        IF ABS(ev&(6) - x%) + ABS(ev&(7) - y%) < 16
          Choose:(x% / z% + 1, y% / z% + 1, flags% OR ev&(2) - t& > 350000 OR (ev&(5) AND 6) <> 0)
        ENDIF
      ENDIF
    ELSEIF ev&(1) = KEvCommand&
      IF LEFT$(GETCMD$, 1) = "X" : gone% = 1 : ENDIF
    ELSEIF (ev&(1) AND KEvNotKeyMask&) = 0
      Key:(ev&(1))
    ENDIF
  ENDWH
ENDP

PROC Button:(b%)
  IF b% = 1 : Press:(1, 1) : NewGame:
  ELSEIF b% = 2 : flags% = 1 - flags% : Press:(2, flags%)
  ELSEIF b% = 3 : Options:
  ELSE gone% = 1
  ENDIF
ENDP

REM A square to move about, for when there's no pen.
PROC Cursor:
  gAT cx% * z% - z% + 1, cy% * z% - z% + 1 : gINVERT z% - 3, z% - 3
ENDP

PROC Key:(k&)
  LOCAL was%, k$(1)
  IF k& = KKeyMenu32% OR k& = KKeySidebarMenu32% : Options: : RETURN : ENDIF
  IF k& = KKeyEsc% : gone% = 1 : RETURN : ENDIF
  was% = keys%
  IF keys% : Cursor: : keys% = 0 : ENDIF
  IF k& = KKeyLeftArrow32% : cx% = MAX(cx% - was%, 1) : keys% = 1
  ELSEIF k& = KKeyRightArrow32% : cx% = MIN(cx% + was%, w%) : keys% = 1
  ELSEIF k& = KKeyUpArrow32% : cy% = MAX(cy% - was%, 1) : keys% = 1
  ELSEIF k& = KKeyDownArrow32% : cy% = MIN(cy% + was%, h%) : keys% = 1
  ELSEIF k& = 32 OR k& = 13 : Choose:(cx%, cy%, 0) : keys% = 1
  ELSEIF k& > 0 AND k& < 27 : Pick:(k& + 96)
  ELSEIF k& > 0 AND k& < 256
    k$ = LOWER$(CHR$(k&))
    IF k$ = "f" : IF over% = 0 : Choose:(cx%, cy%, 1) : ENDIF : keys% = 1 : ENDIF
    IF k$ = "n" : NewGame: : ENDIF
  ENDIF
  IF keys% : Cursor: : ENDIF
ENDP

PROC Options:
  mINIT
  mCARD "Game", "New", %n, "Best times", -%b, "Leave", %e
  mCARD "Size", "Small", %1, "Middling", %2, "Large", %3
  mCARD "Help", "How to play", %h
  Pick:(MENU)
ENDP

PROC Pick:(k%)
  IF k% = %n : NewGame:
  ELSEIF k% = %e : gone% = 1
  ELSEIF k% >= %1 AND k% <= %3 : level% = k% - 48 : NewGame:
  ELSEIF k% = %b
    dINIT "Best times"
    dTEXT "Small", Best$:(1) : dTEXT "Middling", Best$:(2) : dTEXT "Large", Best$:(3)
    dBUTTONS "OK", 13 : DIALOG
  ELSEIF k% = %h
    dINIT "How to play"
    dTEXT "", "Open every square that hasn't a mine. A number is how many are round it."
    dTEXT "", "Tap to open one. Hold the pen on it, or press Flags first, for a flag."
    dTEXT "", "Tap a number that has all its flags, and the rest round it open."
    dTEXT "", "Keys: the arrows, Space to open, F for a flag, and N for another."
    dBUTTONS "OK", 13 : DIALOG
  ENDIF
ENDP

PROC Best$:(i%)
  IF best&(i%) = 0 : RETURN "None yet" : ENDIF
  RETURN Took$:(best&(i%))
ENDP

REM ---- what's kept: which size, and the best times

PROC Remembered:
  level% = 2
  IF EXIST("Mines.dat")
    TRAP OPEN "Mines.dat", A, l%, a&, b&, c&
    IF ERR = 0 : level% = MAX(1, MIN(3, A.l%)) : best&(1) = A.a& : best&(2) = A.b& : best&(3) = A.c& : CLOSE : ENDIF
  ENDIF
ENDP

PROC Remember:
  TRAP DELETE "Mines.dat"
  TRAP CREATE "Mines.dat", A, l%, a&, b&, c&
  IF ERR : RETURN : ENDIF
  A.l% = level% : A.a& = best&(1) : A.b& = best&(2) : A.c& = best&(3) : APPEND : CLOSE
ENDP
)~";
const char MINES_ICN[] = R"~(........................
...........##...........
...........##...........
...........##...........
....#......##......#....
.....#....####....#.....
......#.########.#......
.......##########.......
......##...#######......
......##...#######......
.....###...########.....
.######################.
.######################.
.....##############.....
......############......
......############......
.......##########.......
......#.########.#......
.....#....####....#.....
....#......##......#....
...........##...........
...........##...........
...........##...........
........................
)~";
