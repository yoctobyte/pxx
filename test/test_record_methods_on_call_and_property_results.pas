{ Mk.Has(x), b[1].Has(x). }
{$mode delphi}
type TT = record Id: Integer; Title: string; Tags: TArray<string>; function Has(const s: string): Boolean; function N: Integer; end;
 TB = class F: array of TT; function G(i: Integer): TT; property T[i: Integer]: TT read G; default; property O: TT index 0 read G; end;
function TT.Has(const s: string): Boolean; var x: string; begin for x in Tags do if x = s then Exit(True); Result := False; end; function TT.N: Integer; begin Result := Id; end;
function TB.G(i: Integer): TT; begin Result := F[i]; end;
function Mk: TT; begin Result.Id := 7; Result.Title := 'mk'; Result.Tags := TArray<string>.Create('z'); end;
var b: TB; begin b := TB.Create; SetLength(b.F, 2); b.F[1].Id := 4; b.F[1].Title := 'q'; b.F[1].Tags := TArray<string>.Create('x', 'y');
 WriteLn(Mk.N, Mk.Has('z')); WriteLn(b.G(1).N, b.G(1).Has('y')); WriteLn(b.T[1].N); WriteLn(b.T[1].Has('y')); WriteLn(b[1].Has('y'), b[1].N); WriteLn(b.O.Has('y')); WriteLn(Length(b[1].Tags), b[1].Tags[1], b.T[1].Title); end.
