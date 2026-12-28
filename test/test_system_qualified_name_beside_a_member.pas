{ System.Output, System.Length in a class with an Output and a Length }
{$mode objfpc}
type TA = class Output: Integer; Input: string; procedure Go; function Length(s: string): Integer; function Pos: Integer; end;
function TA.Length(s: string): Integer; begin Length := -System.Length(s); end;
function TA.Pos: Integer; begin Pos := System.Pos('b', 'abc'); end;
procedure TA.Go; begin Output := 5; WriteLn(System.Output, 'x', Output); Flush(System.Output); WriteLn(Length('abc'), Pos); end;
var a: TA; begin a := TA.Create; a.Go; end.
