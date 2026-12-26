{ with hides variables, parameters and methods of the same name. }
program wt1;
{$mode objfpc}{$H+}
uses SysUtils, Classes;
{ with against same-named globals, params, methods, in every kind of use }
type TP = record X, Y: Integer; S: string; A: array of Integer; F: array[0..2] of Integer; P: ^Integer; end; TC = class X, Count: Integer; S: string; R: TP; L: TStringList; procedure Go(aY: Integer); function Name: string; end;
var X, Y, Count: Integer; S: string; A: array of Integer; F: array[0..2] of Integer; P: ^Integer; r: TP; c: TC; Name: string; q: Integer; rs: array[0..1] of TP;
function TC.Name: string; begin Result := 'tc' + S; end;
procedure TC.Go(aY: Integer); begin with R do begin X := aY; S := S + #114; Inc(F[1], aY); end; Self.X := Self.X + aY; with L do begin Add(S); Self.Count := Count + 1; end; with R, L do begin X := X * 2; Add(IntToStr(X)); end; end;
procedure Loc; var X: Integer; A: string; r: TP; begin X := 5; A := 'loc'; r := Default(TP); with r do begin X := 9; SetLength(A, 2); A[1] := X; S := 'q'; end; WriteLn(X, A, r.X, r.A[1], r.S); with rs[1] do begin X := 3; S := 'rs'; P := @X; P^ := P^ + 1; Inc(X); Str(X, S); end; WriteLn(rs[1].X, rs[1].S, rs[1].Y); end;
begin
  X := 1; Y := 2; S := 'g'; Name := 'gn'; SetLength(A, 1); A[0] := 100; F[1] := 50; P := @q; q := 7;
  with r do begin X := 10; Y := X + 1; S := 'f'; SetLength(A, 3); A[2] := 4; F[1] := 6; New(P); P^ := 8; WriteLn(X, Y, S, Length(A), A[2], F[1], P^, Length(S), High(F)); for q := 0 to High(A) do Inc(A[q], q); Dispose(P); P := nil; if Assigned(P) then WriteLn('no'); Insert('zz', S, 1); Delete(S, 1, 1); S := S + UpperCase(S); end;
  WriteLn(X, Y, S, Length(A), A[0], F[1], P^, ' ', r.S, r.A[2], r.A[1]);
  c := TC.Create; c.L := TStringList.Create; c.S := 'cs'; c.R.S := 'a'; c.Go(4); c.Go(1); WriteLn(c.X, c.R.X, c.R.S, c.R.F[1], StringReplace(c.L.Text, #10, #44, [rfReplaceAll]), c.Count, c.S); with c do begin WriteLn(Name, S, X, Count); S := #110; Count := 5; with R do WriteLn(X, S, Count); with L do WriteLn(Count, Strings[0]); end; WriteLn(Name, Count, c.S); c.L.Free; c.Free; Loc;
  with TStringList.Create do try Add('b'); Add('a'); Sort; WriteLn(Text = 'a'#10'b'#10, Count); finally Free; end; with rs[0], c do ; X := 0; with rs[X] do begin X := 1; Y := 44; end; WriteLn(rs[0].Y, rs[0].X, X);
end.
