{ a variable, a result, an element }
{$mode objfpc}{$H+}
uses Classes;
type IL = interface function GetEnumerator: TStringsEnumerator; procedure Put(const s: string); end;
TL = class(TInterfacedObject, IL) F: TStringList; constructor Create; destructor Destroy; override; function GetEnumerator: TStringsEnumerator; procedure Put(const s: string); end;
constructor TL.Create; begin F := TStringList.Create; end; destructor TL.Destroy; begin F.Free; WriteLn('~'); inherited; end;
function TL.GetEnumerator: TStringsEnumerator; begin Result := F.GetEnumerator; end; procedure TL.Put(const s: string); begin F.Add(s); end;
function Mk: IL; begin Result := TL.Create; Result.Put('a'); Result.Put('b'); end;
procedure Go; var s: string; l: IL; a: array[0..1] of IL; begin l := Mk; for s in l do Write(s); for s in Mk do Write(s); a[1] := l; for s in a[1] do Write(s); WriteLn; end;
begin Go; end.
