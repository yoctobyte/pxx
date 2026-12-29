{ SPDX-License-Identifier: Zlib }
unit StreamIO;
{ A stream as a text file, FPC's unit. feature-p-text-device-drivers }
{$mode objfpc}{$H+}
interface

uses Classes, SysUtils;

procedure AssignStream(var F: Text; Stream: TStream);
function GetStream(var F: TTextRec): TStream;

implementation

type
  PStream = ^TStream;

function GetStream(var F: TTextRec): TStream;
begin
  Result := PStream(@F.UserData)^;
end;

procedure StreamRead(var F: Text);
begin
  InOutRes := 0;
  try
    F.BufPos := 0;
    F.BufEnd := GetStream(F).Read(F.BufPtr^, F.BufSize);
  except
    InOutRes := 100;
  end;
end;

procedure StreamWrite(var F: Text);
begin
  InOutRes := 0;
  if F.BufPos <= 0 then Exit;
  try
    GetStream(F).WriteBuffer(F.BufPtr^, F.BufPos);
    F.BufPos := 0;
  except
    InOutRes := 101;
  end;
end;

procedure StreamNothing(var F: Text);
begin
  InOutRes := 0;
end;

procedure StreamOpen(var F: Text);
begin
  InOutRes := 0;
  F.BufPos := 0;
  F.BufEnd := 0;
  if F.Mode = fmInput then
  begin
    F.InOutFunc := @StreamRead;
    F.FlushFunc := @StreamNothing;
    Exit;
  end;
  F.InOutFunc := @StreamWrite;
  F.FlushFunc := @StreamWrite;
  if F.Mode = fmAppend then
  begin
    F.Mode := fmOutput;
    try
      GetStream(F).Seek(0, soFromEnd);
    except
      InOutRes := 156;
    end;
  end;
end;

procedure AssignStream(var F: Text; Stream: TStream);
var E: EInOutError;
begin
  if Stream = nil then
  begin
    E := EInOutError.Create('Can not assign file to Nil stream');
    E.ErrorCode := 6;
    raise E;
  end;
  Assign(F, '');
  F.OpenFunc := @StreamOpen;
  F.CloseFunc := @StreamNothing;
  PStream(@F.UserData)^ := Stream;
end;

end.
