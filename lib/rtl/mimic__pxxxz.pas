{ SPDX-License-Identifier: 0BSD }
unit mimic__pxxxz;
{ xz.pas for the Python module lzma: bytes in, bytes out. }

interface

uses xz, pylib;

type
  Packer = class
    Enc: TXzEncoder;
    constructor Create(format, check, level: Int64; extreme, first: Boolean; dict, props: Int64);
    destructor Destroy; override;
    function add(const data: Variant): TPyBytes;
    function finish: TPyBytes;
  end;

  Unpacker = class
    Dec: TXzDecoder;
    constructor Create(format, props, dict, limit: Int64);
    destructor Destroy; override;
    { up to limit bytes, all there is when it is negative }
    function add(const data: Variant; limit: Int64): TPyBytes;
    function more: Boolean;       { can it go on without new input? }
    function ended: Boolean;
    function failed: Int64;       { XZE_.. }
    function check: Int64;
    function rest: TPyBytes;
  private
    FMore: Boolean;
  end;

implementation

function Taken(const a: TXzBytes; n: Integer): TPyBytes;
begin
  Result := TPyBytes.Create(n);
  if n > 0 then Move(a[0], Result.FData^, n);
end;

constructor Packer.Create(format, check, level: Int64; extreme, first: Boolean; dict, props: Int64);
begin
  Enc := TXzEncoder.Create(Integer(format), Integer(check), Integer(level), extreme, first, Integer(dict), Integer(props));
end;

destructor Packer.Destroy;
begin
  Enc.Free;
  inherited Destroy;
end;

function Packer.add(const data: Variant): TPyBytes;
var b: TPyBytes;
begin
  b := bytes(data);
  Enc.OutLen := 0;
  Enc.Add(b.FData, b.FLen);
  Result := Taken(Enc.Output, Enc.OutLen);
  PXXObjRelease(Pointer(b));
end;

function Packer.finish: TPyBytes;
begin
  Enc.OutLen := 0;
  Enc.Finish;
  Result := Taken(Enc.Output, Enc.OutLen);
end;

constructor Unpacker.Create(format, props, dict, limit: Int64);
begin
  Dec := TXzDecoder.Create(Integer(format), Integer(props), LongWord(dict));
  Dec.MemLimit := limit;
end;

destructor Unpacker.Destroy;
begin
  Dec.Free;
  inherited Destroy;
end;

function Unpacker.add(const data: Variant; limit: Int64): TPyBytes;
var b: TPyBytes;
begin
  b := bytes(data);
  Dec.OutLen := 0;
  if b.FLen > 0 then Dec.Feed(b.FData, b.FLen);
  PXXObjRelease(Pointer(b));
  if limit > $7FFFFFF0 then limit := -1;
  FMore := Dec.Run(Integer(limit));
  Result := Taken(Dec.Output, Dec.OutLen);
end;

function Unpacker.more: Boolean;
begin
  Result := FMore;
end;

function Unpacker.ended: Boolean;
begin
  Result := Dec.Eof;
end;

function Unpacker.failed: Int64;
begin
  Result := Dec.Error;
end;

function Unpacker.check: Int64;
begin
  Result := Dec.CheckKind;
end;

function Unpacker.rest: TPyBytes;
var i: Integer;
begin
  Result := TPyBytes.Create(Dec.RestLen);
  for i := 0 to Result.FLen - 1 do PByte(Result.FData)[i] := Dec.RestByte(i);
end;

end.
