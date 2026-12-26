{ Found by a batch of everyday programs. }
{$mode delphi}{$H+}
{$modeswitch advancedrecords}
uses SysUtils, Classes;
type
  TBytesReader = record
  private FData: TBytes; FPos: Integer;
  public
    class function From(const A: array of Byte): TBytesReader; static;
    function ReadU8: Byte; function ReadU16BE: Word; function ReadU32LE: Cardinal; function ReadStr(N: Integer): string; function Eof: Boolean; inline;
  end;
  TPacket = packed record Kind: Byte; Len: Word; case Integer of 0: (A: array[0..3] of Byte); 1: (L: LongWord); 2: (S: Single); end;
  PPacket = ^TPacket;
class function TBytesReader.From(const A: array of Byte): TBytesReader;
begin SetLength(Result.FData, Length(A)); if Length(A) > 0 then Move(A[0], Result.FData[0], Length(A)); Result.FPos := 0; end;
function TBytesReader.ReadU8: Byte; begin if Eof then raise EReadError.Create('eof at ' + IntToStr(FPos)); Result := FData[FPos]; Inc(FPos); end;
function TBytesReader.ReadU16BE: Word; begin Result := ReadU8 shl 8; Result := Result or ReadU8; end;
function TBytesReader.ReadU32LE: Cardinal; begin Move(FData[FPos], Result, 4); Inc(FPos, 4); end;
function TBytesReader.ReadStr(N: Integer): string; begin SetString(Result, PAnsiChar(@FData[FPos]), N); Inc(FPos, N); end;
function TBytesReader.Eof: Boolean; begin Result := FPos >= Length(FData); end;
var R: TBytesReader; P: TPacket; PP: PPacket; B: TBytes; M: TMemoryStream; W: Word;
begin
  R := TBytesReader.From([1, $12, $34, $78, $56, $34, $12, Ord('h'), Ord('i')]);
  WriteLn(R.ReadU8, ' ', IntToHex(R.ReadU16BE, 4), ' ', IntToHex(R.ReadU32LE, 8), ' ', R.ReadStr(2), ' ', R.Eof);
  try R.ReadU8; except on E: EReadError do WriteLn(E.Message); end;
  FillChar(P, SizeOf(P), 0); P.Kind := 7; P.Len := $0102; P.L := $3F800000; WriteLn(SizeOf(P), ' ', P.S:0:1, ' ', P.A[3], ' ', P.A[2]);
  SetLength(B, SizeOf(P)); PPacket(@B[0])^ := P; WriteLn(B[0], B[1], B[2], ' ', B[High(B)]); PP := @B[0]; PP^.A[1] := 9; WriteLn(B[4], ' ', PP.Len);
  M := TMemoryStream.Create; M.Write(P, SizeOf(P)); W := 500; M.WriteBuffer(W, 2); M.Position := 1; M.ReadBuffer(W, 2); WriteLn(W, ' ', M.Size, ' ', PByte(M.Memory)[7]); M.Free;
  B := TEncoding.UTF8.GetBytes('h'#195#169); WriteLn(Length(B), ' ', B[1]); WriteLn(BytesOf('xyz')[2], ' ', StringOf(BytesOf('xyz')));
end.
