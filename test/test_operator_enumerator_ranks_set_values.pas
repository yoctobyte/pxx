{$mode objfpc}
uses sysutils;
type TS = set of Byte; TC = (r, g, b); TCS = set of TC; TSub = 0..100;
  TE = class n: Integer; function GetC: Integer; function MoveNext: Boolean; property Current: Integer read GetC; end;
function TE.GetC: Integer; begin Result := 88; end;
function TE.MoveNext: Boolean; begin Inc(n); Result := n = 1; end;
operator enumerator(s: TS): TE; begin Result := TE.Create; end;
function FS: TS; begin Result := [1, 2]; end;
var st: TS; cs: TCS; c: TC; i: Integer; by: Byte; w: Word; i6: Int64; sh: ShortInt; su: TSub;
begin
  st := [1, 2]; cs := [r, b];
  for i in st + [4] do Write(i, ' '); WriteLn;
  for by in st + [4] do Write(by, ' '); WriteLn;
  for w in st + [4] do Write(w, ' '); WriteLn;
  for i6 in st + [4] do Write(i6, ' '); WriteLn;
  for sh in st + [4] do Write(sh, ' '); WriteLn;
  for su in st + [4] do Write(su, ' '); WriteLn;
  for c in cs + [g] do Write(Ord(c), ' '); WriteLn;
  for i in FS do Write(i, ' '); WriteLn;
  for by in FS do Write(by, ' '); WriteLn;
  for i in [1, 2] do Write(i, ' '); WriteLn;
  for by in [1, 2] do Write(by, ' '); WriteLn;
  for c in cs do Write(Ord(c), ' '); WriteLn;
  for c in [r, g] do Write(Ord(c), ' '); WriteLn;
  for i in st do Write(i, ' '); WriteLn;
  for by in st do Write(by, ' '); WriteLn;
end.
