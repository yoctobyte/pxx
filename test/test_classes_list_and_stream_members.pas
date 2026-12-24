{$mode objfpc}{$H+}{$I+}
{ TList, TStream, TMemoryStream, TStrings members; Abort; EInOutError.ErrorCode }
uses SysUtils, Classes;
function Cmp(a, b: Pointer): Integer; begin Result := PtrInt(a) - PtrInt(b); end;
function CmpS(l: TStringList; a, b: Integer): Integer; begin Result := Length(l[a]) - Length(l[b]); if Result = 0 then Result := CompareStr(l[a], l[b]); end;
procedure Show(l: TList); var i: Integer; begin for i := 0 to l.Count - 1 do Write(PtrInt(l[i]), ' '); WriteLn; end;
var l: TList; i: Integer; m, n: TMemoryStream; s, t: TStringList; f: Text; fn: string; b: Byte;
begin
  l := TList.Create;
  for i := 1 to 9 do l.Add(Pointer(PtrInt((i * 7) mod 10)));
  Show(l); l.Sort(@Cmp); Show(l); l.Exchange(0, 8); l.Move(1, 5); Show(l); l.Move(6, 0); Show(l);
  WriteLn(PtrInt(l.First), PtrInt(l.Last), PtrInt(l.Extract(Pointer(5))), l.Extract(Pointer(77)) = nil, l.Count);
  l[2] := nil; l.Pack; Show(l); l.Capacity := 50; WriteLn(l.Capacity, ' ', l.Count);
  try l.Exchange(0, 99); except on e: EListError do WriteLn('EListError'); end;
  l.Free;
  m := TMemoryStream.Create; m.WriteByte(200); m.WriteWord(50000); m.WriteDWord(4000000000); m.WriteQWord(12345678901234); m.WriteAnsiString('hey'); m.WriteAnsiString('');
  WriteLn(m.Size); m.Position := 0; WriteLn(m.ReadByte, ' ', m.ReadWord, ' ', m.ReadDWord, ' ', m.ReadQWord, ' ', m.ReadAnsiString, '|', m.ReadAnsiString, '|');
  try m.ReadBuffer(b, 1); except on e: EReadError do WriteLn('EReadError'); end;
  n := TMemoryStream.Create; n.WriteByte(1); WriteLn(n.CopyFrom(m, 0), ' ', n.Size); n.LoadFromStream(m); WriteLn(n.Size, ' ', n.Position);
  fn := ParamStr(0) + '.tmp'; n.SaveToFile(fn); n.Clear; n.LoadFromFile(fn); WriteLn(n.Size, ' ', n.ReadByte); m.Free;
  s := TStringList.Create; s.Append('ccc'); s.Append('a'); s.AddPair('k', 'v').Append('bb'); s.Move(0, 3); s.Exchange(0, 1); WriteLn(s.CommaText);
  s.CustomSort(@CmpS); WriteLn(s.CommaText); s.Objects[2] := s; WriteLn(s.IndexOfObject(s), s.IndexOfObject(n));
  s.BeginUpdate; s.EndUpdate; s.SaveToFile(fn); t := TStringList.Create; t.LoadFromFile(fn); WriteLn(t.Equals(s), t.Count); t.Add('z'); WriteLn(t.Equals(s)); t.Free; s.Free; n.Free;
  DeleteFile(fn);
  try AssignFile(f, '/nonexistent/x'); Reset(f); except on e: EInOutError do WriteLn('EInOutError ', e.ErrorCode); end;
  try Abort; except on e: EAbort do WriteLn(e.ClassName, ' ', e.Message); end;
end.
