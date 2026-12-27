{ SPDX-License-Identifier: Zlib }
unit Generics.Collections;
{ TList<T>, TObjectList<T>, TQueue<T>, TStack<T>, TDictionary<K,V>,
  TObjectDictionary<K,V>, THashSet<T>, TPair<K,V>, TArrayHelper<T> and what they share. Own
  code; names, exceptions and results are those of FPC's rtl-generics, checked
  against it. Not here: the tree collections, TThreadList, and the Ptr
  enumerators.

  A dictionary keeps its pairs in the order they were added (FPC's order
  follows the hash). Removing a pair moves the last one into its place. }

{$mode delphi}

interface

uses SysUtils, Types, Generics.Defaults;

type
  TCollectionSortStyle = (cssNone, cssUser, cssAuto);

  { CandidateIndex: where the search ended, -1 in an empty array }
  TBinarySearchResult = record
    FoundIndex, CandidateIndex: SizeInt;
    CompareResult: SizeInt;
  end;

  { sorting and searching arrays: TArrayHelper<Integer>.Sort(a) }
  TCustomArrayHelper<T> = class
  protected
    class procedure QuickSort(var AValues: array of T; ALeft, ARight: SizeInt;
      const AComparer: IComparer<T>);
  public
    class procedure Sort(var AValues: array of T); overload;
    class procedure Sort(var AValues: array of T; const AComparer: IComparer<T>); overload;
    class procedure Sort(var AValues: array of T; const AComparer: IComparer<T>;
      AIndex, ACount: SizeInt); overload;
    class function BinarySearch(constref AValues: array of T; constref AItem: T;
      out ASearchResult: TBinarySearchResult; const AComparer: IComparer<T>;
      AIndex, ACount: SizeInt): Boolean; overload;
    class function BinarySearch(constref AValues: array of T; constref AItem: T;
      out ASearchResult: TBinarySearchResult; const AComparer: IComparer<T>): Boolean; overload;
    class function BinarySearch(constref AValues: array of T; constref AItem: T;
      out ASearchResult: TBinarySearchResult): Boolean; overload;
    class function BinarySearch(constref AValues: array of T; constref AItem: T;
      out AFoundIndex: SizeInt; const AComparer: IComparer<T>;
      AIndex, ACount: SizeInt): Boolean; overload;
    class function BinarySearch(constref AValues: array of T; constref AItem: T;
      out AFoundIndex: SizeInt; const AComparer: IComparer<T>): Boolean; overload;
    class function BinarySearch(constref AValues: array of T; constref AItem: T;
      out AFoundIndex: SizeInt): Boolean; overload;
  end;

  TArrayHelper<T> = class(TCustomArrayHelper<T>)
  end;

  TCollectionNotification = (cnAdded, cnRemoved, cnExtracted);
  TCollectionNotifyEvent<T> = procedure(ASender: TObject; constref AItem: T;
    AAction: TCollectionNotification) of object;

  TEnumerator<T> = class
  protected
    function DoGetCurrent: T; virtual; abstract;
    function DoMoveNext: Boolean; virtual; abstract;
  public
    function MoveNext: Boolean;
    property Current: T read DoGetCurrent;
  end;

  TEnumerable<T> = class
  protected
    function DoGetEnumerator: TEnumerator<T>; virtual; abstract;
  public
    function GetEnumerator: TEnumerator<T>;
    function ToArray: TArray<T>; virtual;
  end;

  { items in a run of FLength slots from FLow on }
  TCustomList<T> = class(TEnumerable<T>)
  private
    FOnNotify: TCollectionNotifyEvent<T>;
    function GetCapacity: SizeInt;
  protected
    FItems: array of T;
    FLow: SizeInt;
    FLength: SizeInt;
    procedure CheckIndex(AIndex, ALimit: SizeInt);
    procedure SetCapacity(AValue: SizeInt); virtual;
    procedure Grow(ACount: SizeInt);
    procedure MoveItems(AFrom, ATo, ACount: SizeInt);
    procedure AppendItem(constref AValue: T);
    function TakeItem(AIndex: SizeInt; AAction: TCollectionNotification): T;
    procedure Notify(constref AValue: T; AAction: TCollectionNotification); virtual;
    function DoGetEnumerator: TEnumerator<T>; override;
    function GetCount: SizeInt; virtual;
  public
    procedure Clear;
    procedure TrimExcess; virtual;
    property Count: SizeInt read GetCount;
    property Capacity: SizeInt read GetCapacity write SetCapacity;
    property OnNotify: TCollectionNotifyEvent<T> read FOnNotify write FOnNotify;
  end;

  TCustomListEnumerator<T> = class(TEnumerator<T>)
  private
    FList: TCustomList<T>;
    FIndex: SizeInt;
  protected
    function DoGetCurrent: T; override;
    function DoMoveNext: Boolean; override;
  public
    constructor Create(AList: TCustomList<T>);
  end;

  TList<T> = class(TCustomList<T>)
  public type
    TEnumerator = class(TCustomListEnumerator<T>);
  private
    FComparer: IComparer<T>;
    function GetItem(AIndex: SizeInt): T;
    procedure SetItem(AIndex: SizeInt; const AValue: T);
    procedure SetCount(AValue: SizeInt);
    procedure QuickSort(ALeft, ARight: SizeInt; const AComparer: IComparer<T>);
  protected
    procedure InitializeList; virtual;
  public
    constructor Create; overload;
    constructor Create(const AComparer: IComparer<T>); overload;
    constructor Create(ACollection: TEnumerable<T>); overload;
    function GetEnumerator: TEnumerator; reintroduce;
    destructor Destroy; override;
    function Add(constref AValue: T): SizeInt; virtual;
    procedure AddRange(const AValues: array of T); overload; virtual;
    procedure AddRange(ACollection: TEnumerable<T>); overload;
    procedure Insert(AIndex: SizeInt; constref AValue: T); virtual;
    procedure InsertRange(AIndex: SizeInt; const AValues: array of T); overload; virtual;
    procedure InsertRange(AIndex: SizeInt; ACollection: TEnumerable<T>); overload;
    function Remove(constref AValue: T): SizeInt;
    procedure Delete(AIndex: SizeInt);
    procedure DeleteRange(AIndex, ACount: SizeInt);
    function ExtractIndex(const AIndex: SizeInt): T;
    function Extract(constref AValue: T): T;
    procedure Exchange(AIndex1, AIndex2: SizeInt); virtual;
    procedure Move(AIndex, ANewIndex: SizeInt); virtual;
    function First: T;
    function Last: T;
    function Contains(constref AValue: T): Boolean;
    function IndexOf(constref AValue: T): SizeInt; virtual;
    function LastIndexOf(constref AValue: T): SizeInt; virtual;
    procedure Reverse;
    procedure Sort; overload;
    procedure Sort(const AComparer: IComparer<T>); overload;
    function BinarySearch(constref AItem: T; out AIndex: SizeInt): Boolean; overload;
    function BinarySearch(constref AItem: T; out AIndex: SizeInt;
      const AComparer: IComparer<T>): Boolean; overload;
    property Count: SizeInt read GetCount write SetCount;
    property Items[Index: SizeInt]: T read GetItem write SetItem; default;
  end;

  { keeps its items in order while SortStyle is cssAuto, which it is at first }
  TSortedList<T> = class(TList<T>)
  private
    FDuplicates: TDuplicates;
    FSortStyle: TCollectionSortStyle;
    function GetSorted: Boolean;
    procedure SetSorted(AValue: Boolean);
    procedure SetSortStyle(AValue: TCollectionSortStyle);
    procedure CheckUnsorted;
  protected
    procedure InitializeList; override;
  public
    function Add(constref AValue: T): SizeInt; override;
    procedure Insert(AIndex: SizeInt; constref AValue: T); override;
    procedure Exchange(AIndex1, AIndex2: SizeInt); override;
    procedure Move(AIndex, ANewIndex: SizeInt); override;
    function ConsistencyCheck(ARaiseException: Boolean = True): Boolean; virtual;
    property Duplicates: TDuplicates read FDuplicates write FDuplicates;
    property Sorted: Boolean read GetSorted write SetSorted;
    property SortStyle: TCollectionSortStyle read FSortStyle write SetSortStyle;
  end;

  TObjectList<T: class> = class(TList<T>)
  private
    FOwnsObjects: Boolean;
  protected
    procedure Notify(constref AValue: T; AAction: TCollectionNotification); override;
  public
    constructor Create(AOwnsObjects: Boolean = True); overload;
    constructor Create(const AComparer: IComparer<T>; AOwnsObjects: Boolean = True); overload;
    constructor Create(ACollection: TEnumerable<T>; AOwnsObjects: Boolean = True); overload;
    property OwnsObjects: Boolean read FOwnsObjects write FOwnsObjects;
  end;

  TQueue<T> = class(TCustomList<T>)
  public type
    TEnumerator = class(TCustomListEnumerator<T>);
  public
    constructor Create; overload;
    constructor Create(ACollection: TEnumerable<T>); overload;
    function GetEnumerator: TEnumerator; reintroduce;
    destructor Destroy; override;
    procedure Enqueue(constref AValue: T);
    function Dequeue: T;
    function Extract: T;
    function Peek: T;
  end;

  TObjectQueue<T: class> = class(TQueue<T>)
  private
    FOwnsObjects: Boolean;
  protected
    procedure Notify(constref AValue: T; AAction: TCollectionNotification); override;
  public
    constructor Create(AOwnsObjects: Boolean = True); overload;
    constructor Create(ACollection: TEnumerable<T>; AOwnsObjects: Boolean = True); overload;
    procedure Dequeue;
    property OwnsObjects: Boolean read FOwnsObjects write FOwnsObjects;
  end;

  TStack<T> = class(TCustomList<T>)
  public type
    TEnumerator = class(TCustomListEnumerator<T>);
  public
    constructor Create; overload;
    constructor Create(ACollection: TEnumerable<T>); overload;
    function GetEnumerator: TEnumerator; reintroduce;
    destructor Destroy; override;
    procedure Clear;   { from the top down }
    procedure Push(constref AValue: T);
    function Pop: T;
    function Extract: T;
    function Peek: T;
  end;

  TObjectStack<T: class> = class(TStack<T>)
  private
    FOwnsObjects: Boolean;
  protected
    procedure Notify(constref AValue: T; AAction: TCollectionNotification); override;
  public
    constructor Create(AOwnsObjects: Boolean = True); overload;
    constructor Create(ACollection: TEnumerable<T>; AOwnsObjects: Boolean = True); overload;
    function Pop: T;
    property OwnsObjects: Boolean read FOwnsObjects write FOwnsObjects;
  end;

  TPair<TKey, TValue> = record
    Key: TKey;
    Value: TValue;
    class function Create(AKey: TKey; AValue: TValue): TPair<TKey, TValue>; static;
  end;

  { The index of a dictionary or set: hash chains over the positions
    0..Count-1. It knows hashes and positions only, so there is one of it. }
  THashIndex = class
  private
    FHeads: array of LongInt;
    FNext: array of LongInt;
    FHashes: array of UInt32;
    FCount: LongInt;
    procedure Rebuild(ABuckets: LongInt);
    procedure Unlink(APos: LongInt);
  public
    procedure Clear;
    procedure Reserve(ACount: LongInt);
    procedure Append(AHash: UInt32);
    { drops position APos; the last position becomes APos }
    procedure Remove(APos: LongInt);
    function First(AHash: UInt32): LongInt;
    function Next(APos: LongInt; AHash: UInt32): LongInt;
  end;

  TDictionary<TKey, TValue> = class(TEnumerable<TPair<TKey, TValue>>)
  public type
    TDictionaryPair = TPair<TKey, TValue>;
    TKeyCollection = class(TEnumerable<TKey>)
    private
      FOwner: TDictionary<TKey, TValue>;
      function GetCount: SizeInt;
    protected
      function DoGetEnumerator: TEnumerator<TKey>; override;
    public
      constructor Create(AOwner: TDictionary<TKey, TValue>);
      property Count: SizeInt read GetCount;
    end;
    TValueCollection = class(TEnumerable<TValue>)
    private
      FOwner: TDictionary<TKey, TValue>;
      function GetCount: SizeInt;
    protected
      function DoGetEnumerator: TEnumerator<TValue>; override;
    public
      constructor Create(AOwner: TDictionary<TKey, TValue>);
      property Count: SizeInt read GetCount;
    end;
  private
    FIndex: THashIndex;
    FKeyItems: array of TKey;
    FValueItems: array of TValue;
    FCount: SizeInt;
    FComparer: IEqualityComparer<TKey>;
    FKeys: TKeyCollection;
    FValues: TValueCollection;
    FOnKeyNotify: TCollectionNotifyEvent<TKey>;
    FOnValueNotify: TCollectionNotifyEvent<TValue>;
    function GetItem(const AKey: TKey): TValue;
    procedure SetItem(const AKey: TKey; const AValue: TValue);
    function GetKeys: TKeyCollection;
    function GetValues: TValueCollection;
    function GetCapacity: SizeInt;
    procedure SetCapacity(AValue: SizeInt);
    procedure Init(ACapacity: SizeInt; const AComparer: IEqualityComparer<TKey>);
    procedure Store(constref AKey: TKey; constref AValue: TValue; AHash: UInt32);
    procedure Replace(APos: SizeInt; constref AValue: TValue);
    procedure Drop(APos: SizeInt; AAction: TCollectionNotification);
  protected
    function Find(constref AKey: TKey; out AHash: UInt32): SizeInt;
    procedure KeyNotify(constref AKey: TKey; AAction: TCollectionNotification); virtual;
    procedure ValueNotify(constref AValue: TValue; AAction: TCollectionNotification); virtual;
    function DoGetEnumerator: TEnumerator<TPair<TKey, TValue>>; override;
  public
    constructor Create; overload;
    constructor Create(ACapacity: SizeInt); overload;
    constructor Create(const AComparer: IEqualityComparer<TKey>); overload;
    constructor Create(ACapacity: SizeInt; const AComparer: IEqualityComparer<TKey>); overload;
    destructor Destroy; override;
    procedure Add(constref AKey: TKey; constref AValue: TValue); overload;
    procedure Add(constref APair: TPair<TKey, TValue>); overload;
    function TryAdd(constref AKey: TKey; constref AValue: TValue): Boolean;
    procedure Remove(constref AKey: TKey);
    function ExtractPair(constref AKey: TKey): TPair<TKey, TValue>;
    procedure Clear;
    procedure TrimExcess;
    function TryGetValue(constref AKey: TKey; out AValue: TValue): Boolean;
    procedure AddOrSetValue(constref AKey: TKey; constref AValue: TValue);
    function ContainsKey(constref AKey: TKey): Boolean;
    function ContainsValue(constref AValue: TValue): Boolean;
    property Items[Index: TKey]: TValue read GetItem write SetItem; default;
    property Count: SizeInt read FCount;
    property Capacity: SizeInt read GetCapacity write SetCapacity;
    property Keys: TKeyCollection read GetKeys;
    property Values: TValueCollection read GetValues;
    property OnKeyNotify: TCollectionNotifyEvent<TKey> read FOnKeyNotify write FOnKeyNotify;
    property OnValueNotify: TCollectionNotifyEvent<TValue> read FOnValueNotify write FOnValueNotify;
  end;

  TDictionaryPairEnumerator<TKey, TValue> = class(TEnumerator<TPair<TKey, TValue>>)
  private
    FOwner: TDictionary<TKey, TValue>;
    FPos: SizeInt;
  protected
    function DoGetCurrent: TPair<TKey, TValue>; override;
    function DoMoveNext: Boolean; override;
  public
    constructor Create(AOwner: TDictionary<TKey, TValue>);
  end;

  TDictionaryKeyEnumerator<TKey, TValue> = class(TEnumerator<TKey>)
  private
    FOwner: TDictionary<TKey, TValue>;
    FPos: SizeInt;
  protected
    function DoGetCurrent: TKey; override;
    function DoMoveNext: Boolean; override;
  public
    constructor Create(AOwner: TDictionary<TKey, TValue>);
  end;

  TDictionaryValueEnumerator<TKey, TValue> = class(TEnumerator<TValue>)
  private
    FOwner: TDictionary<TKey, TValue>;
    FPos: SizeInt;
  protected
    function DoGetCurrent: TValue; override;
    function DoMoveNext: Boolean; override;
  public
    constructor Create(AOwner: TDictionary<TKey, TValue>);
  end;

  TDictionaryOwnership = (doOwnsKeys, doOwnsValues);
  TDictionaryOwnerships = set of TDictionaryOwnership;

  TObjectDictionary<TKey, TValue> = class(TDictionary<TKey, TValue>)
  private
    FOwnerships: TDictionaryOwnerships;
  protected
    procedure KeyNotify(constref AKey: TKey; AAction: TCollectionNotification); override;
    procedure ValueNotify(constref AValue: TValue; AAction: TCollectionNotification); override;
  public
    constructor Create(AOwnerships: TDictionaryOwnerships); overload;
    constructor Create(AOwnerships: TDictionaryOwnerships; ACapacity: SizeInt); overload;
    constructor Create(AOwnerships: TDictionaryOwnerships;
      const AComparer: IEqualityComparer<TKey>); overload;
  end;

  THashSet<T> = class(TCustomList<T>)
  private
    FIndex: THashIndex;
    FComparer: IEqualityComparer<T>;
    function Find(constref AValue: T; out AHash: UInt32): SizeInt;
  public
    constructor Create; overload;
    constructor Create(const AComparer: IEqualityComparer<T>); overload;
    constructor Create(ACollection: TEnumerable<T>); overload;
    destructor Destroy; override;
    function Add(constref AValue: T): Boolean;
    procedure AddRange(const AValues: array of T); overload;
    procedure AddRange(ACollection: TEnumerable<T>); overload;
    function Remove(constref AValue: T): Boolean;
    function Extract(constref AValue: T): T;
    procedure Clear;
    function Contains(constref AValue: T): Boolean;
    procedure UnionWith(AOther: THashSet<T>);
    procedure IntersectWith(AOther: THashSet<T>);
    procedure ExceptWith(AOther: THashSet<T>);
    procedure SymmetricExceptWith(AOther: THashSet<T>);
  end;

implementation

type
  PObj = ^TObject;

const
  SOutOfRange = 'Argument out of range';
  SDuplicates = 'Duplicates not allowed in dictionary';
  SNoKey = 'Dictionary key does not exist';
  SNoItem = 'Item not found';

procedure RangeError;
begin
  raise EArgumentOutOfRangeException.Create(SOutOfRange);
end;

{ TEnumerator, TEnumerable }

function TEnumerator<T>.MoveNext: Boolean;
begin
  Result := DoMoveNext;
end;

function TEnumerable<T>.GetEnumerator: TEnumerator<T>;
begin
  Result := DoGetEnumerator;
end;

function TEnumerable<T>.ToArray: TArray<T>;
var
  e: TEnumerator<T>;
  n: SizeInt;
begin
  SetLength(Result, 0);
  n := 0;
  e := DoGetEnumerator;
  while e.MoveNext do
  begin
    if n = Length(Result) then SetLength(Result, n * 2 + 4);
    Result[n] := e.Current;
    Inc(n);
  end;
  e.Free;
  SetLength(Result, n);
end;

{ TCustomList }

function TCustomList<T>.GetCapacity: SizeInt;
begin
  Result := Length(FItems);
end;

function TCustomList<T>.GetCount: SizeInt;
begin
  Result := FLength;
end;

procedure TCustomList<T>.CheckIndex(AIndex, ALimit: SizeInt);
begin
  if (AIndex < 0) or (AIndex >= ALimit) then RangeError;
end;

{ Items change place as bytes: a slot that is left behind is cleared, so that
  no reference is counted twice. }
procedure TCustomList<T>.MoveItems(AFrom, ATo, ACount: SizeInt);
var
  first, n: SizeInt;
begin
  if (ACount <= 0) or (AFrom = ATo) then Exit;
  System.Move(FItems[AFrom], FItems[ATo], ACount * SizeOf(T));
  if ATo < AFrom then
  begin
    first := ATo + ACount;
    if first < AFrom then first := AFrom;
    n := AFrom + ACount - first;
  end
  else
  begin
    first := AFrom;
    n := ATo - AFrom;
    if n > ACount then n := ACount;
  end;
  FillChar(FItems[first], n * SizeOf(T), 0);
end;

procedure TCustomList<T>.SetCapacity(AValue: SizeInt);
begin
  if AValue < FLength then RangeError;
  if FLow > 0 then
  begin
    MoveItems(FLow, 0, FLength);
    FLow := 0;
  end;
  SetLength(FItems, AValue);
end;

{ room for ACount more at the end }
procedure TCustomList<T>.Grow(ACount: SizeInt);
var
  need, cap: SizeInt;
begin
  need := FLength + ACount;
  if FLow + need <= Length(FItems) then Exit;
  if (FLow > 0) and (need <= Length(FItems) - Length(FItems) div 4) then
  begin
    MoveItems(FLow, 0, FLength);
    FLow := 0;
    Exit;
  end;
  cap := Length(FItems) + Length(FItems) div 2;
  if cap < 4 then cap := 4;
  if cap < need then cap := need;
  SetCapacity(cap);
end;

procedure TCustomList<T>.Notify(constref AValue: T; AAction: TCollectionNotification);
begin
  if Assigned(FOnNotify) then FOnNotify(Self, AValue, AAction);
end;

procedure TCustomList<T>.AppendItem(constref AValue: T);
var
  v: T;
begin
  v := AValue;   { AValue may be one of our own slots, which Grow moves }
  Grow(1);
  FItems[FLow + FLength] := v;
  Inc(FLength);
  Notify(v, cnAdded);
end;

{ AIndex counts from the first item }
function TCustomList<T>.TakeItem(AIndex: SizeInt; AAction: TCollectionNotification): T;
var
  at: SizeInt;
begin
  at := FLow + AIndex;
  Result := FItems[at];
  FItems[at] := Default(T);
  Dec(FLength);
  if AIndex = 0 then
  begin
    Inc(FLow);
    if FLength = 0 then FLow := 0;
  end
  else
    MoveItems(at + 1, at, FLength - AIndex);
  Notify(Result, AAction);
end;

function TCustomList<T>.DoGetEnumerator: TEnumerator<T>;
begin
  Result := TCustomListEnumerator<T>.Create(Self);
end;

procedure TCustomList<T>.Clear;
var
  old: array of T;
  i, lo, n: SizeInt;
begin
  old := FItems;
  FItems := nil;
  lo := FLow;
  n := FLength;
  FLow := 0;
  FLength := 0;
  for i := lo to lo + n - 1 do Notify(old[i], cnRemoved);
end;

procedure TCustomList<T>.TrimExcess;
begin
  SetCapacity(FLength);
end;

constructor TCustomListEnumerator<T>.Create(AList: TCustomList<T>);
begin
  FList := AList;
  FIndex := -1;
end;

function TCustomListEnumerator<T>.DoGetCurrent: T;
begin
  Result := FList.FItems[FList.FLow + FIndex];
end;

function TCustomListEnumerator<T>.DoMoveNext: Boolean;
begin
  Inc(FIndex);
  Result := FIndex < FList.FLength;
end;

{ TList }

function TList<T>.GetEnumerator: TEnumerator;
begin
  Result := TEnumerator.Create(Self);
end;

procedure TList<T>.InitializeList;
begin
end;

constructor TList<T>.Create;
begin
  InitializeList;
  FComparer := TComparer<T>.Default;
end;

constructor TList<T>.Create(const AComparer: IComparer<T>);
begin
  InitializeList;
  FComparer := AComparer;
end;

constructor TList<T>.Create(ACollection: TEnumerable<T>);
begin
  InitializeList;
  FComparer := TComparer<T>.Default;
  AddRange(ACollection);
end;

destructor TList<T>.Destroy;
begin
  Clear;
  inherited Destroy;
end;

function TList<T>.GetItem(AIndex: SizeInt): T;
begin
  if (AIndex < 0) or (AIndex >= FLength) then RangeError;
  Result := FItems[FLow + AIndex];
end;

procedure TList<T>.SetItem(AIndex: SizeInt; const AValue: T);
var
  old: T;
begin
  if (AIndex < 0) or (AIndex >= FLength) then RangeError;
  old := FItems[FLow + AIndex];
  FItems[FLow + AIndex] := AValue;
  Notify(old, cnRemoved);
  Notify(AValue, cnAdded);
end;

procedure TList<T>.SetCount(AValue: SizeInt);
begin
  if AValue < 0 then RangeError;
  if AValue < FLength then DeleteRange(AValue, FLength - AValue)
  else
  begin
    Grow(AValue - FLength);
    FLength := AValue;
  end;
end;

function TList<T>.Add(constref AValue: T): SizeInt;
begin
  Result := FLength;
  AppendItem(AValue);
end;

procedure TList<T>.AddRange(const AValues: array of T);
var
  i: SizeInt;
begin
  Grow(Length(AValues));
  for i := 0 to High(AValues) do Add(AValues[i]);
end;

procedure TList<T>.AddRange(ACollection: TEnumerable<T>);
var
  v: TArray<T>;
  i: SizeInt;
begin
  v := ACollection.ToArray;
  Grow(Length(v));
  for i := 0 to High(v) do Add(v[i]);
end;

procedure TList<T>.Insert(AIndex: SizeInt; constref AValue: T);
var
  v: T;
begin
  CheckIndex(AIndex, FLength + 1);
  v := AValue;
  Grow(1);
  MoveItems(FLow + AIndex, FLow + AIndex + 1, FLength - AIndex);
  FItems[FLow + AIndex] := v;
  Inc(FLength);
  Notify(v, cnAdded);
end;

procedure TList<T>.InsertRange(AIndex: SizeInt; const AValues: array of T);
var
  i, n: SizeInt;
  v: TArray<T>;
begin
  CheckIndex(AIndex, FLength + 1);
  n := Length(AValues);
  if n = 0 then Exit;
  SetLength(v, n);
  for i := 0 to n - 1 do v[i] := AValues[i];
  Grow(n);
  MoveItems(FLow + AIndex, FLow + AIndex + n, FLength - AIndex);
  for i := 0 to n - 1 do FItems[FLow + AIndex + i] := v[i];
  Inc(FLength, n);
  for i := 0 to n - 1 do Notify(v[i], cnAdded);
end;

procedure TList<T>.InsertRange(AIndex: SizeInt; ACollection: TEnumerable<T>);
begin
  InsertRange(AIndex, ACollection.ToArray);
end;

function TList<T>.Remove(constref AValue: T): SizeInt;
begin
  Result := IndexOf(AValue);
  if Result >= 0 then TakeItem(Result, cnRemoved);
end;

procedure TList<T>.Delete(AIndex: SizeInt);
begin
  CheckIndex(AIndex, FLength);
  TakeItem(AIndex, cnRemoved);
end;

procedure TList<T>.DeleteRange(AIndex, ACount: SizeInt);
var
  old: TArray<T>;
  i, at: SizeInt;
begin
  if ACount = 0 then Exit;
  if (ACount < 0) or (AIndex < 0) or (AIndex + ACount > FLength) then RangeError;
  SetLength(old, ACount);
  at := FLow + AIndex;
  for i := 0 to ACount - 1 do
  begin
    old[i] := FItems[at + i];
    FItems[at + i] := Default(T);
  end;
  MoveItems(at + ACount, at, FLength - AIndex - ACount);
  Dec(FLength, ACount);
  for i := 0 to ACount - 1 do Notify(old[i], cnRemoved);
end;

function TList<T>.ExtractIndex(const AIndex: SizeInt): T;
begin
  CheckIndex(AIndex, FLength);
  Result := TakeItem(AIndex, cnExtracted);
end;

function TList<T>.Extract(constref AValue: T): T;
var
  i: SizeInt;
begin
  i := IndexOf(AValue);
  if i < 0 then Result := Default(T)
  else Result := TakeItem(i, cnExtracted);
end;

procedure TList<T>.Exchange(AIndex1, AIndex2: SizeInt);
var
  v: T;
begin
  CheckIndex(AIndex1, FLength);
  CheckIndex(AIndex2, FLength);
  v := FItems[FLow + AIndex1];
  FItems[FLow + AIndex1] := FItems[FLow + AIndex2];
  FItems[FLow + AIndex2] := v;
end;

procedure TList<T>.Move(AIndex, ANewIndex: SizeInt);
var
  v: T;
begin
  if AIndex = ANewIndex then Exit;
  CheckIndex(AIndex, FLength);
  CheckIndex(ANewIndex, FLength);
  v := FItems[FLow + AIndex];
  FItems[FLow + AIndex] := Default(T);
  if ANewIndex > AIndex then
    MoveItems(FLow + AIndex + 1, FLow + AIndex, ANewIndex - AIndex)
  else
    MoveItems(FLow + ANewIndex, FLow + ANewIndex + 1, AIndex - ANewIndex);
  FItems[FLow + ANewIndex] := v;
end;

function TList<T>.First: T;
begin
  Result := GetItem(0);
end;

function TList<T>.Last: T;
begin
  Result := GetItem(FLength - 1);
end;

function TList<T>.Contains(constref AValue: T): Boolean;
begin
  Result := IndexOf(AValue) >= 0;
end;

function TList<T>.IndexOf(constref AValue: T): SizeInt;
var
  i: SizeInt;
begin
  for i := 0 to FLength - 1 do
    if FComparer.Compare(AValue, FItems[FLow + i]) = 0 then Exit(i);
  Result := -1;
end;

function TList<T>.LastIndexOf(constref AValue: T): SizeInt;
var
  i: SizeInt;
begin
  for i := FLength - 1 downto 0 do
    if FComparer.Compare(AValue, FItems[FLow + i]) = 0 then Exit(i);
  Result := -1;
end;

procedure TList<T>.Reverse;
var
  a, b: SizeInt;
  v: T;
begin
  a := FLow;
  b := FLow + FLength - 1;
  while a < b do
  begin
    v := FItems[a];
    FItems[a] := FItems[b];
    FItems[b] := v;
    Inc(a);
    Dec(b);
  end;
end;

{ TCustomArrayHelper<T> }

class procedure TCustomArrayHelper<T>.QuickSort(var AValues: array of T;
  ALeft, ARight: SizeInt; const AComparer: IComparer<T>);
var
  i, j: SizeInt;
  pivot, v: T;
begin
  while ALeft < ARight do
  begin
    i := ALeft;
    j := ARight;
    pivot := AValues[ALeft + (ARight - ALeft) div 2];
    repeat
      while AComparer.Compare(pivot, AValues[i]) > 0 do Inc(i);
      while AComparer.Compare(pivot, AValues[j]) < 0 do Dec(j);
      if i <= j then
      begin
        if i <> j then
        begin
          v := AValues[i];
          AValues[i] := AValues[j];
          AValues[j] := v;
        end;
        Inc(i);
        Dec(j);
      end;
    until i > j;
    if j - ALeft < ARight - i then
    begin
      QuickSort(AValues, ALeft, j, AComparer);
      ALeft := i;
    end
    else
    begin
      QuickSort(AValues, i, ARight, AComparer);
      ARight := j;
    end;
  end;
end;

class procedure TCustomArrayHelper<T>.Sort(var AValues: array of T);
begin
  QuickSort(AValues, 0, High(AValues), TComparer<T>.Default);
end;

class procedure TCustomArrayHelper<T>.Sort(var AValues: array of T; const AComparer: IComparer<T>);
begin
  QuickSort(AValues, 0, High(AValues), AComparer);
end;

class procedure TCustomArrayHelper<T>.Sort(var AValues: array of T; const AComparer: IComparer<T>;
  AIndex, ACount: SizeInt);
begin
  QuickSort(AValues, AIndex, AIndex + ACount - 1, AComparer);
end;

class function TCustomArrayHelper<T>.BinarySearch(constref AValues: array of T; constref AItem: T;
  out ASearchResult: TBinarySearchResult; const AComparer: IComparer<T>;
  AIndex, ACount: SizeInt): Boolean;
var
  lo, hi, m: SizeInt;
begin
  ASearchResult.FoundIndex := -1;
  ASearchResult.CandidateIndex := -1;
  ASearchResult.CompareResult := 0;
  Result := False;
  lo := AIndex;
  hi := AIndex + ACount - 1;
  while lo <= hi do
  begin
    m := lo + (hi - lo) div 2;
    ASearchResult.CandidateIndex := m;
    ASearchResult.CompareResult := AComparer.Compare(AValues[m], AItem);
    if ASearchResult.CompareResult = 0 then
    begin
      ASearchResult.FoundIndex := m;
      Exit(True);
    end;
    if lo = hi then Exit;
    if ASearchResult.CompareResult < 0 then lo := m + 1
    else hi := m;   { m stays a candidate }
  end;
end;

class function TCustomArrayHelper<T>.BinarySearch(constref AValues: array of T; constref AItem: T;
  out ASearchResult: TBinarySearchResult; const AComparer: IComparer<T>): Boolean;
begin
  Result := BinarySearch(AValues, AItem, ASearchResult, AComparer, 0, Length(AValues));
end;

class function TCustomArrayHelper<T>.BinarySearch(constref AValues: array of T; constref AItem: T;
  out ASearchResult: TBinarySearchResult): Boolean;
begin
  Result := BinarySearch(AValues, AItem, ASearchResult, TComparer<T>.Default, 0, Length(AValues));
end;

class function TCustomArrayHelper<T>.BinarySearch(constref AValues: array of T; constref AItem: T;
  out AFoundIndex: SizeInt; const AComparer: IComparer<T>; AIndex, ACount: SizeInt): Boolean;
var
  r: TBinarySearchResult;
begin
  Result := BinarySearch(AValues, AItem, r, AComparer, AIndex, ACount);
  AFoundIndex := r.FoundIndex;
end;

class function TCustomArrayHelper<T>.BinarySearch(constref AValues: array of T; constref AItem: T;
  out AFoundIndex: SizeInt; const AComparer: IComparer<T>): Boolean;
begin
  Result := BinarySearch(AValues, AItem, AFoundIndex, AComparer, 0, Length(AValues));
end;

class function TCustomArrayHelper<T>.BinarySearch(constref AValues: array of T; constref AItem: T;
  out AFoundIndex: SizeInt): Boolean;
begin
  Result := BinarySearch(AValues, AItem, AFoundIndex, TComparer<T>.Default, 0, Length(AValues));
end;

{ positions in FItems; the longer part is left to the loop, so the depth stays
  logarithmic }
procedure TList<T>.QuickSort(ALeft, ARight: SizeInt; const AComparer: IComparer<T>);
var
  i, j: SizeInt;
  pivot, v: T;
begin
  while ALeft < ARight do
  begin
    i := ALeft;
    j := ARight;
    pivot := FItems[ALeft + (ARight - ALeft) div 2];
    repeat
      while AComparer.Compare(pivot, FItems[i]) > 0 do Inc(i);
      while AComparer.Compare(pivot, FItems[j]) < 0 do Dec(j);
      if i <= j then
      begin
        if i <> j then
        begin
          v := FItems[i];
          FItems[i] := FItems[j];
          FItems[j] := v;
        end;
        Inc(i);
        Dec(j);
      end;
    until i > j;
    if j - ALeft < ARight - i then
    begin
      QuickSort(ALeft, j, AComparer);
      ALeft := i;
    end
    else
    begin
      QuickSort(i, ARight, AComparer);
      ARight := j;
    end;
  end;
end;

procedure TList<T>.Sort;
begin
  QuickSort(FLow, FLow + FLength - 1, FComparer);
end;

procedure TList<T>.Sort(const AComparer: IComparer<T>);
begin
  QuickSort(FLow, FLow + FLength - 1, AComparer);
end;

function TList<T>.BinarySearch(constref AItem: T; out AIndex: SizeInt): Boolean;
begin
  Result := BinarySearch(AItem, AIndex, FComparer);
end;

function TList<T>.BinarySearch(constref AItem: T; out AIndex: SizeInt;
  const AComparer: IComparer<T>): Boolean;
var
  lo, hi, mid: SizeInt;
  c: Integer;
begin
  AIndex := -1;
  Result := False;
  lo := 0;
  hi := FLength - 1;
  while lo <= hi do
  begin
    mid := lo + (hi - lo) div 2;
    c := AComparer.Compare(FItems[FLow + mid], AItem);
    if c = 0 then
    begin
      AIndex := mid;
      Exit(True);
    end;
    if c < 0 then lo := mid + 1
    else if lo = hi then Break
    else hi := mid;
  end;
end;

{ TSortedList }

procedure TSortedList<T>.InitializeList;
begin
  FSortStyle := cssAuto;
end;

procedure TSortedList<T>.CheckUnsorted;
begin
  if FSortStyle = cssAuto then
    raise EListError.Create('Operation not allowed on sorted list');
end;

function TSortedList<T>.GetSorted: Boolean;
begin
  Result := FSortStyle <> cssNone;
end;

procedure TSortedList<T>.SetSorted(AValue: Boolean);
begin
  if AValue then SetSortStyle(cssAuto) else SetSortStyle(cssNone);
end;

procedure TSortedList<T>.SetSortStyle(AValue: TCollectionSortStyle);
begin
  if AValue = FSortStyle then Exit;
  if AValue = cssAuto then Sort;
  FSortStyle := AValue;
end;

function TSortedList<T>.Add(constref AValue: T): SizeInt;
var
  lo, hi, mid: SizeInt;
  c: Integer;
begin
  if FSortStyle <> cssAuto then Exit(inherited Add(AValue));
  lo := 0;
  hi := FLength;
  while lo < hi do
  begin
    mid := lo + (hi - lo) div 2;
    c := FComparer.Compare(FItems[FLow + mid], AValue);
    if (c = 0) and (FDuplicates <> dupAccept) then
    begin
      if FDuplicates = dupError then
        raise EListError.Create('Collection does not allow duplicates');
      Exit(mid);
    end;
    if c < 0 then lo := mid + 1 else hi := mid;
  end;
  Result := lo;
  inherited Insert(lo, AValue);
end;

procedure TSortedList<T>.Insert(AIndex: SizeInt; constref AValue: T);
begin
  CheckUnsorted;
  inherited Insert(AIndex, AValue);
end;

procedure TSortedList<T>.Exchange(AIndex1, AIndex2: SizeInt);
begin
  CheckUnsorted;
  inherited Exchange(AIndex1, AIndex2);
end;

procedure TSortedList<T>.Move(AIndex, ANewIndex: SizeInt);
begin
  CheckUnsorted;
  inherited Move(AIndex, ANewIndex);
end;

function TSortedList<T>.ConsistencyCheck(ARaiseException: Boolean): Boolean;
var
  i: SizeInt;
  c: Integer;
begin
  Result := True;
  if not Sorted then Exit;
  for i := 0 to FLength - 2 do
  begin
    c := FComparer.Compare(FItems[FLow + i], FItems[FLow + i + 1]);
    if (c < 0) or ((c = 0) and (FDuplicates = dupAccept)) then Continue;
    if not ARaiseException then Exit(False);
    if c = 0 then raise EListError.Create('Collection does not allow duplicates');
    raise EListError.Create('Collection inconsistency');
  end;
end;

{ TObjectList }

constructor TObjectList<T>.Create(AOwnsObjects: Boolean);
begin
  inherited Create;
  FOwnsObjects := AOwnsObjects;
end;

constructor TObjectList<T>.Create(const AComparer: IComparer<T>; AOwnsObjects: Boolean);
begin
  inherited Create(AComparer);
  FOwnsObjects := AOwnsObjects;
end;

constructor TObjectList<T>.Create(ACollection: TEnumerable<T>; AOwnsObjects: Boolean);
begin
  inherited Create(ACollection);
  FOwnsObjects := AOwnsObjects;
end;

procedure TObjectList<T>.Notify(constref AValue: T; AAction: TCollectionNotification);
begin
  inherited Notify(AValue, AAction);
  if FOwnsObjects and (AAction = cnRemoved) then TObject(AValue).Free;
end;

{ TQueue }

function TQueue<T>.GetEnumerator: TEnumerator;
begin
  Result := TEnumerator.Create(Self);
end;

constructor TQueue<T>.Create;
begin
end;

constructor TQueue<T>.Create(ACollection: TEnumerable<T>);
var
  v: TArray<T>;
  i: SizeInt;
begin
  v := ACollection.ToArray;
  for i := 0 to High(v) do Enqueue(v[i]);
end;

destructor TQueue<T>.Destroy;
begin
  Clear;
  inherited Destroy;
end;

procedure TQueue<T>.Enqueue(constref AValue: T);
begin
  AppendItem(AValue);
end;

function TQueue<T>.Dequeue: T;
begin
  CheckIndex(0, FLength);
  Result := TakeItem(0, cnRemoved);
end;

function TQueue<T>.Extract: T;
begin
  CheckIndex(0, FLength);
  Result := TakeItem(0, cnExtracted);
end;

function TQueue<T>.Peek: T;
begin
  CheckIndex(0, FLength);
  Result := FItems[FLow];
end;

constructor TObjectQueue<T>.Create(AOwnsObjects: Boolean);
begin
  FOwnsObjects := AOwnsObjects;
end;

constructor TObjectQueue<T>.Create(ACollection: TEnumerable<T>; AOwnsObjects: Boolean);
begin
  inherited Create(ACollection);
  FOwnsObjects := AOwnsObjects;
end;

procedure TObjectQueue<T>.Notify(constref AValue: T; AAction: TCollectionNotification);
begin
  inherited Notify(AValue, AAction);
  if FOwnsObjects and (AAction = cnRemoved) then TObject(AValue).Free;
end;

procedure TObjectQueue<T>.Dequeue;
begin
  inherited Dequeue;
end;

{ TStack }

function TStack<T>.GetEnumerator: TEnumerator;
begin
  Result := TEnumerator.Create(Self);
end;

constructor TStack<T>.Create;
begin
end;

constructor TStack<T>.Create(ACollection: TEnumerable<T>);
var
  v: TArray<T>;
  i: SizeInt;
begin
  v := ACollection.ToArray;
  for i := 0 to High(v) do Push(v[i]);
end;

procedure TStack<T>.Clear;
begin
  while FLength > 0 do Pop;
end;

destructor TStack<T>.Destroy;
begin
  Clear;
  inherited Destroy;
end;

procedure TStack<T>.Push(constref AValue: T);
begin
  AppendItem(AValue);
end;

function TStack<T>.Pop: T;
begin
  CheckIndex(0, FLength);
  Result := TakeItem(FLength - 1, cnRemoved);
end;

function TStack<T>.Extract: T;
begin
  CheckIndex(0, FLength);
  Result := TakeItem(FLength - 1, cnExtracted);
end;

function TStack<T>.Peek: T;
begin
  CheckIndex(0, FLength);
  Result := FItems[FLow + FLength - 1];
end;

constructor TObjectStack<T>.Create(AOwnsObjects: Boolean);
begin
  FOwnsObjects := AOwnsObjects;
end;

constructor TObjectStack<T>.Create(ACollection: TEnumerable<T>; AOwnsObjects: Boolean);
begin
  inherited Create(ACollection);
  FOwnsObjects := AOwnsObjects;
end;

procedure TObjectStack<T>.Notify(constref AValue: T; AAction: TCollectionNotification);
begin
  inherited Notify(AValue, AAction);
  if FOwnsObjects and (AAction = cnRemoved) then TObject(AValue).Free;
end;

function TObjectStack<T>.Pop: T;
begin
  Result := inherited Pop;
end;

{ TPair }

class function TPair<TKey, TValue>.Create(AKey: TKey; AValue: TValue): TPair<TKey, TValue>;
begin
  Result.Key := AKey;
  Result.Value := AValue;
end;

{ THashIndex }

procedure THashIndex.Clear;
begin
  FHeads := nil;
  FNext := nil;
  FHashes := nil;
  FCount := 0;
end;

{ ABuckets is a power of two }
procedure THashIndex.Rebuild(ABuckets: LongInt);
var
  i, b: LongInt;
begin
  SetLength(FHeads, ABuckets);
  for i := 0 to ABuckets - 1 do FHeads[i] := -1;
  SetLength(FNext, ABuckets);
  SetLength(FHashes, ABuckets);
  for i := 0 to FCount - 1 do
  begin
    b := FHashes[i] and UInt32(ABuckets - 1);
    FNext[i] := FHeads[b];
    FHeads[b] := i;
  end;
end;

procedure THashIndex.Reserve(ACount: LongInt);
var
  n: LongInt;
begin
  if ACount <= Length(FHeads) then Exit;
  n := 8;
  while n < ACount do n := n * 2;
  Rebuild(n);
end;

procedure THashIndex.Append(AHash: UInt32);
var
  b: LongInt;
begin
  Reserve(FCount + 1);
  b := AHash and UInt32(Length(FHeads) - 1);
  FHashes[FCount] := AHash;
  FNext[FCount] := FHeads[b];
  FHeads[b] := FCount;
  Inc(FCount);
end;

procedure THashIndex.Unlink(APos: LongInt);
var
  b, p: LongInt;
begin
  b := FHashes[APos] and UInt32(Length(FHeads) - 1);
  p := FHeads[b];
  if p = APos then
  begin
    FHeads[b] := FNext[APos];
    Exit;
  end;
  while FNext[p] <> APos do p := FNext[p];
  FNext[p] := FNext[APos];
end;

procedure THashIndex.Remove(APos: LongInt);
var
  b, last: LongInt;
begin
  Unlink(APos);
  last := FCount - 1;
  if APos <> last then
  begin
    Unlink(last);
    FHashes[APos] := FHashes[last];
    b := FHashes[APos] and UInt32(Length(FHeads) - 1);
    FNext[APos] := FHeads[b];
    FHeads[b] := APos;
  end;
  FCount := last;
end;

function THashIndex.First(AHash: UInt32): LongInt;
begin
  if FCount = 0 then Exit(-1);
  Result := FHeads[AHash and UInt32(Length(FHeads) - 1)];
  while (Result >= 0) and (FHashes[Result] <> AHash) do Result := FNext[Result];
end;

function THashIndex.Next(APos: LongInt; AHash: UInt32): LongInt;
begin
  Result := FNext[APos];
  while (Result >= 0) and (FHashes[Result] <> AHash) do Result := FNext[Result];
end;

{ TDictionary }

procedure TDictionary<TKey, TValue>.Init(ACapacity: SizeInt; const AComparer: IEqualityComparer<TKey>);
begin
  if ACapacity < 0 then RangeError;
  FIndex := THashIndex.Create;
  FComparer := AComparer;
  if ACapacity > 0 then SetCapacity(ACapacity);
end;

constructor TDictionary<TKey, TValue>.Create;
begin
  Init(0, TEqualityComparer<TKey>.Default);
end;

constructor TDictionary<TKey, TValue>.Create(ACapacity: SizeInt);
begin
  Init(ACapacity, TEqualityComparer<TKey>.Default);
end;

constructor TDictionary<TKey, TValue>.Create(const AComparer: IEqualityComparer<TKey>);
begin
  Init(0, AComparer);
end;

constructor TDictionary<TKey, TValue>.Create(ACapacity: SizeInt; const AComparer: IEqualityComparer<TKey>);
begin
  Init(ACapacity, AComparer);
end;

destructor TDictionary<TKey, TValue>.Destroy;
begin
  Clear;
  FKeys.Free;
  FValues.Free;
  FIndex.Free;
  inherited Destroy;
end;

function TDictionary<TKey, TValue>.Find(constref AKey: TKey; out AHash: UInt32): SizeInt;
begin
  AHash := FComparer.GetHashCode(AKey);
  Result := FIndex.First(AHash);
  while (Result >= 0) and not FComparer.Equals(FKeyItems[Result], AKey) do
    Result := FIndex.Next(Result, AHash);
end;

procedure TDictionary<TKey, TValue>.KeyNotify(constref AKey: TKey; AAction: TCollectionNotification);
begin
  if Assigned(FOnKeyNotify) then FOnKeyNotify(Self, AKey, AAction);
end;

procedure TDictionary<TKey, TValue>.ValueNotify(constref AValue: TValue; AAction: TCollectionNotification);
begin
  if Assigned(FOnValueNotify) then FOnValueNotify(Self, AValue, AAction);
end;

function TDictionary<TKey, TValue>.GetCapacity: SizeInt;
begin
  Result := Length(FKeyItems);
end;

procedure TDictionary<TKey, TValue>.SetCapacity(AValue: SizeInt);
begin
  if AValue < FCount then RangeError;
  SetLength(FKeyItems, AValue);
  SetLength(FValueItems, AValue);
  FIndex.Reserve(AValue);
end;

procedure TDictionary<TKey, TValue>.Store(constref AKey: TKey; constref AValue: TValue; AHash: UInt32);
var
  k: TKey;
  v: TValue;
  n: SizeInt;
begin
  k := AKey;
  v := AValue;
  if FCount = Length(FKeyItems) then
  begin
    n := FCount + FCount div 2;
    if n < 4 then n := 4;
    SetLength(FKeyItems, n);
    SetLength(FValueItems, n);
  end;
  FKeyItems[FCount] := k;
  FValueItems[FCount] := v;
  FIndex.Append(AHash);
  Inc(FCount);
  KeyNotify(k, cnAdded);
  ValueNotify(v, cnAdded);
end;

procedure TDictionary<TKey, TValue>.Replace(APos: SizeInt; constref AValue: TValue);
var
  old, v: TValue;
begin
  old := FValueItems[APos];
  v := AValue;
  FValueItems[APos] := v;
  ValueNotify(old, cnRemoved);
  ValueNotify(v, cnAdded);
end;

procedure TDictionary<TKey, TValue>.Drop(APos: SizeInt; AAction: TCollectionNotification);
var
  k: TKey;
  v: TValue;
  last: SizeInt;
begin
  k := FKeyItems[APos];
  v := FValueItems[APos];
  last := FCount - 1;
  if APos <> last then
  begin
    FKeyItems[APos] := FKeyItems[last];
    FValueItems[APos] := FValueItems[last];
  end;
  FKeyItems[last] := Default(TKey);
  FValueItems[last] := Default(TValue);
  FIndex.Remove(APos);
  FCount := last;
  KeyNotify(k, AAction);
  ValueNotify(v, AAction);
end;

function TDictionary<TKey, TValue>.GetItem(const AKey: TKey): TValue;
var
  h: UInt32;
  i: SizeInt;
begin
  i := Find(AKey, h);
  if i < 0 then raise EListError.Create(SNoKey);
  Result := FValueItems[i];
end;

procedure TDictionary<TKey, TValue>.SetItem(const AKey: TKey; const AValue: TValue);
var
  h: UInt32;
  i: SizeInt;
begin
  i := Find(AKey, h);
  if i < 0 then raise EListError.Create(SNoItem);
  Replace(i, AValue);
end;

procedure TDictionary<TKey, TValue>.Add(constref APair: TPair<TKey, TValue>);
begin
  Add(APair.Key, APair.Value);
end;

function TDictionary<TKey, TValue>.TryAdd(constref AKey: TKey; constref AValue: TValue): Boolean;
var
  h: UInt32;
begin
  Result := Find(AKey, h) < 0;
  if Result then Store(AKey, AValue, h);
end;

procedure TDictionary<TKey, TValue>.Add(constref AKey: TKey; constref AValue: TValue);
var
  h: UInt32;
begin
  if Find(AKey, h) >= 0 then raise EListError.Create(SDuplicates);
  Store(AKey, AValue, h);
end;

procedure TDictionary<TKey, TValue>.AddOrSetValue(constref AKey: TKey; constref AValue: TValue);
var
  h: UInt32;
  i: SizeInt;
begin
  i := Find(AKey, h);
  if i < 0 then Store(AKey, AValue, h) else Replace(i, AValue);
end;

procedure TDictionary<TKey, TValue>.Remove(constref AKey: TKey);
var
  h: UInt32;
  i: SizeInt;
begin
  i := Find(AKey, h);
  if i >= 0 then Drop(i, cnRemoved);
end;

function TDictionary<TKey, TValue>.ExtractPair(constref AKey: TKey): TPair<TKey, TValue>;
var
  h: UInt32;
  i: SizeInt;
begin
  i := Find(AKey, h);
  if i < 0 then Exit(Default(TPair<TKey, TValue>));
  Result.Key := FKeyItems[i];
  Result.Value := FValueItems[i];
  Drop(i, cnExtracted);
end;

procedure TDictionary<TKey, TValue>.Clear;
var
  ks: array of TKey;
  vs: array of TValue;
  i, n: SizeInt;
begin
  ks := FKeyItems;
  vs := FValueItems;
  n := FCount;
  FKeyItems := nil;
  FValueItems := nil;
  FCount := 0;
  FIndex.Clear;
  for i := n - 1 downto 0 do
  begin
    KeyNotify(ks[i], cnRemoved);
    ValueNotify(vs[i], cnRemoved);
  end;
end;

procedure TDictionary<TKey, TValue>.TrimExcess;
begin
  SetCapacity(FCount);
end;

function TDictionary<TKey, TValue>.TryGetValue(constref AKey: TKey; out AValue: TValue): Boolean;
var
  h: UInt32;
  i: SizeInt;
begin
  i := Find(AKey, h);
  Result := i >= 0;
  if Result then AValue := FValueItems[i] else AValue := Default(TValue);
end;

function TDictionary<TKey, TValue>.ContainsKey(constref AKey: TKey): Boolean;
var
  h: UInt32;
begin
  Result := Find(AKey, h) >= 0;
end;

function TDictionary<TKey, TValue>.ContainsValue(constref AValue: TValue): Boolean;
var
  c: IEqualityComparer<TValue>;
  i: SizeInt;
begin
  c := TEqualityComparer<TValue>.Default;
  for i := 0 to FCount - 1 do
    if c.Equals(AValue, FValueItems[i]) then Exit(True);
  Result := False;
end;

function TDictionary<TKey, TValue>.GetKeys: TKeyCollection;
begin
  if FKeys = nil then FKeys := TKeyCollection.Create(Self);
  Result := FKeys;
end;

function TDictionary<TKey, TValue>.GetValues: TValueCollection;
begin
  if FValues = nil then FValues := TValueCollection.Create(Self);
  Result := FValues;
end;

function TDictionary<TKey, TValue>.DoGetEnumerator: TEnumerator<TPair<TKey, TValue>>;
begin
  Result := TDictionaryPairEnumerator<TKey, TValue>.Create(Self);
end;

constructor TDictionary<TKey, TValue>.TKeyCollection.Create(AOwner: TDictionary<TKey, TValue>);
begin
  FOwner := AOwner;
end;

function TDictionary<TKey, TValue>.TKeyCollection.GetCount: SizeInt;
begin
  Result := FOwner.Count;
end;

function TDictionary<TKey, TValue>.TKeyCollection.DoGetEnumerator: TEnumerator<TKey>;
begin
  Result := TDictionaryKeyEnumerator<TKey, TValue>.Create(FOwner);
end;

constructor TDictionary<TKey, TValue>.TValueCollection.Create(AOwner: TDictionary<TKey, TValue>);
begin
  FOwner := AOwner;
end;

function TDictionary<TKey, TValue>.TValueCollection.GetCount: SizeInt;
begin
  Result := FOwner.Count;
end;

function TDictionary<TKey, TValue>.TValueCollection.DoGetEnumerator: TEnumerator<TValue>;
begin
  Result := TDictionaryValueEnumerator<TKey, TValue>.Create(FOwner);
end;

constructor TDictionaryPairEnumerator<TKey, TValue>.Create(AOwner: TDictionary<TKey, TValue>);
begin
  FOwner := AOwner;
  FPos := -1;
end;

function TDictionaryPairEnumerator<TKey, TValue>.DoGetCurrent: TPair<TKey, TValue>;
begin
  Result.Key := FOwner.FKeyItems[FPos];
  Result.Value := FOwner.FValueItems[FPos];
end;

function TDictionaryPairEnumerator<TKey, TValue>.DoMoveNext: Boolean;
begin
  Inc(FPos);
  Result := FPos < FOwner.FCount;
end;

constructor TDictionaryKeyEnumerator<TKey, TValue>.Create(AOwner: TDictionary<TKey, TValue>);
begin
  FOwner := AOwner;
  FPos := -1;
end;

function TDictionaryKeyEnumerator<TKey, TValue>.DoGetCurrent: TKey;
begin
  Result := FOwner.FKeyItems[FPos];
end;

function TDictionaryKeyEnumerator<TKey, TValue>.DoMoveNext: Boolean;
begin
  Inc(FPos);
  Result := FPos < FOwner.FCount;
end;

constructor TDictionaryValueEnumerator<TKey, TValue>.Create(AOwner: TDictionary<TKey, TValue>);
begin
  FOwner := AOwner;
  FPos := -1;
end;

function TDictionaryValueEnumerator<TKey, TValue>.DoGetCurrent: TValue;
begin
  Result := FOwner.FValueItems[FPos];
end;

function TDictionaryValueEnumerator<TKey, TValue>.DoMoveNext: Boolean;
begin
  Inc(FPos);
  Result := FPos < FOwner.FCount;
end;

{ TObjectDictionary }

constructor TObjectDictionary<TKey, TValue>.Create(AOwnerships: TDictionaryOwnerships);
begin
  inherited Create;
  FOwnerships := AOwnerships;
end;

constructor TObjectDictionary<TKey, TValue>.Create(AOwnerships: TDictionaryOwnerships; ACapacity: SizeInt);
begin
  inherited Create(ACapacity);
  FOwnerships := AOwnerships;
end;

constructor TObjectDictionary<TKey, TValue>.Create(AOwnerships: TDictionaryOwnerships;
  const AComparer: IEqualityComparer<TKey>);
begin
  inherited Create(AComparer);
  FOwnerships := AOwnerships;
end;

procedure TObjectDictionary<TKey, TValue>.KeyNotify(constref AKey: TKey; AAction: TCollectionNotification);
begin
  inherited KeyNotify(AKey, AAction);
  if (doOwnsKeys in FOwnerships) and (AAction = cnRemoved) then PObj(@AKey)^.Free;
end;

procedure TObjectDictionary<TKey, TValue>.ValueNotify(constref AValue: TValue; AAction: TCollectionNotification);
begin
  inherited ValueNotify(AValue, AAction);
  if (doOwnsValues in FOwnerships) and (AAction = cnRemoved) then PObj(@AValue)^.Free;
end;

{ THashSet }

constructor THashSet<T>.Create;
begin
  FIndex := THashIndex.Create;
  FComparer := TEqualityComparer<T>.Default;
end;

constructor THashSet<T>.Create(const AComparer: IEqualityComparer<T>);
begin
  FIndex := THashIndex.Create;
  FComparer := AComparer;
end;

constructor THashSet<T>.Create(ACollection: TEnumerable<T>);
begin
  Create;
  AddRange(ACollection);
end;

destructor THashSet<T>.Destroy;
begin
  Clear;
  FIndex.Free;
  inherited Destroy;
end;

function THashSet<T>.Find(constref AValue: T; out AHash: UInt32): SizeInt;
begin
  AHash := FComparer.GetHashCode(AValue);
  Result := FIndex.First(AHash);
  while (Result >= 0) and not FComparer.Equals(FItems[Result], AValue) do
    Result := FIndex.Next(Result, AHash);
end;

function THashSet<T>.Add(constref AValue: T): Boolean;
var
  h: UInt32;
begin
  if Find(AValue, h) >= 0 then Exit(False);
  FIndex.Append(h);
  AppendItem(AValue);
  Result := True;
end;

procedure THashSet<T>.AddRange(const AValues: array of T);
var
  i: SizeInt;
begin
  for i := 0 to High(AValues) do Add(AValues[i]);
end;

procedure THashSet<T>.AddRange(ACollection: TEnumerable<T>);
var
  v: TArray<T>;
  i: SizeInt;
begin
  v := ACollection.ToArray;
  for i := 0 to High(v) do Add(v[i]);
end;

function THashSet<T>.Remove(constref AValue: T): Boolean;
var
  h: UInt32;
  i, last: SizeInt;
  v: T;
begin
  i := Find(AValue, h);
  if i < 0 then Exit(False);
  FIndex.Remove(i);
  last := FLength - 1;
  if i <> last then
  begin
    { the last one takes its place, as in the index }
    v := FItems[i];
    FItems[i] := FItems[last];
    FItems[last] := v;
  end;
  if last = 0 then TakeItem(0, cnRemoved) else TakeItem(last, cnRemoved);
  Result := True;
end;

function THashSet<T>.Extract(constref AValue: T): T;
var
  h: UInt32;
  i: SizeInt;
begin
  i := Find(AValue, h);
  if i < 0 then Exit(Default(T));
  Result := FItems[i];
  Remove(AValue);
end;

procedure THashSet<T>.Clear;
begin
  FIndex.Clear;
  inherited Clear;
end;

function THashSet<T>.Contains(constref AValue: T): Boolean;
var
  h: UInt32;
begin
  Result := Find(AValue, h) >= 0;
end;

procedure THashSet<T>.UnionWith(AOther: THashSet<T>);
begin
  AddRange(AOther);
end;

procedure THashSet<T>.IntersectWith(AOther: THashSet<T>);
var
  v: TArray<T>;
  i: SizeInt;
begin
  v := ToArray;
  for i := 0 to High(v) do
    if not AOther.Contains(v[i]) then Remove(v[i]);
end;

procedure THashSet<T>.ExceptWith(AOther: THashSet<T>);
var
  v: TArray<T>;
  i: SizeInt;
begin
  v := AOther.ToArray;
  for i := 0 to High(v) do Remove(v[i]);
end;

procedure THashSet<T>.SymmetricExceptWith(AOther: THashSet<T>);
var
  v: TArray<T>;
  i: SizeInt;
begin
  v := AOther.ToArray;
  for i := 0 to High(v) do
    if not Remove(v[i]) then Add(v[i]);
end;

end.
