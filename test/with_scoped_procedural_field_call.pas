{ A procedural FIELD reached through `with` and called with parentheses:
  `with p^ do if assigned(init) then init();` (FPC globals.pas:1742, the wall
  behind nld.pas). `p^.init()` worked; the with-scoped name built the field
  and stopped, so the statement saw `(` after a non-call. Procedure, function
  in an expression, method pointer, and a defaulted parameter. Output is
  fpc 3.2.2's.
  bug-p-a-with-scoped-procedural-field-cannot-be-called-with-parentheses }
program with_scoped_procedural_field_call;
{$mode objfpc}
type
  tfun = function(n: integer): integer;
  tmeth = procedure(n: integer) of object;
  tobj = class
    k: integer;
    procedure show(n: integer);
  end;
  tent = record f: tfun; m: tmeth; d: function(a: integer; b: integer = 7): integer; end;
procedure tobj.show(n: integer); begin writeln('show ', n + k); end;
function dbl(n: integer): integer; begin result := n * 2; end;
function add(a: integer; b: integer): integer; begin result := a + b; end;
var e: tent; o: tobj; n: integer;
begin
  o := tobj.create; o.k := 100;
  e.f := @dbl; e.m := @o.show; e.d := @add;
  with e do
  begin
    n := f(21);
    writeln(n);
    writeln(f(f(3)) + 1);
    m(5);
    writeln(d(1));
    writeln(d(1, 2));
  end;
  with e do if assigned(f) then writeln(f(0) + 1);
  o.free;
end.
