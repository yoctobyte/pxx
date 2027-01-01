program test_enum_element_of_array_parameters_and_results;
{$mode objfpc}
type TE = (ea, eb, ec); PTE = ^TE; TA = array[0..2] of TE;  TR = record a: TA; end;
var t: TA; v: TE; r: TR;
procedure p1(p: PTE; const q: TA); begin writeln(q[1]); end;
procedure p2(const q: TA); begin writeln(q[1]); end;
procedure p3(p: pointer; const q: TA); begin writeln(q[1]); end;
procedure p4(const q: TA; p: PTE); begin writeln(q[1]); end;
procedure p5(i: integer; const q: TA); begin writeln(q[1]); end;
procedure p6(out q: TA); begin q[1] := ec; writeln(q[1]); end;
function f: TA; begin f := t; result[2] := ec; writeln(result[1], result[2]); end;
function g: TR; begin g.a := t; end;
begin t[1] := eb; p1(@v, t); p2(t); p3(@v, t); p4(t, @v); p5(1, t); p6(t); r.a := f; writeln(f()[1]); writeln(g().a[1]); with r do writeln(a[1]); end.
