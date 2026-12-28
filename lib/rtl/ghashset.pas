{ SPDX-License-Identifier: Zlib }
unit ghashset;
{ A hash set; of fcl-stl by its interface. THash.hash(value, n) gives a number
  below n, a power of two; values are compared with `=`. The caller frees an
  iterator. feature-p-fcl-stl-units }
{$mode objfpc}{$H+}
interface

uses gvector;

const
  baseFDataSize = 8;

type
  generic THashSetIterator<T, TTable> = class
  public
  type
    TLHashSetIterator = specialize THashSetIterator<T, TTable>;
  var
    Fh, Fp: SizeUInt;
    FData: TTable;
    FAhead: Boolean;
    function Next: Boolean;
    function MoveNext: Boolean;
    function GetData: T;
    function GetEnumerator: TLHashSetIterator; inline;
    property Data: T read GetData;
    property Current: T read GetData;
  end;

  generic THashSet<T, Thash> = class
  private
  type
    TContainer = specialize TVector<T>;
    TTable = specialize TVector<TContainer>;
  var
    FData: TTable;
    FDataSize: SizeUInt;
    procedure FillTable(n: SizeUInt);
    procedure EnlargeTable;
    function Locate(const value: T; out b: TContainer; out at: SizeUInt): Boolean;
  public
  type
    TIterator = specialize THashSetIterator<T, TTable>;
    constructor create;
    destructor destroy; override;
    procedure insert(value: T);
    function contains(value: T): Boolean;
    function size: SizeUInt; inline;
    procedure delete(value: T);
    function IsEmpty: Boolean; inline;
    function GetEnumerator: TIterator;
    function Iterator: TIterator;
  end;

implementation

function THashSetIterator.Next: Boolean;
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

function THashSetIterator.MoveNext: Boolean;
begin
  if FAhead then
  begin
    FAhead := False;
    if Fh >= FData.Size then Exit(False);
    Exit(True);
  end;
  Result := Next;
end;

function THashSetIterator.GetData: T;
begin
  Result := FData[Fh][Fp];
end;

function THashSetIterator.GetEnumerator: TLHashSetIterator;
begin
  Result := Self;
end;

procedure THashSet.FillTable(n: SizeUInt);
begin
  FData := TTable.Create;
  FData.Reserve(n);
  while n > 0 do
  begin
    FData.PushBack(TContainer.Create);
    Dec(n);
  end;
end;

constructor THashSet.create;
begin
  inherited Create;
  FDataSize := 0;
  FillTable(baseFDataSize);
end;

destructor THashSet.destroy;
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

procedure THashSet.EnlargeTable;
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
      FData[Thash.hash(b[j], n)].PushBack(b[j]);
      Inc(j);
    end;
    b.Free;
    Inc(i);
  end;
  old.Free;
end;

function THashSet.Locate(const value: T; out b: TContainer; out at: SizeUInt): Boolean;
begin
  b := FData[Thash.hash(value, FData.Size)];
  at := 0;
  while at < b.Size do
  begin
    if b.Mutable[at]^ = value then Exit(True);
    Inc(at);
  end;
  Result := False;
end;

procedure THashSet.insert(value: T);
var b: TContainer; at: SizeUInt;
begin
  if Locate(value, b, at) then Exit;
  if FDataSize >= FData.Size then
  begin
    EnlargeTable;
    b := FData[Thash.hash(value, FData.Size)];
  end;
  b.PushBack(value);
  Inc(FDataSize);
end;

function THashSet.contains(value: T): Boolean;
var b: TContainer; at: SizeUInt;
begin
  Result := Locate(value, b, at);
end;

function THashSet.size: SizeUInt;
begin
  Result := FDataSize;
end;

function THashSet.IsEmpty: Boolean;
begin
  Result := FDataSize = 0;
end;

procedure THashSet.delete(value: T);
var b: TContainer; at: SizeUInt;
begin
  if not Locate(value, b, at) then Exit;
  if at + 1 < b.Size then b[at] := b.Back;
  b.PopBack;
  Dec(FDataSize);
end;

function THashSet.Iterator: TIterator;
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

function THashSet.GetEnumerator: TIterator;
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
