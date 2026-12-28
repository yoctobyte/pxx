{$mode objfpc}{$H+}
unit ugenenums;
interface
type
  generic TA<T> = class
  public type TE = (eOne, eTwo); TS = set of TE;
  public E: TE; function Is2: Boolean; function InS(s: TS): string;
  end;
implementation
function TA.Is2: Boolean; begin Result := E = eTwo; end;
function TA.InS(s: TS): string; begin Result := ''; if eOne in s then Result := Result + '1'; if eTwo in s then Result := Result + '2'; end;
end.
