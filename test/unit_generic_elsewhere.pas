{$mode delphi}
unit unit_generic_elsewhere;
interface
type IC<T> = interface function Cm(constref a, b: T): Integer; end;
  TC<T> = class(TInterfacedObject, IC<T>) class function Def: IC<T>; static; function Cm(constref a, b: T): Integer; virtual; abstract; end;
  TD<T> = class(TC<T>) function Cm(constref a, b: T): Integer; override; end;
  TS<T> = class function Q(const a: T): Integer; end;
implementation
class function TC<T>.Def: IC<T>; begin Result := TD<T>.Create; end;
function TD<T>.Cm(constref a, b: T): Integer; begin Result := SizeOf(T); end;
function TS<T>.Q(const a: T): Integer; begin Result := SizeOf(T); end;
end.
