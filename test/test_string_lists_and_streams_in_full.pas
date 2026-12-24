{$mode objfpc}{$H+}
{ TStrings and TStringList beyond the basics, streams }
uses SysUtils, Classes;
type TH = class(TPersistent) public n: Integer; procedure Ch(Sender: TObject); procedure Cg(Sender: TObject); function Fl(const s: string): Boolean; function Mp(const s: string): string; function Rd(const a, b: string): string; procedure Ea(const s: string); procedure Eb(const s: string; const i: Integer); end;
 TO1 = class s: string; constructor Create(const a: string); destructor Destroy; override; end;
constructor TO1.Create(const a: string); begin s := a; end;
destructor TO1.Destroy; begin Write('~', s, ' '); inherited; end;
procedure TH.Ch(Sender: TObject); begin Inc(n); end;
procedure TH.Cg(Sender: TObject); begin Inc(n, 100); end;
function TH.Fl(const s: string): Boolean; begin Result := Length(s) > 1; end;
function TH.Mp(const s: string): string; begin Result := '<' + s + '>'; end;
function TH.Rd(const a, b: string): string; begin Result := a + b; end;
procedure TH.Ea(const s: string); begin Write(s, ','); end;
procedure TH.Eb(const s: string; const i: Integer); begin Write(i, s, ','); end;
var l, m: TStringList; t: TStrings; h: TH; i: Integer; s, u: string; ms: TMemoryStream; b: TBytesStream; os: TOwnerStream; hs: THandleStream; f: TFileStream; a: array[0..3] of Char;
procedure E(k: Integer);
begin
  try
    case k of 0: s := l[99]; 1: l[-1] := 'x'; 2: l.Delete(50); 3: l.Insert(70, 'x'); 4: begin l.Sorted := True; l[0] := 'z' end; 5: begin l.Sorted := True; l.Insert(0, 'z') end; 6: begin l.Duplicates := dupError; l.Sorted := True; l.Add(l[0]) end; 7: WriteLn(l.Objects[12] = nil); 8: TFileStream.Create('/nonexist/zz', fmOpenRead); 9: TFileStream.Create('/nonexist/zz', fmCreate); 10: l.Assign(h) end; WriteLn('fine');
  except on x: Exception do WriteLn(k, ' ', x.ClassName, ' ', x.Message) end;
  l.Sorted := False;
end;
begin
  h := TH.Create; l := TStringList.Create; m := TStringList.Create;
  l.OnChange := @h.Ch; l.OnChanging := @h.Cg; l.Add('a'); l.Insert(0, 'bb'); l[0] := 'cc'; l.Delete(0); WriteLn(h.n); h.n := 0; l.Text := 'x'#10'yy'#13#10'zz'#13'w'; WriteLn(h.n, ' ', l.Count, l.CommaText); h.n := 0; l.BeginUpdate; l.Add('1'); l.Add('2'); l.EndUpdate; WriteLn(h.n); l.OnChange := nil; l.OnChanging := nil;
  l.AddStrings(['q', 'r']); l.AddText('s'#10't'); l.AddCommaText('u,"v w"'); l.AddDelimitedText('x;y z', ';', True); WriteLn(l.CommaText); m.SetStrings(['o', 'n', 'o']); WriteLn(TStrings(m).IndexOf('o', 1), m.LastIndexOf('o'), m.LastIndexOf('o', 1), m.LastIndexOf('zz')); m.AddStrings(l, True); WriteLn(m.Count, m.Equals(l)); m.InsertObject(1, 'obj', h); WriteLn(m.IndexOfObject(h));
  t := m.Filter(@h.Fl); WriteLn(t.ClassName, t.CommaText); t.Free; t := m.Slice(10); WriteLn(t.CommaText); t.Free; t := l.Map(@h.Mp); WriteLn(t.CommaText); t.Free; t := l.Reverse; WriteLn(t.CommaText); t.Free; WriteLn(l.Reduce(@h.Rd, '=')); l.ForEach(@h.Ea); l.ForEach(@h.Eb); WriteLn; WriteLn(l.Pop, l.Shift, l.Count); l.Fill('f', 1, -2); WriteLn(l.CommaText);
  l.Clear; l.Add('k=v'); l.Add('=e'); l.Add('none'); for i := 0 to 2 do begin l.GetNameValue(i, s, u); Write('[', s, '|', u, ']'); end; WriteLn(l.ExtractName('ab=c'), Length(l.ToStringArray), l.ToStringArray(1, 2)[1]);
  l.LineBreak := '|'; WriteLn(l.Text); l.SkipLastLineBreak := True; WriteLn(l.Text); l.Text := 'a|b'; WriteLn(l.Count); l.LineBreak := #10; l.AlwaysQuote := True; WriteLn(l.DelimitedText); l.AlwaysQuote := False; WriteLn(l.TrailingLineBreak);
  l.Clear; for i := 1 to 40 do l.Add(IntToStr(i * 7919 mod 101) + Chr(65 + i mod 26)); l.Sort; WriteLn(l.CommaText); l.Capacity := 100; WriteLn(l.Capacity, l.Count);
  for i := 0 to 10 do E(i);
  l.Clear; l.OwnsObjects := True; for i := 1 to 5 do l.AddObject('o' + IntToStr(i), TO1.Create(IntToStr(i))); l.Delete(1); l.Move(0, 2); WriteLn(l.CommaText); l.Clear; WriteLn; l.AddObject('z', TO1.Create('last')); l.Free; WriteLn;
  b := TBytesStream.Create(BytesOf('hello')); WriteLn(b.Size, b.Position, b.Bytes[1]); b.Position := 5; b.WriteByte(33); WriteLn(b.Size, Chr(b.Bytes[5])); os := TOwnerStream.Create(b); WriteLn(os.Source = b, os.SourceOwner); os.SourceOwner := True;
  f := TFileStream.Create(GetTempDir + 'pxx_lists_' + IntToStr(GetProcessID) + '.tmp', fmCreate); f.WriteAnsiString('abc'); hs := THandleStream.Create(f.Handle); hs.Position := 4; FillChar(a, SizeOf(a), '-'); WriteLn(hs.Read(a, 4), a[0], a[1], a[2], a[3], hs.Size); hs.Size := 5; WriteLn(f.Size); hs.Free; f.Free; DeleteFile(GetTempDir + 'pxx_lists_' + IntToStr(GetProcessID) + '.tmp');
end.
