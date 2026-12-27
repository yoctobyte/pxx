{ one body under three names }
{$mode objfpc}{$H+}
uses publicaliases;
var a: TA; b: TB; p: procedure(var a: TA; k: Integer);
begin a.N := 1; a.S := 'a'; StepA(a, 4); WriteLn(a.N, a.S); b.N := 2; b.S := 'b'; StepB(b, 5); WriteLn(b.N, b.S); p := @StepA; p(a, 1); WriteLn(a.N, a.S, Twice(4)); end.
