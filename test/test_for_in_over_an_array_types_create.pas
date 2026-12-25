{ for s in TArray<string>.Create(...) }
{$mode delphi}
type TO1 = class end;
procedure W(const a: TArray<string>); begin WriteLn(Length(a), a[High(a)]); end;
var k: string; i: Integer; a: TArray<string>;
begin a := TArray<string>.Create('p', 'q'); W(a); W(TArray<string>.Create('x', 'yy')); for k in TArray<string>.Create('x', 'yy') do WriteLn(k); for i in TArray<Integer>.Create(1, 2) do WriteLn(i); WriteLn(Length(TArray<Integer>.Create(4, 5, 6))); end.
