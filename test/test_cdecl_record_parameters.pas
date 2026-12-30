program test_cdecl_record_parameters;
{ cdecl routines with records by value, called above their bodies, through
  procedural types, from another unit and recursively }
{$mode objfpc}{$H+}
uses cdecl_records_unit;
type
  TCb = function(p: TPt; c: TCol): LongInt; cdecl;
  TRec = record f: TOp; g: TCb; end;
  TObj = class
    function Meth(p: TPt; b: TBig; k: LongInt): LongInt;
    procedure Go(b: TBig; f: TOp);
  end;
  TIter = procedure(const b: TBig; var c: TCol; p: TPt); cdecl;
function TObj.Meth(p: TPt; b: TBig; k: LongInt): LongInt;
begin Result := Round(p.x + p.y) + b.c + k; end;
procedure TObj.Go(b: TBig; f: TOp);
var c: TCol; m: TMix;
begin
  FillChar(c, SizeOf(c), 1); FillChar(m, SizeOf(m), 0); m.n := 3;
  WriteLn(f(b, MakePt(1, 2), c, m, 0.25):0:3);
end;
function Cb(p: TPt; c: TCol): LongInt; cdecl;
begin Result := Round(p.x * 10 + p.y) + c.g; c.g := 9; end;
procedure It(const b: TBig; var c: TCol; p: TPt); cdecl;
begin c.a := b.b + Round(p.y); end;
function Rec(b: TBig; n: LongInt): Int64; cdecl;
begin b.a := b.a + n; if n = 0 then Result := b.a else Result := Rec(b, n - 1); end;
function Many(a, b, c, d, e, f, g, h: TPt; q: TBig; r: TCol; z: LongInt): LongInt; cdecl;
begin Result := Round(a.x + b.y + c.x + d.y + e.x + f.y + g.x + h.y) + q.d + r.b + z; end;
function Above(k: LongInt; d: Double; b: TBig): Double; cdecl; forward;
procedure CallAbove(b: TBig);
begin WriteLn(Above(1, 0.5, b):0:2); end;
function Above(k: LongInt; d: Double; b: TBig): Double; cdecl;
begin Result := k + d + b.d; end;
var b: TBig; p: TPt; c: TCol; m: TMix; r: TRec; o: TObj; arr: array[0..2] of TBig; i: Integer; pp: ^TPt; it2: TIter; mn: TMan; cbs: array[0..1] of TCb;
begin
  b.a := 10; b.b := 20; b.c := 30; b.d := 40; p := MakePt(1.5, 2.5); c.r := 1; c.g := 2; c.b := 3; c.a := 4;
  FillChar(m, SizeOf(m), 0); m.n := 7; m.v[2] := 2; m.p := p;
  WriteLn(UseAll(b, p, c, m, 0.5):0:3, ' ', b.a, b.d, c.r, m.n, m.v[2]);
  WriteLn(Early(p, b):0:3); CallAbove(b);
  r.f := @UseAll; r.g := @Cb; WriteLn(r.f(b, p, c, m, 1):0:3, ' ', r.g(p, c), ' ', c.g);
  o := TObj.Create; WriteLn(o.Meth(p, b, 5)); o.Go(b, @UseAll); o.Free;
  for i := 0 to 2 do begin arr[i] := b; arr[i].a := i; end;
  New(pp); pp^ := MakePt(3, 4);
  WriteLn(UseAll(arr[1], pp^, c, m, 0):0:3, ' ', Cb(MakePt(5, 6), c)); Dispose(pp);
  it2 := @It; it2(arr[2], c, MakePt(0, 9)); WriteLn(c.a); It(b, c, p); WriteLn(c.a);
  WriteLn(Rec(b, 4), ' ', b.a);
  WriteLn(Many(p, p, p, p, p, p, p, p, b, c, 1));
  mn.s := 'abc'; mn.n := 2; WriteLn(Man(mn, 3), ' ', mn.s);
  cbs[0] := @Cb; cbs[1] := @Cb; WriteLn(cbs[1](p, c) + cbs[0](MakePt(1, 1), c));
end.
