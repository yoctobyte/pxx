unit genericmap1;
{$mode delphi}{$H+}
interface
uses Classes, SysUtils, Generics.Collections;
type
  TNm = (naA, naB, naC);
  TMap = class
    FD: TDictionary<String, TNm>;
    constructor Create;
    function Find(const s: string): Integer;
  end;
implementation
constructor TMap.Create; begin FD := TDictionary<String, TNm>.Create; FD.Add('b', naB); FD.Add('c', naC); end;
function TMap.Find(const s: string): Integer; var n: TNm; begin if FD.TryGetValue(s, n) then Result := Ord(n) else Result := -1; end;
end.
