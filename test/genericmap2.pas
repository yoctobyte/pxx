unit genericmap2;
{$mode delphi}{$H+}
interface
type TNr = 1..9; TNrs = array[TNr] of Byte;
function Nr: TNr;
implementation
type TIn = record a: TNr; end;
function Nr: TNr; var i: TIn; begin i.a := 7; Result := i.a; end;
end.
