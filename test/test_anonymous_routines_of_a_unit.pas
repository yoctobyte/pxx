{ mode objfpc, initialization, records, sets; fpc 3.2.2 has none of it }
{$mode objfpc}{$H+}{$modeswitch advancedrecords}
uses SysUtils, anonunit;
type TIB = specialize TBag<Integer>; TSB = specialize TBag<string>; TNum = record V: Integer; function Adder: TAct; end;
 TW = class F: Integer; procedure Go; class function Mk(n: Integer): TAct; end;
 TColor = (cRed, cGreen);
function TNum.Adder: TAct; var k: Integer; begin k := V; Result := procedure begin Inc(k); WriteLn('k ', k); end; end;
procedure TW.Go; var a: TAct; procedure Deep; var z: Integer; begin z := 1; a := procedure begin Inc(F, z); Inc(z); WriteLn('F ', F, ' ', Self.F); end; end; begin Deep; a; a; end;
class function TW.Mk(n: Integer): TAct; begin Result := procedure begin WriteLn('mk ', n); end; end;
function Acc: string; var p: TAct; r: string; begin r := 'q'; p := procedure begin r := r + 'w'; end; p; p; Result := r; end;
type TLoc = array[1..2] of Integer; procedure Many; var a: array[TColor] of TAct; c: TColor; q: TLoc; s: set of TColor; i: Integer;
begin for c := Low(c) to High(c) do begin a[c] := procedure begin case c of cRed: Write('red '); cGreen: Write('green '); end; end; end; for c in TColor do a[c](); WriteLn;
 q[1] := 4; s := [cGreen]; i := 0; while i < 2 do begin a[cRed] := procedure begin if cGreen in s then WriteLn('i', i, ' ', q[1]) else WriteLn('none'); end; Inc(i); end; a[cRed](); s := []; a[cRed](); try a[cRed] := nil; a[cRed](); except on e: Exception do WriteLn('nil call'); end; end;
var b: TIB; t: TSB; n: TNum; w: TW; x: TAct;
begin b := TIB.Create; b.Add(3); b.Add(4); b.Add(5); WriteLn(b.Apply(b.Mapped(0))); t := TSB.Create; t.Add('a'); t.Add('b'); WriteLn(t.Apply(t.Mapped(1)));
 x := Later('L'); x; x(); AtInit; WriteLn(Log); n.V := 7; x := n.Adder; x; x; n.V := 0; x; w := TW.Create; w.Go; x := TW.Mk(3); x; WriteLn(Acc); Many; b.Free; t.Free; w.Free; end.
