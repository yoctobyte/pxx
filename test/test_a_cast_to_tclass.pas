{ TClass(p).ClassName and comparisons. }
{$mode objfpc}{$H+}
type TK = class end; TKC = class of TK;
var p: Pointer; c: TClass; k: TKC;
begin p := TK; c := TClass(p); WriteLn(c.ClassName, TClass(p).ClassName, TClass(p) = TK, TKC(p).ClassName); k := TKC(c); WriteLn(k.ClassName, Pointer(c) = p); end.
