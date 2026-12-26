{ Strings, lists, variants and nested records through results, copies and with. }
program wa2;
{$mode objfpc}{$H+}{$modeswitch advancedrecords}
uses SysUtils, Variants;
type
  TInner = record S: string; A: array of string; end;
  TOuter = record I: TInner; F: array[1..2] of TInner; V: Variant; P: ^TInner; case Boolean of True: (X: Integer); False: (B: array[0..3] of Byte); end;
  TFn = function(const o: TOuter): TOuter;
  TBox = class FO: TOuter; FL: array of TOuter; function Get: TOuter; procedure SetO(const o: TOuter); property O: TOuter read Get write SetO; end;
function TBox.Get: TOuter; begin Exit(FO); end; procedure TBox.SetO(const o: TOuter); begin FO := o; SetLength(FL, Length(FL) + 1); FL[High(FL)] := FO; end;
function Up(const o: TOuter): TOuter; var i: Integer; begin Result := o; Result.I.S := UpperCase(o.I.S); for i := 0 to High(Result.I.A) do Result.I.A[i] := Result.I.A[i] + '!'; Result.F[2].S := o.I.S; end;
function Id(o: TOuter): TOuter; begin o.I.S := o.I.S + '+'; Exit(o); end;
function Cond(b: Boolean; const o: TOuter): TOuter; begin if b then Exit(o); Result := Default(TOuter); Result.I.S := 'def'; end;
function Show(const o: TOuter): string; begin Result := o.I.S + '/' + IntToStr(Length(o.I.A)) + '/' + o.F[1].S + o.F[2].S + '/' + VarToStr(o.V) + '/' + IntToStr(o.X); if o.I.A <> nil then Result := Result + ':' + o.I.A[0]; end;
var a, b, c: TOuter; x: TBox; f: TFn; k: Integer; t: array[0..2] of TOuter; d: array of array of TInner; in1: TInner;
begin
  a.I.S := 'one'; UniqueString(a.I.S); SetLength(a.I.A, 2); a.I.A[0] := 'p'; a.F[1].S := 'f1'; a.V := 'var' + 'i'; a.X := 258; b := Up(a); WriteLn(Show(a), ' ', Show(b), a.B[0], a.B[1]);
  c := Id(Id(b)); WriteLn(Show(c)); b := Cond(True, c); c := Cond(False, c); WriteLn(Show(b), ' ', Show(c)); x := TBox.Create; x.O := a; x.O := b; x.FL[0].I.S := 'chg'; WriteLn(Show(x.O), Show(x.FL[0]), Show(x.FL[1]), x.O.I.A[1], Length(x.O.F[1].S));
  f := @Up; t[1] := f(a); t[2] := t[1]; t[1] := t[0]; WriteLn(Show(t[2]), Show(t[1])); a := f(f(a)); WriteLn(Show(a)); x.FO := x.FL[1]; x.FL := nil; WriteLn(Show(x.FO)); x.Free;
  SetLength(d, 2, 2); d[1][0].S := 'deep'; in1 := d[1, 0]; d[0] := d[1]; d[0][0].S := 'x' + in1.S; WriteLn(d[1, 0].S, in1.S); d[1] := Copy(d[0]); d[1][0].S := 'z'; WriteLn(d[0][0].S); a.P := @in1; a.P^.S := 'via'; b := a; WriteLn(b.P^.S, in1.S); for k := 1 to 3 do begin c := t[2]; c.I.S := c.I.S + IntToStr(k); t[2] := c; end; WriteLn(Show(t[2]));
  a := a; WriteLn(Show(a)); with a, I do begin S := 'w'; F[1] := I; end; WriteLn(Show(a)); Finalize(a); WriteLn('[', a.I.S, ']', Length(a.I.A));
end.
