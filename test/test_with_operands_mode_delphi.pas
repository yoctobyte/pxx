{ Nested, packed, generic, variant-record operands. }
{$mode delphi}{$H+}
uses SysUtils, Types;
type TV = packed record case Byte of 0: (W: Word); 1: (Lo, Hi: Byte); end; TCell = packed record B: Byte; V: TV; end; PCell = ^TCell;
 TG<T> = class private type TIt = record V: T; N: Integer; end; private FI: array of TIt; public procedure Put(const a: T); function Last: TIt; function Sum: Integer; end;
procedure TG<T>.Put(const a: T); begin SetLength(FI, Length(FI) + 1); with FI[High(FI)] do begin V := a; N := Length(FI); end; end; function TG<T>.Last: TIt; begin Result := FI[High(FI)]; end; function TG<T>.Sum: Integer; var i: Integer; begin Result := 0; for i := 0 to High(FI) do with FI[i] do Inc(Result, N); end;
var c: array[1..3, 1..2] of TCell; i, j: Integer; g: TG<string>; p: PCell; pp: array[0..1] of PCell; r: TRect;
function R4: TRect; begin Result := Rect(1, 2, 3, 4); end;
procedure Swp(var a: TCell; const q: TCell); begin with a do begin V.W := q.V.W; B := 9; end; end;
begin for i := 1 to 3 do for j := 1 to 2 do with c[i, j] do begin B := i; with V do begin Lo := j; Hi := i; end; end;
with c[2] [1].V do WriteLn(W); with c[3, 2] do WriteLn(B, ' ', V.W); Swp(c[1, 1], c[3, 2]); with c[1, 1], V do WriteLn(B, ' ', W); p := @c[2, 2]; pp[1] := p; with pp[1]^ do begin pp[1] := nil; V.Hi := 7; end; WriteLn(p^.V.W); with p^.V do Lo := Lo + 1; WriteLn(p^.V.Lo);
g := TG<string>.Create; g.Put('a'); g.Put('b'); with g.Last do WriteLn(V, N); WriteLn(g.Sum); g.Free; with R4 do WriteLn(Left, Right, Bottom - Top); with R4, TopLeft do WriteLn(X, Y); r := R4; with r do begin Left := 0; Inc(Right); end; WriteLn(r.Left, r.Right); with r.TopLeft do X := 5; WriteLn(r.Left); end.
