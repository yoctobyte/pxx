unit ownnames3;
{$mode objfpc}
interface
type TTok = (aUnk, aStr, aInt); function Q: TTok;
implementation
uses ownnames4;
function Q: TTok; begin Result := aStr; if Result = aInt then WriteLn('x'); WriteLn(Ord(aInt)); end;
end.
