{ SPDX-License-Identifier: Zlib }
unit nullstream;
{ A stream that keeps no data, only its size and position; of fpc by its
  interface. feature-p-buffered-text-and-null-streams }
{$mode objfpc}{$H+}
interface

uses Classes;

type
  ENullStreamError = class(EStreamError);

  TNullStream = class(THandleStream)
  private
    FPos, FLen: Int64;
  protected
    function GetSize: Int64; override;
    procedure SetSize(const AValue: Int64); override;
    function GetPosition: Int64; override;
    procedure SetPosition(const Pos: Int64); override;
    procedure InvalidSeek; override;
  public
    constructor Create;
    function Read(var Buffer; Count: LongInt): LongInt; override;
    function Write(const Buffer; Count: LongInt): LongInt; override;
    function Seek(const Offset: Int64; Origin: TSeekOrigin): Int64; override;
  end;

implementation

constructor TNullStream.Create;
begin
  inherited Create(-1);
  FPos := 0;
  FLen := 0;
end;

function TNullStream.GetSize: Int64;
begin
  Result := FLen;
end;

procedure TNullStream.SetSize(const AValue: Int64);
begin
  FLen := AValue;
  if FPos > FLen then FPos := FLen;
end;

function TNullStream.GetPosition: Int64;
begin
  Result := FPos;
end;

procedure TNullStream.SetPosition(const Pos: Int64);
begin
  Seek(Pos, soBeginning);
end;

procedure TNullStream.InvalidSeek;
begin
  raise ENullStreamError.Create('Cannot perform this operation on a NullStream.');
end;

function TNullStream.Read(var Buffer; Count: LongInt): LongInt;
begin
  if Count > FLen - FPos then Count := FLen - FPos;
  if Count < 0 then Count := 0;
  if Count > 0 then FillChar(Buffer, Count, 0);
  Inc(FPos, Count);
  Result := Count;
end;

function TNullStream.Write(const Buffer; Count: LongInt): LongInt;
begin
  Inc(FPos, Count);
  if FPos > FLen then FLen := FPos;
  Result := Count;
end;

function TNullStream.Seek(const Offset: Int64; Origin: TSeekOrigin): Int64;
var p: Int64;
begin
  case Origin of
    soBeginning: p := Offset;
    soCurrent: p := FPos + Offset;
  else
    p := FLen + Offset;
  end;
  if (p < 0) or (p > FLen) then InvalidSeek;
  FPos := p;
  Result := p;
end;

end.
