{ c.Create, ClassType.Create }
{$mode objfpc}{$H+}
type TB = class n: Integer; constructor Create; virtual; function Dup: TB; function Nm: string; end; TD = class(TB) constructor Create; override; end; TBC = class of TB;
constructor TB.Create; begin n := 1; end;
constructor TD.Create; begin inherited Create; n := 7; end;
function TB.Dup: TB; begin Result := TB(Self.ClassType.Create); end;
function TB.Nm: string; begin Result := ClassType.ClassName; end;
var a, b: TB; c: TClass; o: TObject;
begin a := TD.Create; b := a.Dup; WriteLn(b.ClassName, b.n, ' ', a.Nm); c := TObject; o := c.Create; WriteLn(o.ClassName, ' ', c = o.ClassType); c := a.ClassType; o := c.Create; WriteLn(o.ClassName, TB(o).n); b := TBC(a.ClassType).Create; WriteLn(b.n); end.
