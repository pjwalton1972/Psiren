unit Cards;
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
