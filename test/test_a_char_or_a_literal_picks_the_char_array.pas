{ P(".") and P("ab") with an array of string overload. }
{$mode objfpc}{$H+}{$modeswitch advancedrecords}{$modeswitch typehelpers}
type T = class procedure P(const a: array of Char); overload; procedure P(const a: array of string); overload; end; procedure T.P(const a: array of Char); begin WriteLn('c', Length(a), a[0]); end; procedure T.P(const a: array of string); begin WriteLn('s', Length(a), a[0]); end; begin T.Create.P('.'); T.Create.P('ab'); end.
