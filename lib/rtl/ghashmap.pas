{ SPDX-License-Identifier: Zlib }
unit ghashmap;
{ A hash map; of fcl-stl by its interface. THash.hash(key, n) gives a number
  below n, a power of two; keys are compared with `=`. The caller frees an
  iterator; Iterator of an empty map is nil. feature-p-fcl-stl-units }
{$mode objfpc}{$H+}
interface

uses gvector;

const
  baseFDataSize = 8;

type
  generic THashmapIterator<TKey, TValue, T, TTable> = class
  public
  type
    PValue = ^TValue;
    TIntIterator = specialize THashmapIterator<TKey, TValue, T, TTable>;
  var
    Fh, Fp: SizeUInt;         { the bucket, the place in it }
    FData: TTable;
    FAhead: Boolean;          { a for-in over the map: here, not after it }
    function Next: Boolean;
    function MoveNext: Boolean;
    function Prev: Boolean;
    function GetData: T; inline;
    function GetKey: TKey; inline;
    function GetValue: TValue; inline;
    function GetMutable: PValue; inline;
    procedure SetValue(value: TValue); inline;
    function GetEnumerator: TIntIterator; inline;
    property Data: T read GetData;
    property Key: TKey read GetKey;
    property Value: TValue read GetValue write SetValue;
    property MutableValue: PValue read GetMutable;
    property Current: T read GetData;
  end;

  generic THashmap<TKey, TValue, Thash> = class
  public
  type
    TPair = record
      Value: TValue;
      Key: TKey;
    end;
  private
  type
    TContainer = specialize TVector<TPair>;
    TTable = specialize TVector<TContainer>;
  var
    FData: TTable;
    FDataSize: SizeUInt;
    procedure FillTable(n: SizeUInt);
    procedure EnlargeTable;
    function Locate(const key: TKey; out b: TContainer; out at: SizeUInt): Boolean;
  public
  type
    TIterator = specialize THashmapIterator<TKey, TValue, TPair, TTable>;
    constructor Create;
    destructor Destroy; override;
    procedure insert(key: TKey; value: TValue);
    function contains(key: TKey): Boolean;
    function Size: SizeUInt; inline;
    procedure delete(key: TKey);
    procedure erase(iter: TIterator);
    function IsEmpty: Boolean; inline;
    function GetData(key: TKey): TValue;
    function GetValue(key: TKey; out value: TValue): Boolean;
    function Iterator: TIterator;
    function GetEnumerator: TIterator;
    property Items[i: TKey]: TValue read GetData write insert; default;
  end;

implementation

function THashmapIterator.Next: Boolean;
var h: SizeUInt;
begin
  if Fp + 1 < FData[Fh].Size then
  begin
    Inc(Fp);
    Exit(True);
  end;
  h := Fh + 1;
  while (h < FData.Size) and (FData[h].Size = 0) do Inc(h);
  Result := h < FData.Size;
  if Result then begin Fh := h; Fp := 0; end;
end;

function THashmapIterator.Prev: Boolean;
var h: SizeUInt;
begin
  if Fp > 0 then
  begin
    Dec(Fp);
    Exit(True);
  end;
  h := Fh;
  while (h > 0) and (FData[h - 1].Size = 0) do Dec(h);
  Result := h > 0;
  if Result then begin Fh := h - 1; Fp := FData[Fh].Size - 1; end;
end;

function THashmapIterator.MoveNext: Boolean;
begin
  if FAhead then
  begin
    FAhead := False;
    if (Fh < FData.Size) and (FData[Fh].Size > 0) then Exit(True);
    if Fh >= FData.Size then Exit(False);
  end;
  Result := Next;
end;

function THashmapIterator.GetData: T;
begin
  Result := FData[Fh][Fp];
end;

function THashmapIterator.GetKey: TKey;
begin
  Result := FData[Fh].Mutable[Fp]^.Key;
end;

function THashmapIterator.GetValue: TValue;
begin
  Result := FData[Fh].Mutable[Fp]^.Value;
end;

function THashmapIterator.GetMutable: PValue;
begin
  Result := @FData[Fh].Mutable[Fp]^.Value;
end;

procedure THashmapIterator.SetValue(value: TValue);
begin
  FData[Fh].Mutable[Fp]^.Value := value;
end;

function THashmapIterator.GetEnumerator: TIntIterator;
begin
  Result := Self;
end;

procedure THashmap.FillTable(n: SizeUInt);
begin
  FData := TTable.Create;
  FData.Reserve(n);
  while n > 0 do
  begin
    FData.PushBack(TContainer.Create);
    Dec(n);
  end;
end;

constructor THashmap.Create;
begin
  inherited Create;
  FDataSize := 0;
  FillTable(baseFDataSize);
end;

destructor THashmap.Destroy;
var i: SizeUInt;
begin
  i := FData.Size;
  while i > 0 do
  begin
    Dec(i);
    FData[i].Free;
  end;
  FData.Free;
  inherited Destroy;
end;

procedure THashmap.EnlargeTable;
var old: TTable; i, j, n: SizeUInt; b: TContainer;
begin
  old := FData;
  n := old.Size * 2;
  FillTable(n);
  i := 0;
  while i < old.Size do
  begin
    b := old[i];
    j := 0;
    while j < b.Size do
    begin
      FData[Thash.hash(b.Mutable[j]^.Key, n)].PushBack(b[j]);
      Inc(j);
    end;
    b.Free;
    Inc(i);
  end;
  old.Free;
end;

function THashmap.Locate(const key: TKey; out b: TContainer; out at: SizeUInt): Boolean;
begin
  b := FData[Thash.hash(key, FData.Size)];
  at := 0;
  while at < b.Size do
  begin
    if b.Mutable[at]^.Key = key then Exit(True);
    Inc(at);
  end;
  Result := False;
end;

procedure THashmap.insert(key: TKey; value: TValue);
var b: TContainer; at: SizeUInt; p: TPair;
begin
  if Locate(key, b, at) then
  begin
    b.Mutable[at]^.Value := value;
    Exit;
  end;
  p.Key := key;
  p.Value := value;
  if FDataSize >= FData.Size then
  begin
    EnlargeTable;
    b := FData[Thash.hash(key, FData.Size)];
  end;
  b.PushBack(p);
  Inc(FDataSize);
end;

function THashmap.contains(key: TKey): Boolean;
var b: TContainer; at: SizeUInt;
begin
  Result := Locate(key, b, at);
end;

function THashmap.Size: SizeUInt;
begin
  Result := FDataSize;
end;

function THashmap.IsEmpty: Boolean;
begin
  Result := FDataSize = 0;
end;

procedure THashmap.delete(key: TKey);
var b: TContainer; at: SizeUInt;
begin
  if not Locate(key, b, at) then Exit;
  if at + 1 < b.Size then b[at] := b.Back;
  b.PopBack;
  Dec(FDataSize);
end;

procedure THashmap.erase(iter: TIterator);
var b: TContainer;
begin
  b := FData[iter.Fh];
  if iter.Fp + 1 < b.Size then b[iter.Fp] := b.Back;
  b.PopBack;
  Dec(FDataSize);
end;

function THashmap.GetData(key: TKey): TValue;
var b: TContainer; at: SizeUInt;
begin
  if Locate(key, b, at) then Result := b.Mutable[at]^.Value
  else Result := Default(TValue);
end;

function THashmap.GetValue(key: TKey; out value: TValue): Boolean;
var b: TContainer; at: SizeUInt;
begin
  Result := Locate(key, b, at);
  if Result then value := b.Mutable[at]^.Value;
end;

function THashmap.Iterator: TIterator;
var h: SizeUInt;
begin
  if FDataSize = 0 then Exit(nil);
  h := 0;
  while FData[h].Size = 0 do Inc(h);
  Result := TIterator.Create;
  Result.Fh := h;
  Result.Fp := 0;
  Result.FData := FData;
end;

function THashmap.GetEnumerator: TIterator;
begin
  Result := Iterator;
  if Result = nil then
  begin
    Result := TIterator.Create;
    Result.FData := FData;
    Result.Fh := FData.Size;
  end;
  Result.FAhead := True;
end;

end.
