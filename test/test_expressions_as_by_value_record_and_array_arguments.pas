{ Results and sums of records, fixed and dynamic arrays as arguments, above the body. }
{$mode objfpc}{$H+}
uses SysUtils;
type TR = record a, b, c: Integer; end; TAS = array[0..1] of string; TI = array of Integer;
 TC = class FR: TR; procedure V(r: TR); procedure C(const r: TR); procedure A(x: TAS); procedure CA(const x: TAS); procedure O(const x: array of Integer); procedure D(x: TI); procedure CD(const x: TI);
  function MR: TR; function Mk2(k: Integer): TR; procedure T; end;
operator + (const x, y: TR) z: TR; begin z.a := x.a + y.a; z.b := x.b + y.b; z.c := x.c + y.c; end;
function MkR: TR; begin Result.a := 1; Result.b := 2; Result.c := 3; end;
function MkA: TAS; begin Result[0] := 'x'; Result[1] := 'ma'; end;
function MkI: TI; begin Result := nil; SetLength(Result, 2); Result[1] := 8; end;
var r: TR; rr: array[1..2] of TR; p: ^TR;
procedure Go(o: TC); forward;
procedure TC.T;
begin V(MkR); V(r + r); V(MR); V(MR + r); V(Mk2(4)); V(rr[2]); V(p^); C(MkR); C(r + r); C(MR); C(rr[1]); A(MkA); CA(MkA); O(MkI); D(MkI); CD(MkI);
 Self.V(MkR); Self.V(r + r); Self.V(MR); Self.V(MR + r); Self.V(Self.MR); Self.V(TR(r)); Self.C(MkR); Self.C(r + r); Self.C(MR); Self.A(MkA); Self.CA(MkA); Self.O(MkI); Self.D(MkI); Self.CD(MkI); end;
procedure Go(o: TC);
begin o.V(MkR); o.V(r + r); o.V(o.MR); o.V(o.MR + r); o.V(o.Mk2(9)); o.V(rr[2]); o.V(p^); o.V(o.FR); o.C(MkR); o.C(r + r); o.C(o.MR); o.A(MkA); o.CA(MkA); o.O(MkI); o.D(MkI); o.CD(MkI); with o do begin V(MkR); V(r + r); C(MkR + r); A(MkA); end; end;
procedure TC.V(r: TR); begin Write(r.a, r.b, r.c, ' '); r.a := 77; end;
procedure TC.C(const r: TR); begin Write(r.a, r.b, r.c, ';'); end;
procedure TC.A(x: TAS); begin Write(x[1], ' '); end;
procedure TC.CA(const x: TAS); begin Write(x[1], ' '); end;
procedure TC.O(const x: array of Integer); begin Write(x[1], ' '); end;
procedure TC.D(x: TI); begin Write(x[1], ' '); end;
procedure TC.CD(const x: TI); begin Write(x[1], ' '); end;
function TC.MR: TR; begin Result.a := 5; Result.b := 6; Result.c := 7; end;
function TC.Mk2(k: Integer): TR; begin Result := MkR; Result.a := k; end;
var c: TC;
begin r := MkR; rr[1] := r; rr[2] := r + r; p := @rr[1]; c := TC.Create; c.FR := r + rr[2]; c.T; WriteLn; Go(c); WriteLn; Go(c); WriteLn(r.a, rr[2].a, c.FR.a); end.
