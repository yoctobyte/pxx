program test_packed_record_temporaries; {$mode objfpc}{$H+}
{ The last bytes of the hidden temporary of a packed record were not cleared. }
type R3 = packed record a, b: Byte; s: string; t: string; end; R4 = record a, b: Byte; s, t: string; end; R5 = packed record a: Byte; s: string; end; R6 = packed record a, b: LongInt; s: string; end;
procedure w(const s: string); begin writeln(s); flush(output); end;
procedure i3(out x: R3); begin x.s := 'a'; x.s := x.s + 'b'; x.t := x.s + 'c'; x.a := 1; end;
procedure i4(out x: R4); begin x.s := 'a'; x.s := x.s + 'b'; x.t := x.s + 'c'; x.a := 1; end;
procedure i5(out x: R5); begin x.s := 'a'; x.s := x.s + 'b'; x.a := 1; end;
function r(x: R3): R3; begin r := x; end;
function q(x: R4): R4; begin q := x; end;
function q5(x: R5): R5; begin q5 := x; end;
function rn: R3; begin i3(result); end;
function rn2: R3; begin result.s := 'z'; result.s := result.s + 'b'; end;
function qn: R4; begin i4(result); end;
function q5n: R5; begin i5(result); end;
procedure p1; var a: R4; begin a := q(qn); w(a.t); end;
procedure p2; var a: R5; begin a := q5(q5n); w(a.s); end;
procedure p3; var a: R3; begin a := rn2; a := r(a); w(a.s); end;
procedure p4; var a: R3; begin a := r(rn2); w(a.s); end;
procedure p5; var a: R3; begin a := r(rn); w(a.t); end;
begin p1; p2; p3; p4; p5; p5; end.
