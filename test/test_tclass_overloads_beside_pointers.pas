{ ClassType, ClassParent, @r, Pointer. }
{$mode objfpc}{$H+}
uses SysUtils, Classes, TypInfo;
type PR = ^TR; TR = record A: Integer; end; TXC = class of TX; TX = class(TPersistent) private FA: Integer; published property A: Integer read FA; property B: Integer read FA; end;
 TH = class function F(o: TClass): string; overload; function F(o: PR): string; overload; function F(o: TObject): string; overload; end;
function F(o: TClass): string; overload; begin F := 'cls '; end;
function F(o: PR): string; overload; begin F := 'ptr '; end;
function G(o: TClass): string; begin G := 'g '; end;
function THF(c: Char): string; begin THF := c; end;
function TH.F(o: TClass): string; begin F := 'cls '; end; function TH.F(o: PR): string; begin F := 'ptr '; end; function TH.F(o: TObject): string; begin F := 'obj '; end;
var x: TX; c: TXC; d: TClass; r: TR; l: PPropList; h: TH; p: Pointer;
begin
  x := TX.Create; c := TX; d := x.ClassType; p := d; h := TH.Create;
  WriteLn(F(x.ClassType), F(x.ClassParent), F(TX.ClassParent), F(c), F(d), F(TX), F(@r), F(p), F(d.ClassParent), F(GetClass('TX')), F(TClass(p)), F(PR(p)));
  WriteLn(h.F(x.ClassType), h.F(c), h.F(d), h.F(TX), h.F(@r), h.F(p), h.F(x), h.F(PR(p)));
  WriteLn(GetPropList(TypeInfo(TX), l), GetPropList(PTypeInfo(x.ClassInfo), l), GetPropList(TX, l), GetPropList(x, l));
end.
