{ P(c) where P takes array of Char. }
{$mode objfpc}{$H+}{$modeswitch advancedrecords}{$modeswitch typehelpers}
type T = class procedure P(const a: array of Char); end; procedure T.P(const a: array of Char); begin WriteLn(Length(a), a[0]); end; var c: Char; begin c := 'x'; T.Create.P(c); T.Create.P('.'); end.
