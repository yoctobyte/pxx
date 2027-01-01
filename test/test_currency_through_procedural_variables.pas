program test_currency_through_procedural_variables;
type TF = function(a: Currency; b: Double): Currency; TG = function(a: Currency): Currency; TH = procedure(p: Pointer; a: Currency);
function FF(a: Currency; b: Double): Currency; begin writeln('in ', a:0:4, ' ', b:0:4); FF := a + 1; end;
function GG(a: Currency): Currency; begin writeln('in ', a:0:4); GG := a + 1; end;
procedure HH(p: Pointer; a: Currency); begin writeln('in ', p = nil, ' ', a:0:4); end;
var f: TF; g: TG; h: TH; c: Currency; d: Double;
begin c := 2.5; d := 3.25; g := @GG; writeln(g(c):0:4); writeln(g(1.5):0:4); writeln(g(d):0:4); h := @HH; h(nil, c); h(nil, d); f := @FF; writeln(f(c, 1.1):0:4); writeln(f(2.5, d):0:4); end.
