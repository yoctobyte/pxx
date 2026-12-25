{ P(s) where P takes array of string. }
{$mode objfpc}{$H+}{$modeswitch advancedrecords}{$modeswitch typehelpers}
procedure P(const a: array of string); begin WriteLn(Length(a), a[0]); end; var s: string; begin s := 'abc'; P(s); P(s + 'd'); end.
