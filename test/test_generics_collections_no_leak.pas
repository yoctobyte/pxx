{$mode delphi}
uses SysUtils, Generics.Collections;
var i, j: Integer; l: TList<string>; d: TDictionary<string, string>; q: TQueue<string>; a, b: PtrUInt; s: string;
function Rss: PtrUInt; var f: Text; x, y: PtrUInt; begin Assign(f, '/proc/self/statm'); Reset(f); Read(f, x, y); Close(f); Result := y; end;
begin
  a := 0;
  for i := 1 to 400 do
  begin
    l := TList<string>.Create; d := TDictionary<string, string>.Create; q := TQueue<string>.Create;
    for j := 1 to 200 do begin s := 'item number ' + IntToStr(j); l.Add(s); d.AddOrSetValue(s, s + 'v'); q.Enqueue(s); if j mod 3 = 0 then begin q.Dequeue; l.Delete(0); d.Remove(s); end; end;
    for s in d.Values do j := j + Length(s); l.Sort; l.Reverse;
    l.Free; d.Free; q.Free;
    if i = 100 then a := Rss;
  end;
  b := Rss; WriteLn(b <= a + 20);
end.
