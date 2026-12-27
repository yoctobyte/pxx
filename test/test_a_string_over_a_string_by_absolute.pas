{ parameters and locals }
{$mode objfpc}{$H+}
type PB = ^Byte; TB = array of Byte;
procedure P(const s: string); var h: string absolute s; begin WriteLn(h, Length(h)); end;
procedure Q; var a: string; b: string absolute a; i: Integer; begin for i := 1 to 3 do begin a := Copy('hello', 1, i); b := b + 'x'; end; WriteLn(a, b); end;
var i: Integer; begin for i := 1 to 3 do begin P(Copy('hello', 1, i)); Q; end; end.
