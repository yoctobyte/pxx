{ three levels }
var q1: PChar = 'ab'; q2: PPChar; type PI = ^Integer; PP = ^PI; P3 = ^PP; var i: Integer; a: PI; b: PP; c: P3; begin i := 7; a := @i; b := @a; c := @b; writeln(c^[0]^, c^[0][0], c[0][0][0]); end.
