program test_virtual_class_methods_without_parentheses; {$mode objfpc}{$H+}
var kase: Integer;
type T = class class procedure cv(a: Integer = 6); virtual; class function cf(a: Integer = 7): Integer; virtual; procedure own; class procedure cown; class procedure ns(a: Integer = 8); end; TC = class of T;
class procedure T.cv(a: Integer); begin writeln(a); end; class function T.cf(a: Integer): Integer; begin result := a; end; class procedure T.ns(a: Integer); begin writeln(a); end;
procedure T.own; begin case kase of 0: cv; 1: self.cv; 2: cv(); 3: writeln(cf); 4: writeln(self.cf); 5: writeln(cf()); 6: ns; 7: writeln(cf + 1); end; end;
class procedure T.cown; begin case kase of 8: cv; 9: self.cv; 10: cv(); 11: writeln(cf); 12: writeln(self.cf); 13: writeln(cf()); 14: ns; end; end;
var o: T; c: TC;
procedure main;
begin o := T.Create; c := T; o.own; o.cown; with o do case kase of 15: cv; 16: cv(); 17: writeln(cf); end;
case kase of 18: o.cv; 19: c.cv; 20: T.cv; 21: writeln(o.cf); 22: writeln(c.cf); 23: writeln(T.cf); 24: (o as T).cv; 25: TC(c).cv; 26: c.cv(); 27: TC(o.classtype).cv; end; end;
begin for kase := 0 to 27 do main; end.
