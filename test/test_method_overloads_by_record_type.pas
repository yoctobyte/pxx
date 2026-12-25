{ Methods that differ in a record type, with and without a conversion. }
{$mode objfpc}{$H+}{$modeswitch advancedrecords}
type TP = record x, y: LongInt; end; TQ = record x, y, z: LongInt; class operator := (const p: TP): TQ; end; TZ = record a: Integer; end; PZ = ^TZ;
  TC = class function C(r: TQ): Integer; overload; function C(p: TP): Integer; overload; function C(p: PZ): Integer; overload; function D(r: TQ): Integer; function E(r: TQ; i: Integer): Integer; overload; function E(r: TZ; i: Integer): Integer; overload; procedure V(var z: TZ); overload; procedure V(var z: TP); overload; class function S(z: TZ): Integer; overload; class function S(z: TP): Integer; overload; constructor Create(z: TZ); overload; constructor Create(z: TP); overload; end;
  TD = class(TC) function C(z: TZ): Integer; overload; end;
class operator TQ.:= (const p: TP): TQ; begin Result.x := p.x; Result.y := 0; Result.z := 77; end;
function TC.C(r: TQ): Integer; begin Result := 2; end; function TC.C(p: TP): Integer; begin Result := 1; end; function TC.C(p: PZ): Integer; begin Result := 3; end; function TC.D(r: TQ): Integer; begin Result := r.z; end;
function TC.E(r: TQ; i: Integer): Integer; begin Result := r.z + i; end; function TC.E(r: TZ; i: Integer): Integer; begin Result := 5; end; procedure TC.V(var z: TZ); begin z.a := 1; end; procedure TC.V(var z: TP); begin z.x := 9; end;
class function TC.S(z: TZ): Integer; begin Result := 1; end; class function TC.S(z: TP): Integer; begin Result := 2; end; constructor TC.Create(z: TZ); begin WriteLn('Z'); end; constructor TC.Create(z: TP); begin WriteLn('P'); end; function TD.C(z: TZ): Integer; begin Result := 4; end;
var p: TP; q: TQ; z: TZ; c: TC; d: TD;
begin p.x := 1; c := TC.Create(p); c.Free; c := TC.Create(z); d := TD.Create(z); WriteLn(c.C(p), c.C(q), c.C(@z), c.D(p), c.E(p, 1), c.E(z, 1), d.C(p), d.C(z), d.C(q)); c.V(p); c.V(z); WriteLn(p.x, z.a, TC.S(p), TC.S(z), c.S(p)); with c do WriteLn(C(p), S(p), S(z)); c.Free; d.Free; end.
