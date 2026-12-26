{ TCustomMemoryStream, Realloc, Capacity, TBytesStream and TStringStream. }
{$mode objfpc}{$H+}
uses SysUtils, Classes;
type
  TBig = class(TMemoryStream) Calls: Integer; protected function Realloc(var NewCapacity: PtrInt): Pointer; override; public property Capacity; end;
  TView = class(TCustomMemoryStream) constructor Create(p: Pointer; n: Integer); end;
function TBig.Realloc(var NewCapacity: PtrInt): Pointer; begin Inc(Calls); Result := inherited Realloc(NewCapacity); end;
constructor TView.Create(p: Pointer; n: Integer); begin inherited Create; SetPointer(p, n); end;
var b: TBig; v: TView; bs: TBytesStream; ss: TStringStream; a: TBytes; i: Integer; x: array[0..9] of Byte; ms: TMemoryStream; c: TCustomMemoryStream; w: Word; fn: string;
begin
  b := TBig.Create; b.Capacity := 100; WriteLn(b.Capacity >= 100, b.Size, b.Calls > 0); for i := 1 to 1000 do b.Write(i, 4); WriteLn(b.Size, ' ', b.Position, ' ', b.Capacity >= 4000); b.Seek(-8, soEnd); b.Read(i, 4); WriteLn(i, ' ', PLongInt(b.Memory)[999]);
  b.Size := 10; WriteLn(b.Size, b.Position); b.Position := 4; b.Read(w, 2); WriteLn(w); WriteLn(b.Read(x, 10), ' ', b.Read(x, 10)); b.Clear; WriteLn(b.Memory = nil, b.Size, b.Position, b.Capacity);
  for i := 0 to 9 do x[i] := i * 3; v := TView.Create(@x, 10); v.Position := 7; WriteLn(v.Read(w, 2), ' ', w); v.SaveToStream(b); WriteLn(b.Size, PByte(b.Memory)[9]);
  a := nil; SetLength(a, 4); a[0] := 65; a[3] := 68; bs := TBytesStream.Create(a); WriteLn(bs.Size, bs.Bytes[3], bs.Memory = Pointer(bs.Bytes)); bs.Position := 4; bs.Write(x[1], 3); WriteLn(bs.Size, Length(bs.Bytes) >= 7, bs.Bytes[6], Length(a)); c := bs; WriteLn(c is TMemoryStream);
  ss := TStringStream.Create('hello'); WriteLn(ss.DataString, ss.Position, ss is TBytesStream); ss.Seek(0, soEnd); ss.WriteString(' world'); WriteLn(ss.DataString, ss.Size); ss.Position := 6; WriteLn(ss.ReadString(5)); ss.Size := 5; WriteLn(ss.DataString);
  ms := TMemoryStream.Create; ms.LoadFromStream(ss); WriteLn(ms.Size, ms.Position, PChar(ms.Memory)[4]); ms.CopyFrom(ss, 0); WriteLn(ms.Size);
  fn := GetTempFileName; ms.SaveToFile(fn); ms.Clear; ms.LoadFromFile(fn); WriteLn(ms.Size); DeleteFile(fn);
  b.Free; v.Free; bs.Free; ss.Free; ms.Free; WriteLn(a[3], Length(a));
end.
