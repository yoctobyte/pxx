{ in expressions, types, conditions }
{$mode objfpc}{$H+}{$MACRO ON}
{$DEFINE _TL_:=TL1}
{$DEFINE _E_:=LongInt}
{$INCLUDE macro_rows.inc}
{$UNDEF _TL_}{$UNDEF _E_}
{$DEFINE _TL_:=TL2}
{$DEFINE _E_:=Int64}
{$INCLUDE macro_rows.inc}
var a: TL1; b: TL2; begin a := TL1.Create; b := TL2.Create; WriteLn(a.N, b.N); a.P(5); b.P(6); end.
