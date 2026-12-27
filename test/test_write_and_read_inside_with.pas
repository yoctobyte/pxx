{ the methods of a stream, not the console }
{$mode objfpc}{$H+}
uses Classes, SysUtils;
type TB = class FS: TStream; procedure P; property Stm: TStream read FS; end; TC = class FB: TB; function G: TStream; procedure Q; end;
 TL = class procedure Write(x: Integer); procedure Read(x: Integer); procedure Exit; procedure Insert(x: Integer); procedure Delete(i: Integer); function Copy(x: Integer): Integer; function Length: Integer; procedure Inc; procedure Str(x: Integer); procedure WriteLn; end;
procedure TL.Write(x: Integer); begin System.WriteLn('W', x); end; procedure TL.Read(x: Integer); begin System.WriteLn('R', x); end; procedure TL.Exit; begin System.WriteLn('E'); end;
procedure TL.Insert(x: Integer); begin System.WriteLn('I', x); end; procedure TL.Delete(i: Integer); begin System.WriteLn('D', i); end; function TL.Copy(x: Integer): Integer; begin Result := x * 2; end; function TL.Length: Integer; begin Result := 77; end;
procedure TL.Inc; begin System.WriteLn('inc'); end; procedure TL.Str(x: Integer); begin System.WriteLn('S', x); end; procedure TL.WriteLn; begin System.WriteLn('WL'); end;
procedure TB.P; var v: LongInt; begin v := 65; with FS do begin Write(v, SizeOf(v)); end; with Stm do begin Write(v, 4); Position := 0; Read(v, 4); end; end;
function TC.G: TStream; begin Result := FB.FS; end;
procedure TC.Q; var v: LongInt; begin v := 66; with G do Write(v, 4); with FB do with FS do begin Write(v, 4); Seek(0, soBeginning); v := 0; Read(v, 4); end; System.WriteLn(v); end;
var b: TB; c: TC; l: TL; m: TMemoryStream; i: Integer;
begin b := TB.Create; b.FS := TMemoryStream.Create; b.P; WriteLn(b.FS.Size); c := TC.Create; c.FB := b; c.Q; WriteLn(b.FS.Size); m := TMemoryStream.Create; i := 3; with m do begin Write(i, 4); WriteLn(Size); end; with b.FS do begin Write(i, 4); WriteLn(Position); end;
 l := TL.Create; with l do begin Write(1); Read(2); Insert(3); Delete(4); System.WriteLn(Length); Str(6); WriteLn; end; end.
