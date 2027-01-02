{ SPDX-License-Identifier: Zlib }
unit fgl;
{ The generic containers of FPC's `fgl`: TFPGList, TFPGObjectList,
  TFPGInterfacedObjectList, TFPGMap, TFPGMapObject, TFPGMapInterfacedObjectData.
  Names, results and errors are FPC's; the code is not.

  Storage is one dynamic array per container, so strings, interfaces and
  records with them are counted by the compiler. TFPSList moves items about as
  bytes through Slot, which leaves the counts alone.

  A TFPSList made by itself holds items of ItemSize bytes, given and returned
  by address. Left out: TFPSMap. }
{$mode objfpc}{$H+}

interface

uses types, sysutils;

type
  EListError = class(Exception);

  TFPSListCompareFunc = function(Key1, Key2: Pointer): Integer of object;

  TFPSList = class
  protected
    FRaw: array of Byte;   { the items of a list that is no generic one }
    FCount: Integer;
    FCapacity: Integer;
    FItemSize: Integer;
    function Slot(Index: Integer): Pointer; virtual;
    procedure Resize(NewCapacity: Integer); virtual;
    procedure Drop(Index: Integer); virtual;   { the item goes: free or release it }
    procedure CheckIndex(Index: Integer);
    procedure SwapItems(A, B: Integer);
    procedure MakeRoom(Index: Integer);
    procedure CheckUnsorted; virtual;
    function GetItem(Index: Integer): Pointer;
    procedure SetCapacity(NewCapacity: Integer);
    procedure SetCount(NewCount: Integer);
    procedure CopyItem(Src, Dest: Pointer); virtual;
    procedure Deref(Item: Pointer); virtual;
    procedure PutItem(Index: Integer; Item: Pointer);
    function FirstItem: Pointer;
    procedure SetFirstItem(const Value: Pointer);
    function LastItem: Pointer;
    procedure SetLastItem(const Value: Pointer);
    function RawList: PByte;
    procedure SortItems(L, R: Integer; Compare: TFPSListCompareFunc);
  public
    constructor Create(AItemSize: Integer = SizeOf(Pointer));
    destructor Destroy; override;
    class function ItemIsManaged: Boolean; virtual;
    function Add(Item: Pointer): Integer;
    procedure Insert(Index: Integer; Item: Pointer); overload;
    function Insert(Index: Integer): Pointer; overload;
    function IndexOf(Item: Pointer): Integer;
    function Remove(Item: Pointer): Integer;
    procedure Extract(Item: Pointer; ResultPtr: Pointer);
    procedure Assign(Obj: TFPSList);
    procedure AddList(Obj: TFPSList);
    procedure Sort(Compare: TFPSListCompareFunc);
    class procedure Error(const Msg: string; Data: PtrInt);
    procedure Clear;
    procedure Delete(Index: Integer);
    procedure DeleteRange(IndexFrom, IndexTo: Integer);
    procedure Exchange(Index1, Index2: Integer);
    function Expand: TFPSList;
    procedure Move(CurIndex, NewIndex: Integer);
    procedure Pack;
    property Capacity: Integer read FCapacity write SetCapacity;
    property Count: Integer read FCount write SetCount;
    property ItemSize: Integer read FItemSize;
    property Items[Index: Integer]: Pointer read GetItem write PutItem; default;
    property List: PByte read RawList;
    property First: Pointer read FirstItem write SetFirstItem;
    property Last: Pointer read LastItem write SetLastItem;
  end;

  generic TFPGListEnumerator<T> = class
  protected
    type PT = ^T;
    var FList: TFPSList;
        FPosition: Integer;
    function GetCurrent: T;
  public
    constructor Create(AList: TFPSList);
    function MoveNext: Boolean;
    property Current: T read GetCurrent;
  end;

  { what the three lists share }
  generic TFPGListBase<T> = class(TFPSList)
  public
    type
      TCompareFunc = function(const Item1, Item2: T): Integer;
      PT = ^T;
      TTypeList = PT;
      PTypeList = ^TTypeList;
      TFPGListEnumeratorSpec = specialize TFPGListEnumerator<T>;
  protected
    FItems: array of T;
    function Slot(Index: Integer): Pointer; override;
    procedure Resize(NewCapacity: Integer); override;
    procedure Drop(Index: Integer); override;
    function Get(Index: Integer): T;
    procedure Put(Index: Integer; const Item: T);
    function GetFirst: T;
    procedure SetFirst(const Value: T);
    function GetLast: T;
    procedure SetLast(const Value: T);
    function GetList: PTypeList;
    procedure QuickSort(L, R: Integer; Compare: TCompareFunc);
  public
    constructor Create;
    function Add(const Item: T): Integer;
    function Extract(const Item: T): T;
    function GetEnumerator: TFPGListEnumeratorSpec;
    function IndexOf(const Item: T): Integer;
    procedure Insert(Index: Integer; const Item: T);
    function Remove(const Item: T): Integer;
    procedure Sort(Compare: TCompareFunc);
    property First: T read GetFirst write SetFirst;
    property Last: T read GetLast write SetLast;
    property Items[Index: Integer]: T read Get write Put; default;
    property List: PTypeList read GetList;
  end;

  generic TFPGList<T> = class(specialize TFPGListBase<T>)
  public
    procedure Assign(Source: TFPGList);
    procedure AddList(Source: TFPGList);
  end;

  generic TFPGObjectList<T: TObject> = class(specialize TFPGListBase<T>)
  protected
    FFreeObjects: Boolean;
    procedure Drop(Index: Integer); override;
  public
    constructor Create(FreeObjects: Boolean = True);
    procedure Assign(Source: TFPGObjectList);
    procedure AddList(Source: TFPGObjectList);
    property FreeObjects: Boolean read FFreeObjects write FFreeObjects;
  end;

  generic TFPGInterfacedObjectList<T> = class(specialize TFPGListBase<T>)
  public
    procedure Assign(Source: TFPGInterfacedObjectList);
    procedure AddList(Source: TFPGInterfacedObjectList);
  end;

  TFPSMap = class(TFPSList)
  protected
    FDuplicates: TDuplicates;
    FSorted: Boolean;
    FKeySize, FDataSize: Integer;
    FDataIsString: Boolean;   { IndexOfData compares the text }
    procedure CheckUnsorted; override;
    procedure SetSorted(Value: Boolean);
  public
    procedure Sort; virtual; abstract;
    property Duplicates: TDuplicates read FDuplicates write FDuplicates;
    property KeySize: Integer read FKeySize;
    property DataSize: Integer read FDataSize;
    property Sorted: Boolean read FSorted write SetSorted;
  end;

  generic TFPGMap<TKey, TData> = class(TFPSMap)
  public
    type
      TKeyCompareFunc = function(const Key1, Key2: TKey): Integer;
      TDataCompareFunc = function(const Data1, Data2: TData): Integer;
  protected
    type
      TFPGMapEntry_ = record Key: TKey; Data: TData; end;
    var
      FItems: array of TFPGMapEntry_;
      FOnKeyCompare: TKeyCompareFunc;
      FOnDataCompare: TDataCompareFunc;
    function Slot(Index: Integer): Pointer; override;
    procedure Resize(NewCapacity: Integer); override;
    procedure Drop(Index: Integer); override;
    procedure Replacing(Index: Integer; const NewData: TData); virtual;   { the data of a slot is overwritten }
    function CompareKeys(const A, B: TKey): Integer;
    function SameData(const A, B: TData): Boolean;
    procedure QuickSort(L, R: Integer);
    function GetKey(Index: Integer): TKey;
    procedure PutKey(Index: Integer; const NewKey: TKey);
    function GetData(Index: Integer): TData;
    procedure PutData(Index: Integer; const NewData: TData);
    function GetKeyData(const AKey: TKey): TData;
    procedure PutKeyData(const AKey: TKey; const NewData: TData);
  public
    constructor Create;
    procedure Sort; override;
    function Add(const AKey: TKey; const AData: TData): Integer;
    function Add(const AKey: TKey): Integer;
    function Find(const AKey: TKey; out Index: Integer): Boolean;
    function TryGetData(const AKey: TKey; out AData: TData): Boolean;
    procedure AddOrSetData(const AKey: TKey; const AData: TData);
    function IndexOf(const AKey: TKey): Integer;
    function IndexOfData(const AData: TData): Integer;
    procedure InsertKey(Index: Integer; const AKey: TKey);
    procedure InsertKeyData(Index: Integer; const AKey: TKey; const AData: TData);
    function Remove(const AKey: TKey): Integer;
    property Keys[Index: Integer]: TKey read GetKey write PutKey;
    property Data[Index: Integer]: TData read GetData write PutData;
    property KeyData[const AKey: TKey]: TData read GetKeyData write PutKeyData; default;
    property OnCompare: TKeyCompareFunc read FOnKeyCompare write FOnKeyCompare;
    property OnKeyCompare: TKeyCompareFunc read FOnKeyCompare write FOnKeyCompare;
    property OnDataCompare: TDataCompareFunc read FOnDataCompare write FOnDataCompare;
  end;

  generic TFPGMapObject<TKey; TData: TObject> = class(specialize TFPGMap<TKey, TData>)
  protected
    FFreeObjects: Boolean;
    procedure Drop(Index: Integer); override;
    procedure Replacing(Index: Integer; const NewData: TData); override;
  public
    constructor Create(AFreeObjects: Boolean);
    constructor Create;
  end;

  generic TFPGMapInterfacedObjectData<TKey, TData> = class(specialize TFPGMap<TKey, TData>)
  end;

implementation

uses typinfo;

const
  SIndex = 'List index (%d) out of bounds';
  SCapacity = 'List capacity (%d) exceeded.';
  SCount = 'List count (%d) out of bounds.';
  SDuplicate = 'Duplicates not allowed in this list ($0%x)';
  SSortedOnly = 'Cannot use find on unsorted list';
  SNotSorted = 'Operation not allowed on sorted list';
  SNoKey = 'Map key (address $%x) does not exist';

function IsStringInfo(Info: Pointer): Boolean;
begin
  Result := PTypeInfo(Info)^.Kind = tkAString;
end;

{ TFPSList }

constructor TFPSList.Create(AItemSize: Integer);
begin
  inherited Create;
  FItemSize := AItemSize;
end;

class function TFPSList.ItemIsManaged: Boolean;
begin
  Result := False;
end;

function TFPSList.Slot(Index: Integer): Pointer;
begin
  Result := PByte(Pointer(FRaw)) + PtrInt(Index) * FItemSize;
end;

procedure TFPSList.Resize(NewCapacity: Integer);
begin
  SetLength(FRaw, PtrInt(NewCapacity) * FItemSize);
end;

procedure TFPSList.Drop(Index: Integer);
begin
  Deref(Slot(Index));
end;

procedure TFPSList.CopyItem(Src, Dest: Pointer);
begin
  System.Move(Src^, Dest^, FItemSize);
end;

procedure TFPSList.Deref(Item: Pointer);
begin
end;

procedure TFPSList.PutItem(Index: Integer; Item: Pointer);
begin
  CheckIndex(Index);
  Drop(Index);
  CopyItem(Item, Slot(Index));
end;

function TFPSList.FirstItem: Pointer;
begin
  if FCount = 0 then Result := nil else Result := Slot(0);
end;

procedure TFPSList.SetFirstItem(const Value: Pointer);
begin
  PutItem(0, Value);
end;

function TFPSList.LastItem: Pointer;
begin
  if FCount = 0 then Result := nil else Result := Slot(FCount - 1);
end;

procedure TFPSList.SetLastItem(const Value: Pointer);
begin
  PutItem(FCount - 1, Value);
end;

function TFPSList.RawList: PByte;
begin
  if FCapacity = 0 then Result := nil else Result := Slot(0);
end;

function TFPSList.Add(Item: Pointer): Integer;
begin
  Result := FCount;
  CopyItem(Item, Insert(FCount));
end;

function TFPSList.Insert(Index: Integer): Pointer;
begin
  MakeRoom(Index);
  Result := Slot(Index);
end;

procedure TFPSList.Insert(Index: Integer; Item: Pointer);
begin
  CopyItem(Item, Insert(Index));
end;

function TFPSList.IndexOf(Item: Pointer): Integer;
begin
  for Result := 0 to FCount - 1 do
    if CompareByte(Slot(Result)^, Item^, FItemSize) = 0 then Exit;
  Result := -1;
end;

function TFPSList.Remove(Item: Pointer): Integer;
begin
  Result := IndexOf(Item);
  if Result >= 0 then Delete(Result);
end;

procedure TFPSList.Extract(Item: Pointer; ResultPtr: Pointer);
{ the item itself goes to the caller: zeros are left for Delete }
var i: Integer;
begin
  i := IndexOf(Item);
  if i < 0 then FillChar(ResultPtr^, FItemSize, 0)
  else
  begin
    System.Move(Slot(i)^, ResultPtr^, FItemSize);
    FillChar(Slot(i)^, FItemSize, 0);
    Delete(i);
  end;
end;

procedure TFPSList.AddList(Obj: TFPSList);
var i: Integer;
begin
  if FCapacity < FCount + Obj.Count then SetCapacity(FCount + Obj.Count);
  for i := 0 to Obj.Count - 1 do Add(Obj[i]);
end;

procedure TFPSList.Assign(Obj: TFPSList);
begin
  Clear;
  AddList(Obj);
end;

procedure TFPSList.SortItems(L, R: Integer; Compare: TFPSListCompareFunc);
var i, j, p: Integer;
begin
  repeat
    i := L;
    j := R;
    p := L + (R - L) div 2;
    repeat
      while Compare(Slot(p), Slot(i)) > 0 do Inc(i);
      while Compare(Slot(p), Slot(j)) < 0 do Dec(j);
      if i <= j then
      begin
        SwapItems(i, j);
        { the pivot moves with its item }
        if p = i then p := j else if p = j then p := i;
        Inc(i);
        Dec(j);
      end;
    until i > j;
    if L < j then SortItems(L, j, Compare);
    L := i;
  until i >= R;
end;

procedure TFPSList.Sort(Compare: TFPSListCompareFunc);
begin
  if FCount > 1 then SortItems(0, FCount - 1, Compare);
end;

destructor TFPSList.Destroy;
begin
  Clear;
  inherited Destroy;
end;

class procedure TFPSList.Error(const Msg: string; Data: PtrInt);
begin
  raise EListError.Create(Format(Msg, [Data]));
end;

procedure TFPSList.CheckIndex(Index: Integer);
begin
  if (Index < 0) or (Index >= FCount) then Error(SIndex, Index);
end;

procedure TFPSList.CheckUnsorted;
begin
end;

function TFPSList.GetItem(Index: Integer): Pointer;
begin
  CheckIndex(Index);
  Result := Slot(Index);
end;

procedure TFPSList.SetCapacity(NewCapacity: Integer);
begin
  if NewCapacity < FCount then Error(SCapacity, NewCapacity);
  if NewCapacity = FCapacity then Exit;
  Resize(NewCapacity);
  FCapacity := NewCapacity;
end;

procedure TFPSList.SetCount(NewCount: Integer);
begin
  if NewCount < 0 then Error(SCount, NewCount);
  if NewCount > FCapacity then SetCapacity(NewCount);
  { from the front, as FPC does: the order in which objects are freed }
  if NewCount < FCount then DeleteRange(NewCount, FCount - 1);
  FCount := NewCount;
end;

function TFPSList.Expand: TFPSList;
begin
  Result := Self;
  if FCount < FCapacity then Exit;
  if FCapacity < 4 then SetCapacity(FCapacity + 4)
  else if FCapacity < 9 then SetCapacity(FCapacity + 8)
  else if FCapacity < 128 then SetCapacity(FCapacity + 16)
  else SetCapacity(FCapacity + 16 + FCapacity shr 2);
end;

procedure TFPSList.MakeRoom(Index: Integer);
{ a zeroed slot at Index }
begin
  if (Index < 0) or (Index > FCount) then Error(SIndex, Index);
  if FCount = FCapacity then Expand;
  if Index < FCount then
  begin
    System.Move(Slot(Index)^, Slot(Index + 1)^, (FCount - Index) * FItemSize);
    FillChar(Slot(Index)^, FItemSize, 0);
  end;
  Inc(FCount);
end;

procedure TFPSList.Clear;
begin
  SetCount(0);
  SetCapacity(0);
end;

procedure TFPSList.Delete(Index: Integer);
begin
  CheckIndex(Index);
  DeleteRange(Index, Index);
end;

procedure TFPSList.DeleteRange(IndexFrom, IndexTo: Integer);
var i, tail: Integer;
begin
  CheckIndex(IndexTo);
  CheckIndex(IndexFrom);
  if IndexTo < IndexFrom then Exit;
  tail := FCount - IndexTo - 1;
  for i := IndexFrom to IndexTo do Drop(i);
  if tail > 0 then System.Move(Slot(IndexTo + 1)^, Slot(IndexFrom)^, tail * FItemSize);
  FCount := IndexFrom + tail;
  FillChar(Slot(FCount)^, (IndexTo - IndexFrom + 1) * FItemSize, 0);
  if (FCapacity > 256) and (FCount < FCapacity shr 2) then SetCapacity(FCapacity shr 1);
end;

procedure TFPSList.SwapItems(A, B: Integer);
var p, q: PByte; t: Byte; w: PtrUInt; n: Integer;
begin
  if A = B then Exit;
  p := Slot(A);
  q := Slot(B);
  n := FItemSize;
  { whole words only where both items are aligned: xtensa faults on others }
  if (PtrUInt(p) or PtrUInt(q)) and (SizeOf(PtrUInt) - 1) = 0 then
  while n >= SizeOf(PtrUInt) do
  begin
    w := PPtrUInt(p)^; PPtrUInt(p)^ := PPtrUInt(q)^; PPtrUInt(q)^ := w;
    Inc(p, SizeOf(PtrUInt)); Inc(q, SizeOf(PtrUInt)); Dec(n, SizeOf(PtrUInt));
  end;
  while n > 0 do
  begin
    t := p^; p^ := q^; q^ := t;
    Inc(p); Inc(q); Dec(n);
  end;
end;

procedure TFPSList.Exchange(Index1, Index2: Integer);
begin
  CheckIndex(Index1);
  CheckIndex(Index2);
  SwapItems(Index1, Index2);
end;

procedure TFPSList.Move(CurIndex, NewIndex: Integer);
var held: array of Byte;
begin
  CheckIndex(CurIndex);
  CheckIndex(NewIndex);
  if CurIndex = NewIndex then Exit;
  SetLength(held, FItemSize);
  System.Move(Slot(CurIndex)^, held[0], FItemSize);
  if NewIndex > CurIndex then
    System.Move(Slot(CurIndex + 1)^, Slot(CurIndex)^, (NewIndex - CurIndex) * FItemSize)
  else
    System.Move(Slot(NewIndex)^, Slot(NewIndex + 1)^, (CurIndex - NewIndex) * FItemSize);
  System.Move(held[0], Slot(NewIndex)^, FItemSize);
end;

procedure TFPSList.Pack;
{ out with the items that are all zeros }
var i, k: Integer; p: PByte; z: Boolean;
begin
  for i := FCount - 1 downto 0 do
  begin
    p := Slot(i);
    z := True;
    for k := 0 to FItemSize - 1 do
      if p[k] <> 0 then begin z := False; Break; end;
    if z then Delete(i);
  end;
end;

{ TFPGListEnumerator }

constructor TFPGListEnumerator.Create(AList: TFPSList);
begin
  inherited Create;
  FList := AList;
  FPosition := -1;
end;

function TFPGListEnumerator.GetCurrent: T;
begin
  Result := PT(FList.Items[FPosition])^;
end;

function TFPGListEnumerator.MoveNext: Boolean;
begin
  Inc(FPosition);
  Result := FPosition < FList.Count;
end;

{ TFPGListBase }

constructor TFPGListBase.Create;
begin
  inherited Create;
  FItemSize := SizeOf(T);
end;

function TFPGListBase.Slot(Index: Integer): Pointer;
begin
  Result := PByte(Pointer(FItems)) + PtrInt(Index) * SizeOf(T);
end;

procedure TFPGListBase.Resize(NewCapacity: Integer);
begin
  SetLength(FItems, NewCapacity);
end;

procedure TFPGListBase.Drop(Index: Integer);
begin
  FItems[Index] := Default(T);
end;

function TFPGListBase.Get(Index: Integer): T;
begin
  CheckIndex(Index);
  Result := FItems[Index];
end;

procedure TFPGListBase.Put(Index: Integer; const Item: T);
begin
  CheckIndex(Index);
  Drop(Index);
  FItems[Index] := Item;
end;

function TFPGListBase.GetFirst: T;
begin
  Result := Get(0);
end;

procedure TFPGListBase.SetFirst(const Value: T);
begin
  Put(0, Value);
end;

function TFPGListBase.GetLast: T;
begin
  Result := Get(FCount - 1);
end;

procedure TFPGListBase.SetLast(const Value: T);
begin
  Put(FCount - 1, Value);
end;

function TFPGListBase.GetList: PTypeList;
begin
  Result := PTypeList(@FItems);
end;

function TFPGListBase.Add(const Item: T): Integer;
var held: T;
begin
  if FCount = FCapacity then
  begin
    held := Item;   { it may be one of ours }
    Expand;
    FItems[FCount] := held;
  end
  else
    FItems[FCount] := Item;
  Result := FCount;
  Inc(FCount);
end;

function TFPGListBase.Extract(const Item: T): T;
var i: Integer;
begin
  Result := Default(T);
  i := IndexOf(Item);
  if i < 0 then Exit;
  Result := FItems[i];
  FItems[i] := Default(T);   { nothing left for Drop to free }
  Delete(i);
end;

function TFPGListBase.GetEnumerator: TFPGListEnumeratorSpec;
begin
  Result := TFPGListEnumeratorSpec.Create(Self);
end;

function TFPGListBase.IndexOf(const Item: T): Integer;
begin
  Result := 0;
  while Result < FCount do
  begin
    if FItems[Result] = Item then Exit;
    Inc(Result);
  end;
  Result := -1;
end;

procedure TFPGListBase.Insert(Index: Integer; const Item: T);
var held: T;
begin
  held := Item;
  MakeRoom(Index);
  FItems[Index] := held;
end;

function TFPGListBase.Remove(const Item: T): Integer;
begin
  Result := IndexOf(Item);
  if Result >= 0 then Delete(Result);
end;

procedure TFPGListBase.QuickSort(L, R: Integer; Compare: TCompareFunc);
var i, j, p: Integer;
begin
  repeat
    i := L;
    j := R;
    p := L + (R - L) div 2;
    repeat
      while Compare(FItems[p], FItems[i]) > 0 do Inc(i);
      while Compare(FItems[p], FItems[j]) < 0 do Dec(j);
      if i <= j then
      begin
        SwapItems(i, j);
        if p = i then p := j else if p = j then p := i;   { the pivot moved along }
        Inc(i);
        Dec(j);
      end;
    until i > j;
    if L < j then QuickSort(L, j, Compare);
    L := i;
  until i >= R;
end;

procedure TFPGListBase.Sort(Compare: TCompareFunc);
begin
  if FCount > 1 then QuickSort(0, FCount - 1, Compare);
end;

{ TFPGList }

procedure TFPGList.AddList(Source: TFPGList);
var i: Integer;
begin
  for i := 0 to Source.Count - 1 do Add(Source[i]);
end;

procedure TFPGList.Assign(Source: TFPGList);
begin
  Clear;
  AddList(Source);
end;

{ TFPGObjectList }

constructor TFPGObjectList.Create(FreeObjects: Boolean);
begin
  inherited Create;
  FFreeObjects := FreeObjects;
end;

procedure TFPGObjectList.Drop(Index: Integer);
begin
  if FFreeObjects then TObject(FItems[Index]).Free;
  FItems[Index] := nil;
end;

procedure TFPGObjectList.AddList(Source: TFPGObjectList);
var i: Integer;
begin
  for i := 0 to Source.Count - 1 do Add(Source[i]);
end;

procedure TFPGObjectList.Assign(Source: TFPGObjectList);
begin
  Clear;
  AddList(Source);
end;

{ TFPGInterfacedObjectList }

procedure TFPGInterfacedObjectList.AddList(Source: TFPGInterfacedObjectList);
var i: Integer;
begin
  for i := 0 to Source.Count - 1 do Add(Source[i]);
end;

procedure TFPGInterfacedObjectList.Assign(Source: TFPGInterfacedObjectList);
begin
  Clear;
  AddList(Source);
end;

{ TFPSMap }

procedure TFPSMap.CheckUnsorted;
begin
  if FSorted then Error(SNotSorted, 0);
end;

procedure TFPSMap.SetSorted(Value: Boolean);
begin
  if Value = FSorted then Exit;
  FSorted := Value;
  if Value then Sort;
end;

{ TFPGMap }

constructor TFPGMap.Create;
begin
  inherited Create;
  FItemSize := SizeOf(TFPGMapEntry_);
  FKeySize := SizeOf(TKey);
  FDataSize := SizeOf(TData);
  FDataIsString := IsStringInfo(TypeInfo(TData));
end;

function TFPGMap.Slot(Index: Integer): Pointer;
begin
  Result := PByte(Pointer(FItems)) + PtrInt(Index) * SizeOf(TFPGMapEntry_);
end;

procedure TFPGMap.Resize(NewCapacity: Integer);
begin
  SetLength(FItems, NewCapacity);
end;

procedure TFPGMap.Drop(Index: Integer);
begin
  FItems[Index].Key := Default(TKey);
  FItems[Index].Data := Default(TData);
end;

function TFPGMap.CompareKeys(const A, B: TKey): Integer;
begin
  if FOnKeyCompare <> nil then Result := FOnKeyCompare(A, B)
  else if A < B then Result := -1
  else if A > B then Result := 1
  else Result := 0;
end;

function TFPGMap.SameData(const A, B: TData): Boolean;
begin
  if FOnDataCompare <> nil then Result := FOnDataCompare(A, B) = 0
  else if FDataIsString then Result := PAnsiString(@A)^ = PAnsiString(@B)^
  else Result := CompareByte(A, B, SizeOf(TData)) = 0;
end;

procedure TFPGMap.QuickSort(L, R: Integer);
var i, j, p: Integer;
begin
  repeat
    i := L;
    j := R;
    p := L + (R - L) div 2;
    repeat
      while CompareKeys(FItems[p].Key, FItems[i].Key) > 0 do Inc(i);
      while CompareKeys(FItems[p].Key, FItems[j].Key) < 0 do Dec(j);
      if i <= j then
      begin
        SwapItems(i, j);
        if p = i then p := j else if p = j then p := i;
        Inc(i);
        Dec(j);
      end;
    until i > j;
    if L < j then QuickSort(L, j);
    L := i;
  until i >= R;
end;

procedure TFPGMap.Sort;
begin
  if FCount > 1 then QuickSort(0, FCount - 1);
end;

function TFPGMap.GetKey(Index: Integer): TKey;
begin
  CheckIndex(Index);
  Result := FItems[Index].Key;
end;

procedure TFPGMap.PutKey(Index: Integer; const NewKey: TKey);
begin
  CheckUnsorted;
  CheckIndex(Index);
  FItems[Index].Key := NewKey;
end;

function TFPGMap.GetData(Index: Integer): TData;
begin
  CheckIndex(Index);
  Result := FItems[Index].Data;
end;

procedure TFPGMap.PutData(Index: Integer; const NewData: TData);
begin
  CheckIndex(Index);
  Replacing(Index, NewData);
  FItems[Index].Data := NewData;
end;

procedure TFPGMap.Replacing(Index: Integer; const NewData: TData);
begin
end;

function TFPGMap.GetKeyData(const AKey: TKey): TData;
var i: Integer;
begin
  i := IndexOf(AKey);
  if i < 0 then Error(SNoKey, PtrInt(@AKey));
  Result := FItems[i].Data;
end;

procedure TFPGMap.PutKeyData(const AKey: TKey; const NewData: TData);
begin
  AddOrSetData(AKey, NewData);
end;

function TFPGMap.Find(const AKey: TKey; out Index: Integer): Boolean;
{ the first item not less than AKey; with dupAccept the first of its equals }
var lo, hi, m, c: Integer;
begin
  Result := False;
  Index := -1;
  if not FSorted then raise EListError.Create(SSortedOnly);
  lo := 0;
  hi := FCount - 1;
  while lo <= hi do
  begin
    m := lo + (hi - lo) div 2;
    c := CompareKeys(FItems[m].Key, AKey);
    if c < 0 then lo := m + 1
    else
    begin
      hi := m - 1;
      if c = 0 then
      begin
        Result := True;
        if FDuplicates <> dupAccept then lo := m;
      end;
    end;
  end;
  Index := lo;
end;

function TFPGMap.IndexOf(const AKey: TKey): Integer;
begin
  if FSorted then
  begin
    if not Find(AKey, Result) then Result := -1;
    Exit;
  end;
  Result := 0;
  while Result < FCount do
  begin
    if CompareKeys(FItems[Result].Key, AKey) = 0 then Exit;
    Inc(Result);
  end;
  Result := -1;
end;

function TFPGMap.IndexOfData(const AData: TData): Integer;
begin
  Result := 0;
  while Result < FCount do
  begin
    if SameData(FItems[Result].Data, AData) then Exit;
    Inc(Result);
  end;
  Result := -1;
end;

function TFPGMap.Add(const AKey: TKey): Integer;
var held: TKey;
begin
  Result := FCount;
  if FSorted then
    if Find(AKey, Result) then
      case FDuplicates of
        dupIgnore: Exit;
        dupError: Error(SDuplicate, 0);
      end;
  held := AKey;
  MakeRoom(Result);
  FItems[Result].Key := held;
end;

function TFPGMap.Add(const AKey: TKey; const AData: TData): Integer;
var held: TData;
begin
  held := AData;
  Result := Add(AKey);
  PutData(Result, held);
end;

function TFPGMap.TryGetData(const AKey: TKey; out AData: TData): Boolean;
var i: Integer;
begin
  i := IndexOf(AKey);
  Result := i >= 0;
  if Result then AData := FItems[i].Data
  else AData := Default(TData);
end;

procedure TFPGMap.AddOrSetData(const AKey: TKey; const AData: TData);
var i: Integer;
begin
  i := IndexOf(AKey);
  if i >= 0 then PutData(i, AData)
  else Add(AKey, AData);
end;

procedure TFPGMap.InsertKey(Index: Integer; const AKey: TKey);
var held: TKey;
begin
  CheckUnsorted;
  held := AKey;
  MakeRoom(Index);
  FItems[Index].Key := held;
end;

procedure TFPGMap.InsertKeyData(Index: Integer; const AKey: TKey; const AData: TData);
var held: TData;
begin
  held := AData;
  InsertKey(Index, AKey);
  FItems[Index].Data := held;
end;

function TFPGMap.Remove(const AKey: TKey): Integer;
begin
  Result := IndexOf(AKey);
  if Result >= 0 then Delete(Result);
end;

{ TFPGMapObject }

constructor TFPGMapObject.Create(AFreeObjects: Boolean);
begin
  inherited Create;
  FFreeObjects := AFreeObjects;
end;

constructor TFPGMapObject.Create;
begin
  Create(True);
end;

procedure TFPGMapObject.Replacing(Index: Integer; const NewData: TData);
var old: TObject;
begin
  if not FFreeObjects then Exit;
  old := TObject(FItems[Index].Data);
  if old <> TObject(NewData) then old.Free;
end;

procedure TFPGMapObject.Drop(Index: Integer);
begin
  if FFreeObjects then TObject(FItems[Index].Data).Free;
  FItems[Index].Data := Default(TData);
  FItems[Index].Key := Default(TKey);
end;

end.
