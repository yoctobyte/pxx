{$mode objfpc}{$H+}
unit thirdunituser2;
interface
uses thirdunitlist;
type generic TS<T> = class private type TC = specialize TV<T>; var D: TC; public constructor Create; destructor Destroy; override; procedure Push(x: T); function Size: Integer; end;
implementation
constructor TS.Create; begin D := TC.Create; end;
destructor TS.Destroy; begin D.Free; inherited; end;
procedure TS.Push(x: T); begin D.Push(x); end;
function TS.Size: Integer; begin Result := D.N; end;
end.
