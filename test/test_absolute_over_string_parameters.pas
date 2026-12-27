{ by value and const }
{$mode objfpc}{$H+}
procedure P(s: string); var h: string absolute s; begin WriteLn(h); end;
procedure P2(const s: string); var h: Pointer absolute s; begin WriteLn(h <> nil); end;
procedure P3(const s: AnsiString); var h: AnsiString absolute s; begin WriteLn(s, h, s); end;
begin P(Copy('hello',1,3)); P2('xy'); P3(Copy('abcd',2,2)); end.