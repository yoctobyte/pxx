{ A parameter, variable, field or property named Default, next to Default(T). }
{$mode objfpc}{$H+}
uses SysUtils;
type
  TC = class
    FV: Integer;
    function Rd(const a, Default: string): string; virtual;
    function I(const a: string; Default: Longint = 3): Longint;
  end;
  TE = class Default: Integer; function Sum: Integer; procedure Put(v: Integer); end;
  TD = class FD: Integer; property Default: Integer read FD write FD; function Twice: Integer; end;
  TR = record Default: Integer; X: Integer; end;
function TC.Rd(const a, Default: string): string; begin if a = '' then Result := Default else Result := a; end;
function TC.I(const a: string; Default: Longint): Longint; begin Result := StrToIntDef(Rd(a, ''), Default); end;
function TE.Sum: Integer; begin Result := Default + Default * 2 - Abs(Default); end;
procedure TE.Put(v: Integer); begin Default := v; Self.Default := Default + 1; Inc(Default, 10); end;
function TD.Twice: Integer; begin Result := Default * 2; Default := 1; Result := Result + Default; end;
function Pick(Default: Boolean): string; begin if Default then Result := 'ja' else Result := 'nee'; if not Default then Result := Result + '!'; case Default of True: Result := Result + '1'; False: Result := Result + '0'; end; end;
procedure Loc; var Default: array[0..2] of Integer; i: Integer; begin for i := 0 to 2 do Default[i] := i * i; WriteLn(Default[2], Length(Default)); end;
procedure Vr(var Default: string); begin Default := Default + 'x'; WriteLn(Default, Length(Default), UpperCase(Default)); end;
function Nst(Default: Integer): Integer; function In1(k: Integer): Integer; begin Result := k * Default; Inc(Default); end; begin Result := In1(2) + In1(3) + Default; end;
var c: TC; e: TE; d: TD; r: TR; s: string; n: Integer;
begin
  c := TC.Create; WriteLn(c.I(''), c.I('x', 5), c.I('7', 5)); c.Free; e := TE.Create; e.Put(4); WriteLn(e.Default, ' ', e.Sum); e.Free;
  d := TD.Create; d.Default := 21; WriteLn(d.Twice, d.Default); d.Free;
  r.Default := 6; with r do begin X := 2; WriteLn(Default * X); end;
  WriteLn(Nst(5)); WriteLn(Pick(True), Pick(False)); Loc; s := 'ab'; Vr(s); n := Default(Integer); s := Default(string); WriteLn(n, '[', s, ']');
end.
