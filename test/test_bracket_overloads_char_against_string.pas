{$mode objfpc}{$H+}
type T = class procedure S(const a: array of string); overload; procedure S(const a: array of char); overload;
 procedure R(const a: array of char); overload; procedure R(const a: array of string); overload; end;
procedure T.S(const a: array of char); begin WriteLn('c', Length(a)); end;
procedure T.S(const a: array of string); begin WriteLn('s', Length(a)); end;
procedure T.R(const a: array of char); begin WriteLn('c', Length(a)); end;
procedure T.R(const a: array of string); begin WriteLn('s', Length(a)); end;
var x: T; c: char; s: string;
begin x := T.Create; x.S([',']); x.R([',']); x.S(['ab', 'bc']); c := 'x'; s := 'y'; 
x.S([c]); x.R([c]); x.S([s]); x.R([s]); end.
