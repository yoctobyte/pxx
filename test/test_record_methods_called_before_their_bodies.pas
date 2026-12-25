{ Every kind of result, with a dirty stack. }
{$mode delphi}
uses SysUtils;
type TCol = (cR, cG, cB); TCols = set of TCol; TI = array of Integer; TF3 = array[0..2] of Integer; TFn = function(i: Integer): Integer; TC = class N: Integer; end;
  TR = record D: array of string; S: string; X: Integer;
    class function Make(const a: string): TR; static; function Twice: TR; function Arr: TI; function DD: TArray<TArray<string>>; function Fix: TF3; function Cols: TCols; function Col: TCol; function Fn: TFn; function Obj: TC; function P: PInteger; function Sh: string; function PR: Pointer; end;
function Dbl(i: Integer): Integer; begin Result := i * 2; end;
procedure Dirty; var a: array[0..60] of Int64; i: Integer; begin for i := 0 to 60 do a[i] := $41414141; if a[3] = 0 then WriteLn; end;
procedure Use(n: Integer); var r: TR; i: Integer; s: string; c: TCol; begin r := TR.Make('ab').Twice; WriteLn(r.S, Length(r.D), TR.Make('q').Twice.S); WriteLn(r.Arr[1], Length(r.Arr), High(r.Arr)); for i in r.Arr do Write(i); WriteLn(r.DD[1][0], Length(r.DD[1])); WriteLn(r.Fix[2], Length(r.Fix)); WriteLn(cG in r.Cols, r.Cols = [cG, cB]); for c in r.Cols do Write(Ord(c)); WriteLn(r.Col); WriteLn(r.Fn()(21)); WriteLn(r.Obj.N); WriteLn(r.P^); WriteLn(r.Sh[1], r.Sh.Length); if n > 0 then begin Dirty; Use(n - 1); end; end;
procedure Early(b: Boolean); begin if b then Exit; TR.Make('zz'); end;
class function TR.Make(const a: string): TR; begin SetLength(Result.D, 2); Result.D[1] := a; Result.S := a + '!'; Result.X := 5; end; function TR.Twice: TR; begin Result := Self; Result.S := S + S; SetLength(Result.D, 3); end;
function TR.Arr: TI; begin Result := [7, 8, 9]; end; function TR.DD: TArray<TArray<string>>; begin SetLength(Result, 2); Result[1] := ['k', 'l']; end; function TR.Fix: TF3; begin Result[0] := 1; Result[1] := 2; Result[2] := X; end; function TR.Cols: TCols; begin Result := [cG, cB]; end; function TR.Col: TCol; begin Result := cB; end; function TR.Fn: TFn; begin Result := Dbl; end; var GC: TC; GI: Integer = 77; function TR.Obj: TC; begin if GC = nil then GC := TC.Create; GC.N := 4; Result := GC; end; function TR.P: PInteger; begin Result := @GI; end; function TR.Sh: string; begin Result := 'wide'; end; function TR.PR: Pointer; begin Result := nil; end;
begin Use(2); Dirty; Early(True); Dirty; Early(False); end.
