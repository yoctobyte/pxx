{ With ancestors. }
{$mode objfpc}{$H+}
type
  TAmt = string;
  TBase = class type TB = 1..9; end;
  TA = class(TBase)
  type
    TAmt = 0..99; TFn = function(a: Integer): Integer; TEn = (eA, eB); TArr = array[0..2] of Integer; TR = record X: Integer; end; PR = ^TR;
    TIn = class
      F: TFn;
      procedure Go(f1: TFn; a: TArr);
      type TDeep = class function Sum(const a: TArr): TAmt; end;
    end;
  end;
procedure TA.TIn.Go(f1: TFn; a: TArr);
var v: TAmt; e: TEn; r: TR; p: PR; b: TB;
begin v := 7; F := f1; e := eB; r.X := v + a[1]; p := @r; b := 3; WriteLn(SizeOf(v), ' ', F(p^.X), ' ', Ord(e), ' ', b, ' ', High(TAmt)); end;
function TA.TIn.TDeep.Sum(const a: TArr): TAmt; var i: Integer; begin Result := 0; for i := Low(a) to High(a) do Result := Result + a[i]; end;
function Twice(a: Integer): Integer; begin Result := a * 2; end;
var i: TA.TIn; d: TA.TIn.TDeep; x: TA.TArr; s: TAmt;
begin i := TA.TIn.Create; x[0] := 1; x[1] := 2; x[2] := 3; i.Go(@Twice, x); d := TA.TIn.TDeep.Create; WriteLn(d.Sum(x)); s := 'str'; WriteLn(s); end.
