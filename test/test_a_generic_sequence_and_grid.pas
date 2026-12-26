{ Everyday program. }
{$mode delphi}{$H+}
uses SysUtils, Generics.Collections, Generics.Defaults;
type
  TPoint3 = record X, Y, Z: Integer; class function Mk(a, b, c: Integer): TPoint3; static; end;
  TPt = record R, C: Integer; end;
  TPredicate<T> = function(const x: T): Boolean;
  TFunc2<A, R> = function(const x: A): R;
  TFold<T> = function(const a, b: T): T;
  TCellProc = procedure(x, y: Integer);
  TSeq<T> = class
  private FItems: TList<T>;
  public constructor Create(const a: array of T); destructor Destroy; override;
    function Where(p: TPredicate<T>): TSeq<T>; function Count: Integer; function ToArray: TArray<T>; function Fold(f: TFold<T>; const init: T): T;
    function GetEnumerator: TList<T>.TEnumerator; property Items: TList<T> read FItems;
  end;
  TGrid<T> = class
  private FD: array of array of T; FW, FH: Integer; function GetC(x, y: Integer): T; procedure SetC(x, y: Integer; const v: T);
  public constructor Create(w, h: Integer; const fill: T); procedure Each(p: TCellProc); property Cell[x, y: Integer]: T read GetC write SetC; default; property W: Integer read FW; property H: Integer read FH; end;
class function TPoint3.Mk(a, b, c: Integer): TPoint3; begin Result.X := a; Result.Y := b; Result.Z := c; end;
constructor TSeq<T>.Create(const a: array of T); begin FItems := TList<T>.Create; FItems.AddRange(a); end;
destructor TSeq<T>.Destroy; begin FItems.Free; inherited; end;
function TSeq<T>.Where(p: TPredicate<T>): TSeq<T>; var x: T; begin Result := TSeq<T>.Create([]); for x in FItems do if p(x) then Result.FItems.Add(x); end;
function TSeq<T>.Count: Integer; begin Result := FItems.Count; end;
function TSeq<T>.ToArray: TArray<T>; begin Result := FItems.ToArray; end;
function TSeq<T>.Fold(f: TFold<T>; const init: T): T; var x: T; begin Result := init; for x in FItems do Result := f(Result, x); end;
function TSeq<T>.GetEnumerator: TList<T>.TEnumerator; begin Result := FItems.GetEnumerator; end;
constructor TGrid<T>.Create(w, h: Integer; const fill: T); var i, j: Integer; begin FW := w; FH := h; SetLength(FD, h, w); for i := 0 to h - 1 do for j := 0 to w - 1 do FD[i, j] := fill; end;
function TGrid<T>.GetC(x, y: Integer): T; begin Result := FD[y][x]; end;
procedure TGrid<T>.SetC(x, y: Integer; const v: T); begin FD[y][x] := v; end;
procedure TGrid<T>.Each(p: TCellProc); var i, j: Integer; begin for i := 0 to FH - 1 do for j := 0 to FW - 1 do p(j, i); end;
function Even(const x: Integer): Boolean; begin Result := not Odd(x); end;
function LongS(const x: string): Boolean; begin Result := Length(x) > 2; end;
function Add(const a, b: Integer): Integer; begin Result := a + b; end;
function Cat(const a, b: string): string; begin Result := a + '-' + b; end;
var g: TGrid<Char>; procedure Mark(x, y: Integer); begin if (x + y) mod 3 = 0 then g[x, y] := '#'; end;
var s, e: TSeq<Integer>; t: TSeq<string>; i, x, y: Integer; w: string; d: TDictionary<TPt, string>; k: TPt; p3: TArray<TPoint3>;
begin
  s := TSeq<Integer>.Create([5, 2, 8, 3, 6]); e := s.Where(Even); for i in e do Write(i, ' '); WriteLn(e.Count, ' ', Length(e.ToArray), ' ', s.Fold(Add, 100));
  t := TSeq<string>.Create(['ab', 'cde', 'fghi']); with t.Where(LongS) do begin for w in ToArray do Write(w, ' '); WriteLn(Fold(Cat, 'x')); Free; end;
  g := TGrid<Char>.Create(5, 3, '.'); g.Each(Mark); for y := 0 to g.H - 1 do begin for x := 0 to g.W - 1 do Write(g[x, y]); WriteLn; end;
  d := TDictionary<TPt, string>.Create; k.R := 1; k.C := 2; d.Add(k, 'one-two'); k.C := 3; d.AddOrSetValue(k, 'x'); k.C := 2; WriteLn(d[k], d.ContainsKey(k), d.Count); k.R := 9; WriteLn(d.TryGetValue(k, w), '[', w, ']');
  p3 := [TPoint3.Mk(3, 0, 0), TPoint3.Mk(1, 1, 1), TPoint3.Mk(2, 5, 5)]; WriteLn(Length(p3), p3[2].Y); d.Free; g.Free; t.Free; e.Free; s.Free;
end.
