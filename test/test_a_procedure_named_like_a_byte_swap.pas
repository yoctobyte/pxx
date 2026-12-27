{ LEtoN as a procedure beside the function }
{$mode objfpc}
type TF = record s: Cardinal; end;
procedure LEtoN(var f: TF); overload; begin f.s := f.s; end;
var c: Cardinal; begin c := LEtoN(c); writeln(c); end.
