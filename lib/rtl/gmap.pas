{ SPDX-License-Identifier: Zlib }
unit gmap;
{ An ordered map over gset; of fcl-stl by its interface. TCompare.c orders the
  keys. The caller frees an iterator. feature-p-fcl-stl-units }
{$mode objfpc}{$H+}
interface

uses gset;

type
  generic TMapCompare<TPair, TKeyCompare> = class
    class function c(a, b: TPair): Boolean;
  end;

  generic TMapIterator<TKey, TValue, TPair, TNode> = class
  public
  type
    PNode = ^TNode;
    PValue = ^TValue;
    TLMapIterator = specialize TMapIterator<TKey, TValue, TPair, TNode>;
  var
    FNode, FAhead: PNode;      { FAhead: where a for-in over the map starts }
    function GetData: TPair; inline;
    function GetKey: TKey; inline;
    function GetValue: TValue; inline;
    function GetMutable: PValue; inline;
    procedure SetValue(value: TValue); inline;
    function MoveNext: Boolean;
    function Next: Boolean;
    function Prev: Boolean;
    function GetEnumerator: TLMapIterator; inline;
    property Data: TPair read GetData;
    property Key: TKey read GetKey;
    property Value: TValue read GetValue write SetValue;
    property MutableValue: PValue read GetMutable;
    property Current: TPair read GetData;
  end;

  generic TMap<TKey, TValue, TCompare> = class
  public
  type
    TPair = record
      Value: TValue;
      Key: TKey;
    end;
    TMCompare = specialize TMapCompare<TPair, TCompare>;
    TMSet = specialize TSet<TPair, TMCompare>;
    TIterator = specialize TMapIterator<TKey, TValue, TPair, TMSet.Node>;
    PTValue = ^TValue;
    PTPair = ^TPair;
  private
  var
    FSet: TMSet;
    function Iter(n: TMSet.PNode): TIterator;
    function PairOf(const key: TKey): TPair;
  public
    constructor Create;
    destructor Destroy; override;
    function Find(key: TKey): TIterator;
    function FindLess(key: TKey): TIterator;
    function FindLessEqual(key: TKey): TIterator;
    function FindGreater(key: TKey): TIterator;
    function FindGreaterEqual(key: TKey): TIterator;
    function GetValue(key: TKey): TValue;
    function TryGetValue(key: TKey; out Value: TValue): Boolean;
    procedure Insert(key: TKey; value: TValue);
    function InsertAndGetIterator(key: TKey; value: TValue): TIterator;
    function Min: TIterator;
    function Max: TIterator;
    procedure Delete(key: TKey);
    function Size: SizeUInt;
    function IsEmpty: Boolean;
    function GetEnumerator: TIterator;
    property Items[i: TKey]: TValue read GetValue write Insert; default;
  end;

implementation

class function TMapCompare.c(a, b: TPair): Boolean;
begin
  Result := TKeyCompare.c(a.Key, b.Key);
end;

function TMapIterator.GetData: TPair;
begin
  Result := FNode^.Data;
end;

function TMapIterator.GetKey: TKey;
begin
  Result := FNode^.Data.Key;
end;

function TMapIterator.GetValue: TValue;
begin
  Result := FNode^.Data.Value;
end;

function TMapIterator.GetMutable: PValue;
begin
  Result := @FNode^.Data.Value;
end;

procedure TMapIterator.SetValue(value: TValue);
begin
  FNode^.Data.Value := value;
end;

function TMapIterator.Next: Boolean;
var n: PNode;
begin
  Result := False;
  if FNode = nil then Exit;
  n := FNode;
  if n^.Right <> nil then
  begin
    n := n^.Right;
    while n^.Left <> nil do n := n^.Left;
  end
  else
  begin
    while (n^.Parent <> nil) and (n^.Parent^.Right = n) do n := n^.Parent;
    n := n^.Parent;
    if n = nil then Exit;
  end;
  FNode := n;
  Result := True;
end;

function TMapIterator.Prev: Boolean;
var n: PNode;
begin
  Result := False;
  if FNode = nil then Exit;
  n := FNode;
  if n^.Left <> nil then
  begin
    n := n^.Left;
    while n^.Right <> nil do n := n^.Right;
  end
  else
  begin
    while (n^.Parent <> nil) and (n^.Parent^.Left = n) do n := n^.Parent;
    n := n^.Parent;
    if n = nil then Exit;
  end;
  FNode := n;
  Result := True;
end;

function TMapIterator.MoveNext: Boolean;
begin
  if FAhead <> nil then
  begin
    FNode := FAhead;
    FAhead := nil;
    Exit(True);
  end;
  Result := Next;
end;

function TMapIterator.GetEnumerator: TLMapIterator;
begin
  Result := Self;
end;

constructor TMap.Create;
begin
  inherited Create;
  FSet := TMSet.Create;
end;

destructor TMap.Destroy;
begin
  FSet.Free;
  inherited Destroy;
end;

function TMap.PairOf(const key: TKey): TPair;
begin
  Result := Default(TPair);
  Result.Key := key;
end;

function TMap.Iter(n: TMSet.PNode): TIterator;
begin
  if n = nil then Exit(nil);
  Result := TIterator.Create;
  Result.FNode := n;
end;

function TMap.Find(key: TKey): TIterator;
begin
  Result := Iter(FSet.NFind(PairOf(key)));
end;

function TMap.FindLess(key: TKey): TIterator;
begin
  Result := Iter(FSet.NFindLess(PairOf(key)));
end;

function TMap.FindLessEqual(key: TKey): TIterator;
begin
  Result := Iter(FSet.NFindLessEqual(PairOf(key)));
end;

function TMap.FindGreater(key: TKey): TIterator;
begin
  Result := Iter(FSet.NFindGreater(PairOf(key)));
end;

function TMap.FindGreaterEqual(key: TKey): TIterator;
begin
  Result := Iter(FSet.NFindGreaterEqual(PairOf(key)));
end;

function TMap.GetValue(key: TKey): TValue;
begin
  Result := FSet.NFind(PairOf(key))^.Data.Value;
end;

function TMap.TryGetValue(key: TKey; out Value: TValue): Boolean;
var n: TMSet.PNode;
begin
  n := FSet.NFind(PairOf(key));
  Result := n <> nil;
  if Result then Value := n^.Data.Value;
end;

procedure TMap.Insert(key: TKey; value: TValue);
begin
  FSet.NInsert(PairOf(key))^.Data.Value := value;
end;

function TMap.InsertAndGetIterator(key: TKey; value: TValue): TIterator;
begin
  Result := Iter(FSet.NInsert(PairOf(key)));
  Result.FNode^.Data.Value := value;
end;

function TMap.Min: TIterator;
begin
  Result := Iter(FSet.NMin);
end;

function TMap.Max: TIterator;
begin
  Result := Iter(FSet.NMax);
end;

procedure TMap.Delete(key: TKey);
begin
  FSet.Delete(PairOf(key));
end;

function TMap.Size: SizeUInt;
begin
  Result := FSet.Size;
end;

function TMap.IsEmpty: Boolean;
begin
  Result := FSet.IsEmpty;
end;

function TMap.GetEnumerator: TIterator;
begin
  Result := TIterator.Create;
  Result.FAhead := FSet.NMin;
end;

end.
