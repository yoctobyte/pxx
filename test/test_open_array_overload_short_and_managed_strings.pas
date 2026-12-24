{$mode objfpc}{$H+}
procedure F(const a: array of string); overload; begin WriteLn('string ', Length(a)); end;
procedure F(const a: array of ShortString); overload; begin WriteLn('short ', Length(a)); end;
procedure H(const a: array of ShortString); begin WriteLn('h ', Length(a)); end;
var ss: array of ShortString; s: array of string; f1: array[0..1] of ShortString;
begin
  H(ss); SetLength(ss, 2); H(ss); H(f1); F(f1); F(s); F(ss);
end.
