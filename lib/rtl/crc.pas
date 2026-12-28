{ SPDX-License-Identifier: Zlib }
unit crc;
{ CRC-32 and CRC-64 (Jones) under the names of FPC's unit; its CRC-128 is not
  here. feature-p-hash-and-uri-units }
{$mode objfpc}{$H+}
interface

{ the crc of nothing is what buf = nil gives; feed the last result back in }
function crc32(crc: LongWord; buf: PByte; len: LongWord): LongWord;
function get_crc32_table: PLongWord;
function get_crc_table: PLongWord;
function crc64(crc: QWord; buf: PByte; len: LongWord): QWord;
function get_crc64_table: PQWord;

implementation

var
  T32: array[0..255] of LongWord;
  T64: array[0..255] of QWord;

function crc32(crc: LongWord; buf: PByte; len: LongWord): LongWord;
begin
  if buf = nil then Exit(0);
  Result := not crc;
  while len > 0 do
  begin
    Result := T32[(Result xor buf^) and 255] xor (Result shr 8);
    Inc(buf);
    Dec(len);
  end;
  Result := not Result;
end;

function crc64(crc: QWord; buf: PByte; len: LongWord): QWord;
begin
  if buf = nil then Exit(not QWord(0));
  Result := crc;
  while len > 0 do
  begin
    Result := T64[(Result xor buf^) and 255] xor (Result shr 8);
    Inc(buf);
    Dec(len);
  end;
end;

function get_crc32_table: PLongWord;
begin
  Result := @T32[0];
end;

function get_crc_table: PLongWord;
begin
  Result := @T32[0];
end;

function get_crc64_table: PQWord;
begin
  Result := @T64[0];
end;

procedure MakeTables;
var i, k: Integer; a: LongWord; b: QWord;
begin
  for i := 0 to 255 do
  begin
    a := i;
    b := i;
    for k := 1 to 8 do
    begin
      if (a and 1) <> 0 then a := (a shr 1) xor LongWord($EDB88320) else a := a shr 1;
      if (b and 1) <> 0 then b := (b shr 1) xor QWord($95AC9329AC4BC9B5) else b := b shr 1;
    end;
    T32[i] := a;
    T64[i] := b;
  end;
end;

initialization
  MakeTables;
end.
