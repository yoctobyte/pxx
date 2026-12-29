{ SPDX-License-Identifier: Zlib }
unit Contnrs;
{$MODE PXX}   { our dialect; the FPC-parity strict-* flags do not judge this file }
{ The containers of FPC's Contnrs, own code; names, orders and errors are
  fpc's, checked against it.

    TFPObjectList, TObjectList, TComponentList, TClassList   lists
    TStack, TQueue, TObjectStack, TObjectQueue                over TOrderedList
    TFPHashList, TFPHashObjectList, TFPHashObject             lists by name
    TFPDataHashTable, TFPStringHashTable, TFPObjectHashTable  tables by string
    TBucketList, TObjectBucketList                            pointer to pointer

  Names in the hash lists are whole strings (fpc cuts them at 255 characters).
  Not here: ShowStatistics, and TFPHashList's Strs. }

interface

uses sysutils, classes;

type
  { written out, not `= classes.TListSortCompare`: older compilers cannot call
    through an alias of a procedural type }
  TListSortCompare = function(Item1, Item2: Pointer): Integer;

  TObjectListCallback = procedure(data: TObject; arg: Pointer) of object;
  TObjectListStaticCallback = procedure(data: TObject; arg: Pointer);

  TFPObjectList = class(TObject)
  private
    FList: TFPList;
    FFreeObjects: Boolean;
    function GetCount: Integer;
    procedure SetCount(const AValue: Integer);
  protected
    function GetItem(Index: Integer): TObject;
    procedure SetItem(Index: Integer; AObject: TObject);
    procedure SetCapacity(NewCapacity: Integer);
    function GetCapacity: Integer;
  public
    constructor Create; overload;
    constructor Create(FreeObjects: Boolean); overload;
    destructor Destroy; override;
    function Add(AObject: TObject): Integer;
    procedure Clear;
    procedure Delete(Index: Integer);
    procedure Exchange(Index1, Index2: Integer);
    function Expand: TFPObjectList;
    { takes the item out without freeing it, owned or not }
    function Extract(Item: TObject): TObject;
    function Remove(AObject: TObject): Integer;
    function IndexOf(AObject: TObject): Integer;
    function FindInstanceOf(AClass: TClass; AExact: Boolean; AStartAt: Integer): Integer;
    procedure Insert(Index: Integer; AObject: TObject);
    function First: TObject;
    function Last: TObject;
    procedure Move(CurIndex, NewIndex: Integer);
    procedure Assign(Obj: TFPObjectList);
    procedure Pack;
    procedure Sort(Compare: TListSortCompare);
    procedure ForEachCall(proc2call: TObjectListCallback; arg: Pointer); overload;
    procedure ForEachCall(proc2call: TObjectListStaticCallback; arg: Pointer); overload;
    property Capacity: Integer read GetCapacity write SetCapacity;
    property Count: Integer read GetCount write SetCount;
    property OwnsObjects: Boolean read FFreeObjects write FFreeObjects;
    property Items[Index: Integer]: TObject read GetItem write SetItem; default;
    property List: TFPList read FList;
  end;

  TObjectList = class(TList)
  private
    FFreeObjects: Boolean;
  protected
    procedure Notify(Ptr: Pointer; Action: TListNotification); override;
    function GetItem(Index: Integer): TObject;
    procedure SetItem(Index: Integer; AObject: TObject);
  public
    constructor Create; overload;
    constructor Create(FreeObjects: Boolean); overload;
    function Add(AObject: TObject): Integer;
    function Extract(Item: TObject): TObject;
    function Remove(AObject: TObject): Integer;
    function IndexOf(AObject: TObject): Integer;
    function FindInstanceOf(AClass: TClass; AExact: Boolean; AStartAt: Integer): Integer;
    procedure Insert(Index: Integer; AObject: TObject);
    function First: TObject;
    function Last: TObject;
    property OwnsObjects: Boolean read FFreeObjects write FFreeObjects;
    property Items[Index: Integer]: TObject read GetItem write SetItem; default;
  end;

  { A component freed elsewhere leaves the list by itself. }
  TComponentList = class(TObjectList)
  private
    FNotifier: TComponent;
  protected
    procedure Notify(Ptr: Pointer; Action: TListNotification); override;
    function GetItems(Index: Integer): TComponent;
    procedure SetItems(Index: Integer; AComponent: TComponent);
    procedure HandleFreeNotify(Sender: TObject; AComponent: TComponent);
  public
    destructor Destroy; override;
    function Add(AComponent: TComponent): Integer;
    function Extract(Item: TComponent): TComponent;
    function Remove(AComponent: TComponent): Integer;
    function IndexOf(AComponent: TComponent): Integer;
    function First: TComponent;
    function Last: TComponent;
    procedure Insert(Index: Integer; AComponent: TComponent);
    property Items[Index: Integer]: TComponent read GetItems write SetItems; default;
  end;

  TClassList = class(TList)
  protected
    function GetItems(Index: Integer): TClass;
    procedure SetItems(Index: Integer; AClass: TClass);
  public
    function Add(AClass: TClass): Integer;
    function Extract(Item: TClass): TClass;
    function Remove(AClass: TClass): Integer;
    function IndexOf(AClass: TClass): Integer;
    function First: TClass;
    function Last: TClass;
    procedure Insert(Index: Integer; AClass: TClass);
    property Items[Index: Integer]: TClass read GetItems write SetItems; default;
  end;

  { The next item to come out is the last of List. }
  TOrderedList = class(TObject)
  private
    FList: TList;
  protected
    procedure PushItem(AItem: Pointer); virtual; abstract;
    function PopItem: Pointer; virtual;
    function PeekItem: Pointer; virtual;
    property List: TList read FList;
  public
    constructor Create;
    destructor Destroy; override;
    function Count: Integer;
    function AtLeast(ACount: Integer): Boolean;
    function Push(AItem: Pointer): Pointer;
    function Pop: Pointer;
    function Peek: Pointer;
  end;

  TStack = class(TOrderedList)
  protected
    procedure PushItem(AItem: Pointer); override;
  end;

  TObjectStack = class(TStack)
  public
    function Push(AObject: TObject): TObject;
    function Pop: TObject;
    function Peek: TObject;
  end;

  TQueue = class(TOrderedList)
  protected
    procedure PushItem(AItem: Pointer); override;
  end;

  TObjectQueue = class(TQueue)
  public
    function Push(AObject: TObject): TObject;
    function Pop: TObject;
    function Peek: TObject;
  end;

  { one slot of TFPHashList }
  THashItem = record
    HashValue: LongWord;
    NextIndex: Integer;      { the next slot of the same chain, or -1 }
    Data: Pointer;
    Name: string;
  end;
  PHashItem = ^THashItem;
  THashItemList = array[0..MaxInt div 64] of THashItem;   { a type bound only }
  PHashItemList = ^THashItemList;

  { Items in the order they were added, found by name through hash chains. Of
    two equal names the last one added is found; an item whose data is nil is
    not found at all. }
  TFPHashList = class(TObject)
  private
    FSlots: array of THashItem;
    FCount: Integer;
    FTable: array of Integer;   { head of each chain, or -1 }
    FStale: Boolean;            { positions changed: chains must be made again }
    procedure Link(Index: Integer);
    procedure ReHash;
    procedure CheckIndex(Index: Integer);
    function GetCapacity: Integer;
    function GetHashItems: PHashItemList;
  protected
    function Get(Index: Integer): Pointer;
    procedure Put(Index: Integer; Item: Pointer);
    procedure SetCapacity(NewCapacity: Integer);
    procedure SetCount(NewCount: Integer);
  public
    constructor Create;
    destructor Destroy; override;
    function Add(const AName: string; Item: Pointer): Integer;
    procedure Clear;
    function NameOfIndex(Index: Integer): string;
    function HashOfIndex(Index: Integer): LongWord;
    function GetNextCollision(Index: Integer): Integer;
    procedure Delete(Index: Integer);
    class procedure Error(const Msg: string; Data: PtrInt);
    function Expand: TFPHashList;
    function Extract(Item: Pointer): Pointer;
    function IndexOf(Item: Pointer): Integer;
    function Find(const AName: string): Pointer;
    function FindIndexOf(const AName: string): Integer;
    function FindWithHash(const AName: string; AHash: LongWord): Pointer;
    function Rename(const AOldName, ANewName: string): Integer;
    function Remove(Item: Pointer): Integer;
    procedure Pack;
    procedure ForEachCall(proc2call: TListCallback; arg: Pointer); overload;
    procedure ForEachCall(proc2call: TListStaticCallback; arg: Pointer); overload;
    property Capacity: Integer read GetCapacity write SetCapacity;
    property Count: Integer read FCount write SetCount;
    property Items[Index: Integer]: Pointer read Get write Put; default;
    { the slots themselves, List^[i].Data; good until the next Add or Delete }
    property List: PHashItemList read GetHashItems;
  end;

  TFPHashObjectList = class;

  { An object that knows its name in the list it is in. }
  TFPHashObject = class
  private
    FOwner: TFPHashObjectList;
    FName: string;
  protected
    function GetName: string; virtual;
    function GetHash: LongWord; virtual;
  public
    constructor CreateNotOwned;
    constructor Create(HashObjectList: TFPHashObjectList; const s: string);
    procedure ChangeOwner(HashObjectList: TFPHashObjectList);
    procedure ChangeOwnerAndName(HashObjectList: TFPHashObjectList; const s: string);
    procedure Rename(const ANewName: string);
    property Name: string read GetName;
    property Hash: LongWord read GetHash;
  end;

  TFPHashObjectList = class(TObject)
  private
    FFreeObjects: Boolean;
    FHashList: TFPHashList;
    function GetCount: Integer;
    procedure SetCount(const AValue: Integer);
  protected
    function GetItem(Index: Integer): TObject;
    procedure SetItem(Index: Integer; AObject: TObject);
    procedure SetCapacity(NewCapacity: Integer);
    function GetCapacity: Integer;
  public
    constructor Create; overload;
    constructor Create(FreeObjects: Boolean); overload;
    destructor Destroy; override;
    procedure Clear;
    function Add(const AName: string; AObject: TObject): Integer;
    function NameOfIndex(Index: Integer): string;
    function HashOfIndex(Index: Integer): LongWord;
    function GetNextCollision(Index: Integer): Integer;
    procedure Delete(Index: Integer);
    function Expand: TFPHashObjectList;
    function Extract(Item: TObject): TObject;
    function Remove(AObject: TObject): Integer;
    function IndexOf(AObject: TObject): Integer;
    function Find(const s: string): TObject;
    function FindIndexOf(const s: string): Integer;
    function FindWithHash(const AName: string; AHash: LongWord): Pointer;
    function Rename(const AOldName, ANewName: string): Integer;
    function FindInstanceOf(AClass: TClass; AExact: Boolean; AStartAt: Integer): Integer;
    procedure Pack;
    procedure ForEachCall(proc2call: TObjectListCallback; arg: Pointer); overload;
    procedure ForEachCall(proc2call: TObjectListStaticCallback; arg: Pointer); overload;
    property Capacity: Integer read GetCapacity write SetCapacity;
    property Count: Integer read GetCount write SetCount;
    property OwnsObjects: Boolean read FFreeObjects write FFreeObjects;
    property Items[Index: Integer]: TObject read GetItem write SetItem; default;
    property List: TFPHashList read FHashList;
  end;

  { answers a number below TableSize }
  THashFunction = function(const S: string; const TableSize: LongWord): LongWord;

  THTCustomNode = class(TObject)
  private
    FKey: string;
  public
    constructor CreateWith(const AString: string);
    function HasKey(const AKey: string): Boolean;
    property Key: string read FKey;
  end;
  THTCustomNodeClass = class of THTCustomNode;

  { Chains of nodes, each in the order added; iteration goes by table slot. }
  TFPCustomHashTable = class(TObject)
  private
    FHashTable: TFPObjectList;
    FHashFunction: THashFunction;
    FCount: LongWord;
    function GetDensity: LongWord;
    function GetNumberOfCollisions: LongWord;
    procedure SetHashTableSize(const Value: LongWord);
    procedure InitializeHashTable;
    function GetVoidSlots: LongWord;
    function GetLoadFactor: Double;
    function GetAVGChainLen: Double;
    function GetMaxChainLength: LongWord;
  protected
    FHashTableSize: LongWord;
    function Chain(const index: LongWord): TFPObjectList;
    function CreateNewNode(const aKey: string): THTCustomNode; virtual; abstract;
    procedure AddNode(ANode: THTCustomNode); virtual; abstract;
    function ChainLength(const ChainIndex: LongWord): LongWord; virtual;
    function FindOrCreateNew(const aKey: string): THTCustomNode; virtual;
    procedure SetHashFunction(AHashFunction: THashFunction); virtual;
    function FindChainForAdd(const aKey: string): TFPObjectList;
  public
    constructor Create;
    constructor CreateWith(AHashTableSize: LongWord; aHashFunc: THashFunction);
    destructor Destroy; override;
    procedure ChangeTableSize(const ANewSize: LongWord); virtual;
    procedure Clear; virtual;
    procedure Delete(const aKey: string); virtual;
    function Find(const aKey: string): THTCustomNode;
    function IsEmpty: Boolean;
    property HashFunction: THashFunction read FHashFunction write SetHashFunction;
    property Count: LongWord read FCount;
    property HashTableSize: LongWord read FHashTableSize write SetHashTableSize;
    property HashTable: TFPObjectList read FHashTable;
    property VoidSlots: LongWord read GetVoidSlots;
    property LoadFactor: Double read GetLoadFactor;
    property AVGChainLen: Double read GetAVGChainLen;
    property MaxChainLength: LongWord read GetMaxChainLength;
    property NumberOfCollisions: LongWord read GetNumberOfCollisions;
    property Density: LongWord read GetDensity;
  end;

  THTDataNode = class(THTCustomNode)
  private
    FData: Pointer;
  public
    property Data: Pointer read FData write FData;
  end;
  THTNode = THTDataNode;

  TDataIteratorMethod = procedure(Item: Pointer; const Key: string; var Continue: Boolean) of object;
  TDataIteratorCallBack = procedure(Item: Pointer; const Key: string; var Continue: Boolean);
  TIteratorMethod = TDataIteratorMethod;

  TFPDataHashTable = class(TFPCustomHashTable)
  protected
    function CreateNewNode(const aKey: string): THTCustomNode; override;
    procedure AddNode(ANode: THTCustomNode); override;
    procedure SetData(const index: string; const AValue: Pointer); virtual;
    function GetData(const index: string): Pointer; virtual;
  public
    { the item at which the iterator said stop, or nil }
    function Iterate(aMethod: TDataIteratorMethod): Pointer; virtual; overload;
    function Iterate(aMethod: TDataIteratorCallBack): Pointer; virtual; overload;
    procedure Add(const aKey: string; AItem: Pointer); virtual;
    property Items[const index: string]: Pointer read GetData write SetData; default;
  end;

  THTStringNode = class(THTCustomNode)
  private
    FData: string;
  public
    property Data: string read FData write FData;
  end;

  TStringIteratorMethod = procedure(Item: string; const Key: string; var Continue: Boolean) of object;
  TStringIteratorCallback = procedure(Item: string; const Key: string; var Continue: Boolean);

  TFPStringHashTable = class(TFPCustomHashTable)
  protected
    function CreateNewNode(const aKey: string): THTCustomNode; override;
    procedure AddNode(ANode: THTCustomNode); override;
    procedure SetData(const Index, AValue: string); virtual;
    function GetData(const index: string): string; virtual;
  public
    function Iterate(aMethod: TStringIteratorMethod): string; virtual; overload;
    function Iterate(aMethod: TStringIteratorCallback): string; virtual; overload;
    procedure Add(const aKey, aItem: string); virtual;
    property Items[const index: string]: string read GetData write SetData; default;
  end;

  THTObjectNode = class(THTCustomNode)
  private
    FData: TObject;
  public
    property Data: TObject read FData write FData;
  end;

  THTOwnedObjectNode = class(THTObjectNode)
  public
    destructor Destroy; override;
  end;

  TObjectIteratorMethod = procedure(Item: TObject; const Key: string; var Continue: Boolean) of object;
  TObjectIteratorCallback = procedure(Item: TObject; const Key: string; var Continue: Boolean);

  TFPObjectHashTable = class(TFPCustomHashTable)
  private
    FOwnsObjects: Boolean;
  protected
    function CreateNewNode(const aKey: string): THTCustomNode; override;
    procedure AddNode(ANode: THTCustomNode); override;
    procedure SetData(const Index: string; AObject: TObject); virtual;
    function GetData(const index: string): TObject; virtual;
  public
    constructor Create(AOwnsObjects: Boolean = True);
    constructor CreateWith(AHashTableSize: LongWord; aHashFunc: THashFunction; AOwnsObjects: Boolean = True);
    function Iterate(aMethod: TObjectIteratorMethod): TObject; virtual; overload;
    function Iterate(aMethod: TObjectIteratorCallback): TObject; virtual; overload;
    procedure Add(const aKey: string; AItem: TObject); virtual;
    property Items[const index: string]: TObject read GetData write SetData; default;
    property OwnsObjects: Boolean read FOwnsObjects;
  end;

  EDuplicate = class(Exception);
  EKeyNotFound = class(Exception);

function RSHash(const S: string; const TableSize: LongWord): LongWord;

type
  TBucketItem = record
    Item, Data: Pointer;
  end;
  TBucketItemArray = array of TBucketItem;

  TBucket = record
    Count: Integer;
    Items: TBucketItemArray;
  end;
  PBucket = ^TBucket;
  TBucketArray = array of TBucket;

  TBucketProc = procedure(AInfo, AItem, AData: Pointer; out AContinue: Boolean);
  TBucketProcObject = procedure(AItem, AData: Pointer; out AContinue: Boolean) of object;

  TCustomBucketList = class(TObject)
  private
    FBuckets: TBucketArray;
    function GetBucketCount: Integer;
    function GetData(AItem: Pointer): Pointer;
    procedure SetData(AItem: Pointer; const AData: Pointer);
    procedure SetBucketCount(const Value: Integer);
  protected
    procedure GetBucketItem(AItem: Pointer; out ABucket, AIndex: Integer);
    function AddItem(ABucket: Integer; AItem, AData: Pointer): Pointer; virtual;
    function BucketFor(AItem: Pointer): Integer; virtual; abstract;
    function DeleteItem(ABucket: Integer; AIndex: Integer): Pointer; virtual;
    function FindItem(AItem: Pointer; out ABucket, AIndex: Integer): Boolean; virtual;
    property Buckets: TBucketArray read FBuckets;
    property BucketCount: Integer read GetBucketCount write SetBucketCount;
  public
    destructor Destroy; override;
    procedure Clear;
    function Add(AItem, AData: Pointer): Pointer;
    procedure Assign(AList: TCustomBucketList);
    function Exists(AItem: Pointer): Boolean;
    function Find(AItem: Pointer; out AData: Pointer): Boolean;
    function ForEach(AProc: TBucketProc; AInfo: Pointer = nil): Boolean; overload;
    function ForEach(AProc: TBucketProcObject): Boolean; overload;
    function Remove(AItem: Pointer): Pointer;
    property Data[AItem: Pointer]: Pointer read GetData write SetData; default;
  end;

  TBucketListSizes = (bl2, bl4, bl8, bl16, bl32, bl64, bl128, bl256);

  TBucketList = class(TCustomBucketList)
  private
    FBucketMask: Byte;
  protected
    function BucketFor(AItem: Pointer): Integer; override;
  public
    constructor Create(ABuckets: TBucketListSizes = bl16);
  end;

  TObjectBucketList = class(TBucketList)
  protected
    function GetData(AItem: TObject): TObject;
    procedure SetData(AItem: TObject; const AData: TObject);
  public
    function Add(AItem, AData: TObject): TObject;
    function Remove(AItem: TObject): TObject;
    property Data[AItem: TObject]: TObject read GetData write SetData; default;
  end;

implementation

const
  SDuplicateKey = 'An item with key %s already exists';
  SNotEmpty     = 'Hash table not empty.';
  SNoSuchItem   = 'No item in list for %p';
  SItemExists   = 'Item already exists in list: %p';

{ The first instance of a class at or after AStartAt: of exactly that class, or
  of a descendant too. }
function ClassFits(o: TObject; AClass: TClass; AExact: Boolean): Boolean;
begin
  if o = nil then Result := False
  else if AExact then Result := o.ClassType = AClass
  else Result := o.InheritsFrom(AClass);
end;

{ ---- TFPObjectList ---- }

constructor TFPObjectList.Create;
begin
  inherited Create;
  FList := TFPList.Create;
  FFreeObjects := True;
end;

constructor TFPObjectList.Create(FreeObjects: Boolean);
begin
  inherited Create;
  FList := TFPList.Create;
  FFreeObjects := FreeObjects;
end;

destructor TFPObjectList.Destroy;
begin
  if FList <> nil then
  begin
    Clear;
    FList.Free;
  end;
  inherited Destroy;
end;

function TFPObjectList.GetCount: Integer;
begin
  Result := FList.Count;
end;

procedure TFPObjectList.SetCount(const AValue: Integer);
begin
  if FList.Count <> AValue then FList.Count := AValue;
end;

function TFPObjectList.GetItem(Index: Integer): TObject;
begin
  Result := TObject(FList[Index]);
end;

procedure TFPObjectList.SetItem(Index: Integer; AObject: TObject);
var old: TObject;
begin
  old := TObject(FList[Index]);
  if FFreeObjects and (old <> AObject) then old.Free;
  FList[Index] := Pointer(AObject);
end;

procedure TFPObjectList.SetCapacity(NewCapacity: Integer);
begin
  FList.Capacity := NewCapacity;
end;

function TFPObjectList.GetCapacity: Integer;
begin
  Result := FList.Capacity;
end;

function TFPObjectList.Add(AObject: TObject): Integer;
begin
  Result := FList.Add(Pointer(AObject));
end;

procedure TFPObjectList.Clear;
var i: Integer;
begin
  if FFreeObjects then
    for i := FList.Count - 1 downto 0 do TObject(FList[i]).Free;
  FList.Clear;
end;

procedure TFPObjectList.Delete(Index: Integer);
begin
  if FFreeObjects then TObject(FList[Index]).Free;
  FList.Delete(Index);
end;

procedure TFPObjectList.Exchange(Index1, Index2: Integer);
begin
  FList.Exchange(Index1, Index2);
end;

function TFPObjectList.Expand: TFPObjectList;
begin
  FList.Expand;
  Result := Self;
end;

function TFPObjectList.Extract(Item: TObject): TObject;
begin
  Result := TObject(FList.Extract(Pointer(Item)));
end;

function TFPObjectList.Remove(AObject: TObject): Integer;
begin
  Result := IndexOf(AObject);
  if Result >= 0 then Self.Delete(Result);
end;

function TFPObjectList.IndexOf(AObject: TObject): Integer;
begin
  Result := FList.IndexOf(Pointer(AObject));
end;

function TFPObjectList.FindInstanceOf(AClass: TClass; AExact: Boolean; AStartAt: Integer): Integer;
var i: Integer;
begin
  for i := AStartAt to FList.Count - 1 do
    if ClassFits(TObject(FList[i]), AClass, AExact) then
    begin
      Result := i;
      Exit;
    end;
  Result := -1;
end;

procedure TFPObjectList.Insert(Index: Integer; AObject: TObject);
begin
  FList.Insert(Index, Pointer(AObject));
end;

function TFPObjectList.First: TObject;
begin
  Result := TObject(FList.First);
end;

function TFPObjectList.Last: TObject;
begin
  Result := TObject(FList.Last);
end;

procedure TFPObjectList.Move(CurIndex, NewIndex: Integer);
begin
  FList.Move(CurIndex, NewIndex);
end;

procedure TFPObjectList.Assign(Obj: TFPObjectList);
var i: Integer;
begin
  if (Obj = nil) or (Obj = Self) then Exit;
  Clear;
  for i := 0 to Obj.Count - 1 do Add(Obj[i]);
end;

procedure TFPObjectList.Pack;
begin
  FList.Pack;
end;

procedure TFPObjectList.Sort(Compare: TListSortCompare);
begin
  FList.Sort(Compare);
end;

procedure TFPObjectList.ForEachCall(proc2call: TObjectListCallback; arg: Pointer);
var i: Integer;
begin
  for i := 0 to FList.Count - 1 do
    if FList[i] <> nil then proc2call(TObject(FList[i]), arg);
end;

procedure TFPObjectList.ForEachCall(proc2call: TObjectListStaticCallback; arg: Pointer);
var i: Integer;
begin
  for i := 0 to FList.Count - 1 do
    if FList[i] <> nil then proc2call(TObject(FList[i]), arg);
end;

{ ---- TObjectList ---- }

constructor TObjectList.Create;
begin
  inherited Create;
  FFreeObjects := True;
end;

constructor TObjectList.Create(FreeObjects: Boolean);
begin
  inherited Create;
  FFreeObjects := FreeObjects;
end;

procedure TObjectList.Notify(Ptr: Pointer; Action: TListNotification);
begin
  if FFreeObjects and (Action = lnDeleted) then TObject(Ptr).Free;
  inherited Notify(Ptr, Action);
end;

function TObjectList.GetItem(Index: Integer): TObject;
begin
  Result := TObject(inherited Get(Index));
end;

procedure TObjectList.SetItem(Index: Integer; AObject: TObject);
begin
  inherited Put(Index, Pointer(AObject));
end;

function TObjectList.Add(AObject: TObject): Integer;
begin
  Result := inherited Add(Pointer(AObject));
end;

function TObjectList.Extract(Item: TObject): TObject;
begin
  Result := TObject(inherited Extract(Pointer(Item)));
end;

function TObjectList.Remove(AObject: TObject): Integer;
begin
  Result := inherited Remove(Pointer(AObject));
end;

function TObjectList.IndexOf(AObject: TObject): Integer;
begin
  Result := inherited IndexOf(Pointer(AObject));
end;

function TObjectList.FindInstanceOf(AClass: TClass; AExact: Boolean; AStartAt: Integer): Integer;
var i: Integer;
begin
  for i := AStartAt to Count - 1 do
    if ClassFits(GetItem(i), AClass, AExact) then
    begin
      Result := i;
      Exit;
    end;
  Result := -1;
end;

procedure TObjectList.Insert(Index: Integer; AObject: TObject);
begin
  inherited Insert(Index, Pointer(AObject));
end;

function TObjectList.First: TObject;
begin
  Result := TObject(inherited First);
end;

function TObjectList.Last: TObject;
begin
  Result := TObject(inherited Last);
end;

{ ---- TComponentList ---- }

type
  { hears of a component's end on the list's behalf }
  TListNotifier = class(TComponent)
  private
    FList: TComponentList;
  protected
    procedure Notification(AComponent: TComponent; Operation: TOperation); override;
  end;

procedure TListNotifier.Notification(AComponent: TComponent; Operation: TOperation);
begin
  if (Operation = opRemove) and (FList <> nil) then
    FList.HandleFreeNotify(Self, AComponent);
  inherited Notification(AComponent, Operation);
end;

destructor TComponentList.Destroy;
begin
  inherited Destroy;
  FNotifier.Free;
end;

procedure TComponentList.Notify(Ptr: Pointer; Action: TListNotification);
var n: TListNotifier;
begin
  if FNotifier = nil then
  begin
    n := TListNotifier.Create(nil);
    n.FList := Self;
    FNotifier := n;
  end;
  if Ptr <> nil then
    if Action = lnAdded then TComponent(Ptr).FreeNotification(FNotifier)
    else TComponent(Ptr).RemoveFreeNotification(FNotifier);
  inherited Notify(Ptr, Action);
end;

procedure TComponentList.HandleFreeNotify(Sender: TObject; AComponent: TComponent);
begin
  Extract(AComponent);
end;

function TComponentList.GetItems(Index: Integer): TComponent;
begin
  Result := TComponent(GetItem(Index));
end;

procedure TComponentList.SetItems(Index: Integer; AComponent: TComponent);
begin
  SetItem(Index, AComponent);
end;

function TComponentList.Add(AComponent: TComponent): Integer;
begin
  Result := inherited Add(AComponent);
end;

function TComponentList.Extract(Item: TComponent): TComponent;
begin
  Result := TComponent(inherited Extract(Item));
end;

function TComponentList.Remove(AComponent: TComponent): Integer;
begin
  Result := inherited Remove(AComponent);
end;

function TComponentList.IndexOf(AComponent: TComponent): Integer;
begin
  Result := inherited IndexOf(AComponent);
end;

function TComponentList.First: TComponent;
begin
  Result := TComponent(inherited First);
end;

function TComponentList.Last: TComponent;
begin
  Result := TComponent(inherited Last);
end;

procedure TComponentList.Insert(Index: Integer; AComponent: TComponent);
begin
  inherited Insert(Index, AComponent);
end;

{ ---- TClassList ---- }

function TClassList.GetItems(Index: Integer): TClass;
begin
  Result := inherited Get(Index);
end;

procedure TClassList.SetItems(Index: Integer; AClass: TClass);
begin
  inherited Put(Index, Pointer(AClass));
end;

function TClassList.Add(AClass: TClass): Integer;
begin
  Result := inherited Add(Pointer(AClass));
end;

function TClassList.Extract(Item: TClass): TClass;
begin
  Result := inherited Extract(Pointer(Item));
end;

function TClassList.Remove(AClass: TClass): Integer;
begin
  Result := inherited Remove(Pointer(AClass));
end;

function TClassList.IndexOf(AClass: TClass): Integer;
begin
  Result := inherited IndexOf(Pointer(AClass));
end;

function TClassList.First: TClass;
begin
  Result := inherited First;
end;

function TClassList.Last: TClass;
begin
  Result := inherited Last;
end;

procedure TClassList.Insert(Index: Integer; AClass: TClass);
begin
  inherited Insert(Index, Pointer(AClass));
end;

{ ---- TOrderedList and what is made of it ---- }

constructor TOrderedList.Create;
begin
  inherited Create;
  FList := TList.Create;
end;

destructor TOrderedList.Destroy;
begin
  FList.Free;
  inherited Destroy;
end;

function TOrderedList.PopItem: Pointer;
begin
  Result := FList.Last;
  if FList.Count > 0 then FList.Delete(FList.Count - 1);
end;

function TOrderedList.PeekItem: Pointer;
begin
  Result := FList.Last;
end;

function TOrderedList.Count: Integer;
begin
  Result := FList.Count;
end;

function TOrderedList.AtLeast(ACount: Integer): Boolean;
begin
  Result := FList.Count >= ACount;
end;

function TOrderedList.Push(AItem: Pointer): Pointer;
begin
  PushItem(AItem);
  Result := AItem;
end;

function TOrderedList.Pop: Pointer;
begin
  Result := PopItem;
end;

function TOrderedList.Peek: Pointer;
begin
  Result := PeekItem;
end;

procedure TStack.PushItem(AItem: Pointer);
begin
  FList.Add(AItem);
end;

procedure TQueue.PushItem(AItem: Pointer);
begin
  FList.Insert(0, AItem);
end;

function TObjectStack.Push(AObject: TObject): TObject;
begin
  Result := TObject(inherited Push(Pointer(AObject)));
end;

function TObjectStack.Pop: TObject;
begin
  Result := TObject(inherited Pop);
end;

function TObjectStack.Peek: TObject;
begin
  Result := TObject(inherited Peek);
end;

function TObjectQueue.Push(AObject: TObject): TObject;
begin
  Result := TObject(inherited Push(Pointer(AObject)));
end;

function TObjectQueue.Pop: TObject;
begin
  Result := TObject(inherited Pop);
end;

function TObjectQueue.Peek: TObject;
begin
  Result := TObject(inherited Peek);
end;

{ ---- TFPHashList ---- }

function NameHash(const s: string): LongWord;
var
  i: Integer;
  h: QWord;
begin
  h := 0;
  for i := 1 to Length(s) do
    h := (((h * 31) and $FFFFFFFF) xor Ord(s[i]));
  Result := LongWord(h);
end;

constructor TFPHashList.Create;
begin
  inherited Create;
  FStale := True;
end;

destructor TFPHashList.Destroy;
begin
  Clear;
  inherited Destroy;
end;

class procedure TFPHashList.Error(const Msg: string; Data: PtrInt);
begin
  raise EListError.CreateFmt(Msg, [Data]);
end;

procedure TFPHashList.CheckIndex(Index: Integer);
begin
  if (Index < 0) or (Index >= FCount) then
    Error('List index (%d) out of bounds', Index);
end;

procedure TFPHashList.Link(Index: Integer);
var h: Integer;
begin
  if FSlots[Index].Data = nil then Exit;
  h := Integer(FSlots[Index].HashValue and LongWord(Length(FTable) - 1));
  FSlots[Index].NextIndex := FTable[h];
  FTable[h] := Index;
end;

procedure TFPHashList.ReHash;
var i, n: Integer;
begin
  n := 8;
  while n < FCount do n := n * 2;
  if n <> Length(FTable) then SetLength(FTable, n);
  for i := 0 to n - 1 do FTable[i] := -1;
  for i := 0 to FCount - 1 do
  begin
    FSlots[i].NextIndex := -1;
    Link(i);
  end;
  FStale := False;
end;

function TFPHashList.Get(Index: Integer): Pointer;
begin
  CheckIndex(Index);
  Result := FSlots[Index].Data;
end;

procedure TFPHashList.Put(Index: Integer; Item: Pointer);
begin
  CheckIndex(Index);
  if (FSlots[Index].Data = nil) <> (Item = nil) then FStale := True;
  FSlots[Index].Data := Item;
end;

function TFPHashList.GetHashItems: PHashItemList;
begin
  if Length(FSlots) = 0 then Result := nil else Result := PHashItemList(@FSlots[0]);
end;

function TFPHashList.GetCapacity: Integer;
begin
  Result := Length(FSlots);
end;

procedure TFPHashList.SetCapacity(NewCapacity: Integer);
begin
  if NewCapacity < FCount then
    Error('List capacity (%d) exceeded.', NewCapacity);
  SetLength(FSlots, NewCapacity);
end;

procedure TFPHashList.SetCount(NewCount: Integer);
var i: Integer;
begin
  if NewCount < 0 then Error('List count (%d) out of bounds.', NewCount);
  if NewCount > Length(FSlots) then SetLength(FSlots, NewCount);
  for i := NewCount to FCount - 1 do
  begin
    FSlots[i].Name := '';
    FSlots[i].Data := nil;
    FSlots[i].HashValue := 0;
  end;
  FCount := NewCount;
  FStale := True;
end;

function TFPHashList.Expand: TFPHashList;
var cap, more: Integer;
begin
  { FPC's steps, which Capacity shows }
  Result := Self;
  cap := Length(FSlots);
  if FCount < cap then Exit;
  more := SizeOf(Pointer) * 2;
  if cap > 127 then more := more + cap shr 2
  else if cap > SizeOf(Pointer) * 3 then more := more + cap shr 1
  else if cap >= SizeOf(Pointer) then more := more + SizeOf(Pointer);
  SetLength(FSlots, cap + more);
end;

function TFPHashList.Add(const AName: string; Item: Pointer): Integer;
begin
  if FCount = Length(FSlots) then Expand;
  Result := FCount;
  FSlots[Result].Name := AName;
  FSlots[Result].HashValue := NameHash(AName);
  FSlots[Result].NextIndex := -1;
  FSlots[Result].Data := Item;
  Inc(FCount);
  if FCount > Length(FTable) then FStale := True;
  if not FStale then Link(Result);
end;

procedure TFPHashList.Clear;
begin
  SetLength(FSlots, 0);
  SetLength(FTable, 0);
  FCount := 0;
  FStale := True;
end;

function TFPHashList.NameOfIndex(Index: Integer): string;
begin
  CheckIndex(Index);
  Result := FSlots[Index].Name;
end;

function TFPHashList.HashOfIndex(Index: Integer): LongWord;
begin
  CheckIndex(Index);
  Result := FSlots[Index].HashValue;
end;

function TFPHashList.GetNextCollision(Index: Integer): Integer;
begin
  Result := -1;
  if (Index < 0) or (Index >= FCount) then Exit;
  if FStale then ReHash;
  Result := FSlots[Index].NextIndex;
end;

procedure TFPHashList.Delete(Index: Integer);
var i: Integer;
begin
  CheckIndex(Index);
  for i := Index to FCount - 2 do FSlots[i] := FSlots[i + 1];
  Dec(FCount);
  FSlots[FCount].Name := '';
  FSlots[FCount].Data := nil;
  FStale := True;
end;

function TFPHashList.Extract(Item: Pointer): Pointer;
var i: Integer;
begin
  Result := nil;
  i := IndexOf(Item);
  if i < 0 then Exit;
  Result := Item;
  Self.Delete(i);
end;

function TFPHashList.IndexOf(Item: Pointer): Integer;
var i: Integer;
begin
  for i := 0 to FCount - 1 do
    if FSlots[i].Data = Item then
    begin
      Result := i;
      Exit;
    end;
  Result := -1;
end;

function TFPHashList.FindIndexOf(const AName: string): Integer;
var
  h: LongWord;
begin
  Result := -1;
  if FCount = 0 then Exit;
  if FStale then ReHash;
  h := NameHash(AName);
  Result := FTable[Integer(h and LongWord(Length(FTable) - 1))];
  while Result >= 0 do
  begin
    if (FSlots[Result].HashValue = h) and (FSlots[Result].Name = AName) then Exit;
    Result := FSlots[Result].NextIndex;
  end;
end;

function TFPHashList.Find(const AName: string): Pointer;
var i: Integer;
begin
  i := FindIndexOf(AName);
  if i < 0 then Result := nil else Result := FSlots[i].Data;
end;

function TFPHashList.FindWithHash(const AName: string; AHash: LongWord): Pointer;
begin
  Result := Find(AName);
end;

function TFPHashList.Rename(const AOldName, ANewName: string): Integer;
begin
  Result := FindIndexOf(AOldName);
  if Result < 0 then Exit;
  FSlots[Result].Name := ANewName;
  FSlots[Result].HashValue := NameHash(ANewName);
  FStale := True;
end;

function TFPHashList.Remove(Item: Pointer): Integer;
begin
  Result := IndexOf(Item);
  if Result >= 0 then Self.Delete(Result);
end;

procedure TFPHashList.Pack;
var i, k: Integer;
begin
  k := 0;
  for i := 0 to FCount - 1 do
    if FSlots[i].Data <> nil then
    begin
      if i <> k then FSlots[k] := FSlots[i];
      Inc(k);
    end;
  SetCount(k);
  SetLength(FSlots, FCount);
end;

procedure TFPHashList.ForEachCall(proc2call: TListCallback; arg: Pointer);
var i: Integer;
begin
  for i := 0 to FCount - 1 do
    if FSlots[i].Data <> nil then proc2call(FSlots[i].Data, arg);
end;

procedure TFPHashList.ForEachCall(proc2call: TListStaticCallback; arg: Pointer);
var i: Integer;
begin
  for i := 0 to FCount - 1 do
    if FSlots[i].Data <> nil then proc2call(FSlots[i].Data, arg);
end;

{ ---- TFPHashObject ---- }

constructor TFPHashObject.CreateNotOwned;
begin
  inherited Create;
end;

constructor TFPHashObject.Create(HashObjectList: TFPHashObjectList; const s: string);
begin
  inherited Create;
  ChangeOwnerAndName(HashObjectList, s);
end;

procedure TFPHashObject.ChangeOwner(HashObjectList: TFPHashObjectList);
begin
  ChangeOwnerAndName(HashObjectList, FName);
end;

procedure TFPHashObject.ChangeOwnerAndName(HashObjectList: TFPHashObjectList; const s: string);
begin
  FName := s;
  FOwner := HashObjectList;
  FOwner.Add(s, Self);
end;

procedure TFPHashObject.Rename(const ANewName: string);
begin
  if FOwner.Rename(FName, ANewName) >= 0 then FName := ANewName;
end;

function TFPHashObject.GetName: string;
begin
  Result := FName;
end;

function TFPHashObject.GetHash: LongWord;
begin
  Result := NameHash(FName);
end;

{ ---- TFPHashObjectList ---- }

constructor TFPHashObjectList.Create;
begin
  inherited Create;
  FHashList := TFPHashList.Create;
  FFreeObjects := True;
end;

constructor TFPHashObjectList.Create(FreeObjects: Boolean);
begin
  inherited Create;
  FHashList := TFPHashList.Create;
  FFreeObjects := FreeObjects;
end;

destructor TFPHashObjectList.Destroy;
begin
  if FHashList <> nil then
  begin
    Clear;
    FHashList.Free;
  end;
  inherited Destroy;
end;

procedure TFPHashObjectList.Clear;
var i: Integer;
begin
  if FFreeObjects then
    for i := 0 to FHashList.Count - 1 do TObject(FHashList[i]).Free;
  FHashList.Clear;
end;

function TFPHashObjectList.GetCount: Integer;
begin
  Result := FHashList.Count;
end;

procedure TFPHashObjectList.SetCount(const AValue: Integer);
begin
  if FHashList.Count <> AValue then FHashList.Count := AValue;
end;

function TFPHashObjectList.GetItem(Index: Integer): TObject;
begin
  Result := TObject(FHashList[Index]);
end;

procedure TFPHashObjectList.SetItem(Index: Integer; AObject: TObject);
var old: TObject;
begin
  old := TObject(FHashList[Index]);
  if FFreeObjects and (old <> AObject) then old.Free;
  FHashList[Index] := Pointer(AObject);
end;

procedure TFPHashObjectList.SetCapacity(NewCapacity: Integer);
begin
  FHashList.Capacity := NewCapacity;
end;

function TFPHashObjectList.GetCapacity: Integer;
begin
  Result := FHashList.Capacity;
end;

function TFPHashObjectList.Add(const AName: string; AObject: TObject): Integer;
begin
  Result := FHashList.Add(AName, Pointer(AObject));
end;

function TFPHashObjectList.NameOfIndex(Index: Integer): string;
begin
  Result := FHashList.NameOfIndex(Index);
end;

function TFPHashObjectList.HashOfIndex(Index: Integer): LongWord;
begin
  Result := FHashList.HashOfIndex(Index);
end;

function TFPHashObjectList.GetNextCollision(Index: Integer): Integer;
begin
  Result := FHashList.GetNextCollision(Index);
end;

procedure TFPHashObjectList.Delete(Index: Integer);
begin
  if FFreeObjects then TObject(FHashList[Index]).Free;
  FHashList.Delete(Index);
end;

function TFPHashObjectList.Expand: TFPHashObjectList;
begin
  FHashList.Expand;
  Result := Self;
end;

function TFPHashObjectList.Extract(Item: TObject): TObject;
begin
  Result := TObject(FHashList.Extract(Pointer(Item)));
end;

function TFPHashObjectList.Remove(AObject: TObject): Integer;
begin
  Result := IndexOf(AObject);
  if Result >= 0 then Self.Delete(Result);
end;

function TFPHashObjectList.IndexOf(AObject: TObject): Integer;
begin
  Result := FHashList.IndexOf(Pointer(AObject));
end;

function TFPHashObjectList.Find(const s: string): TObject;
begin
  Result := TObject(FHashList.Find(s));
end;

function TFPHashObjectList.FindIndexOf(const s: string): Integer;
begin
  Result := FHashList.FindIndexOf(s);
end;

function TFPHashObjectList.FindWithHash(const AName: string; AHash: LongWord): Pointer;
begin
  Result := FHashList.FindWithHash(AName, AHash);
end;

function TFPHashObjectList.Rename(const AOldName, ANewName: string): Integer;
begin
  Result := FHashList.Rename(AOldName, ANewName);
end;

function TFPHashObjectList.FindInstanceOf(AClass: TClass; AExact: Boolean; AStartAt: Integer): Integer;
var i: Integer;
begin
  for i := AStartAt to FHashList.Count - 1 do
    if ClassFits(TObject(FHashList[i]), AClass, AExact) then
    begin
      Result := i;
      Exit;
    end;
  Result := -1;
end;

procedure TFPHashObjectList.Pack;
begin
  FHashList.Pack;
end;

procedure TFPHashObjectList.ForEachCall(proc2call: TObjectListCallback; arg: Pointer);
var i: Integer;
begin
  for i := 0 to FHashList.Count - 1 do
    if FHashList[i] <> nil then proc2call(TObject(FHashList[i]), arg);
end;

procedure TFPHashObjectList.ForEachCall(proc2call: TObjectListStaticCallback; arg: Pointer);
var i: Integer;
begin
  for i := 0 to FHashList.Count - 1 do
    if FHashList[i] <> nil then proc2call(TObject(FHashList[i]), arg);
end;

{ ---- the hash tables ---- }

{ Robert Sedgewick's string hash. }
function RSHash(const S: string; const TableSize: LongWord): LongWord;
var
  i: Integer;
  a, h: QWord;
begin
  a := 63689;
  h := 0;
  for i := 1 to Length(S) do
  begin
    h := (h * a + Ord(S[i])) and $FFFFFFFF;
    a := (a * 378551) and $FFFFFFFF;
  end;
  Result := LongWord((h and $7FFFFFFF) mod TableSize);
end;

{ about twice the one before, and prime }
function TableSizeFor(n: LongWord): LongWord;
const
  Sizes: array[0..27] of LongWord = (53, 97, 193, 389, 769, 1543, 3079, 6151,
    12289, 24593, 49157, 98317, 196613, 393241, 786433, 1572869, 3145739,
    6291469, 12582917, 25165843, 50331653, 100663319, 201326611, 402653189,
    805306457, 1610612741, 3221225473, 4294967291);
var i: Integer;
begin
  i := 0;
  while (i < 27) and (Sizes[i] < n) do Inc(i);
  Result := Sizes[i];
end;

constructor THTCustomNode.CreateWith(const AString: string);
begin
  inherited Create;
  FKey := AString;
end;

function THTCustomNode.HasKey(const AKey: string): Boolean;
begin
  Result := FKey = AKey;
end;

constructor TFPCustomHashTable.Create;
begin
  CreateWith(196613, @RSHash);
end;

constructor TFPCustomHashTable.CreateWith(AHashTableSize: LongWord; aHashFunc: THashFunction);
begin
  inherited Create;
  FHashTable := TFPObjectList.Create(True);
  FHashFunction := aHashFunc;
  SetHashTableSize(AHashTableSize);
end;

destructor TFPCustomHashTable.Destroy;
begin
  FHashTable.Free;
  inherited Destroy;
end;

procedure TFPCustomHashTable.InitializeHashTable;
begin
  FHashTable.Clear;
  FHashTable.Count := Integer(FHashTableSize);
  FCount := 0;
end;

procedure TFPCustomHashTable.SetHashTableSize(const Value: LongWord);
var n: LongWord;
begin
  if Value = FHashTableSize then Exit;
  n := TableSizeFor(Value);
  if FCount = 0 then
  begin
    FHashTableSize := n;
    InitializeHashTable;
  end
  else
    ChangeTableSize(n);
end;

procedure TFPCustomHashTable.ChangeTableSize(const ANewSize: LongWord);
var
  old, c: TFPObjectList;
  i, j: Integer;
begin
  old := FHashTable;
  FHashTableSize := ANewSize;
  FHashTable := TFPObjectList.Create(True);
  InitializeHashTable;
  for i := 0 to old.Count - 1 do
  begin
    c := TFPObjectList(old[i]);
    if c = nil then Continue;
    for j := 0 to c.Count - 1 do AddNode(THTCustomNode(c[j]));
    c.OwnsObjects := False;   { the nodes live on in the new table }
  end;
  old.Free;
end;

procedure TFPCustomHashTable.SetHashFunction(AHashFunction: THashFunction);
begin
  if not IsEmpty then raise Exception.Create(SNotEmpty);
  FHashFunction := AHashFunction;
end;

function TFPCustomHashTable.Chain(const index: LongWord): TFPObjectList;
begin
  Result := TFPObjectList(FHashTable[Integer(index)]);
end;

function TFPCustomHashTable.ChainLength(const ChainIndex: LongWord): LongWord;
var c: TFPObjectList;
begin
  c := Chain(ChainIndex);
  if c = nil then Result := 0 else Result := LongWord(c.Count);
end;

function TFPCustomHashTable.Find(const aKey: string): THTCustomNode;
var
  c: TFPObjectList;
  i: Integer;
begin
  c := Chain(FHashFunction(aKey, FHashTableSize));
  if c <> nil then
    for i := 0 to c.Count - 1 do
      if THTCustomNode(c[i]).HasKey(aKey) then
      begin
        Result := THTCustomNode(c[i]);
        Exit;
      end;
  Result := nil;
end;

function TFPCustomHashTable.FindChainForAdd(const aKey: string): TFPObjectList;
var
  h: LongWord;
  i: Integer;
begin
  h := FHashFunction(aKey, FHashTableSize);
  Result := Chain(h);
  if Result = nil then
  begin
    Result := TFPObjectList.Create(True);
    FHashTable[Integer(h)] := Result;
  end
  else
    for i := 0 to Result.Count - 1 do
      if THTCustomNode(Result[i]).HasKey(aKey) then
        raise EDuplicate.CreateFmt(SDuplicateKey, [aKey]);
  Inc(FCount);
end;

function TFPCustomHashTable.FindOrCreateNew(const aKey: string): THTCustomNode;
var chain: TFPObjectList;
begin
  Result := Find(aKey);
  if Result <> nil then Exit;
  Result := CreateNewNode(aKey);
  chain := FindChainForAdd(aKey);
  chain.Add(Result);
end;

procedure TFPCustomHashTable.Clear;
var i: Integer;
begin
  if FCount > 0 then
    for i := 0 to FHashTable.Count - 1 do
      if FHashTable[i] <> nil then TFPObjectList(FHashTable[i]).Clear;
  FCount := 0;
end;

procedure TFPCustomHashTable.Delete(const aKey: string);
var
  c: TFPObjectList;
  i: Integer;
begin
  c := Chain(FHashFunction(aKey, FHashTableSize));
  if c = nil then Exit;
  for i := 0 to c.Count - 1 do
    if THTCustomNode(c[i]).HasKey(aKey) then
    begin
      c.Delete(i);
      Dec(FCount);
      Exit;
    end;
end;

function TFPCustomHashTable.IsEmpty: Boolean;
begin
  Result := FCount = 0;
end;

function TFPCustomHashTable.GetVoidSlots: LongWord;
var i: Integer;
begin
  Result := 0;
  for i := 0 to FHashTable.Count - 1 do
    if ChainLength(LongWord(i)) = 0 then Inc(Result);
end;

function TFPCustomHashTable.GetDensity: LongWord;
begin
  Result := FHashTableSize - GetVoidSlots;
end;

function TFPCustomHashTable.GetLoadFactor: Double;
begin
  Result := FCount / FHashTableSize;
end;

function TFPCustomHashTable.GetAVGChainLen: Double;
begin
  Result := FCount / GetDensity;
end;

function TFPCustomHashTable.GetMaxChainLength: LongWord;
var i: Integer;
begin
  Result := 0;
  for i := 0 to FHashTable.Count - 1 do
    if ChainLength(LongWord(i)) > Result then Result := ChainLength(LongWord(i));
end;

function TFPCustomHashTable.GetNumberOfCollisions: LongWord;
begin
  Result := FCount - GetDensity;
end;

function TFPDataHashTable.CreateNewNode(const aKey: string): THTCustomNode;
begin
  Result := THTDataNode.CreateWith(aKey);
end;

procedure TFPDataHashTable.AddNode(ANode: THTCustomNode);
var chain: TFPObjectList;
begin
  chain := FindChainForAdd(ANode.Key);
  chain.Add(ANode);
end;

procedure TFPDataHashTable.SetData(const index: string; const AValue: Pointer);
begin
  THTDataNode(FindOrCreateNew(index)).Data := AValue;
end;

function TFPDataHashTable.GetData(const index: string): Pointer;
var n: THTCustomNode;
begin
  n := Find(index);
  if n = nil then Result := nil else Result := THTDataNode(n).Data;
end;

procedure TFPDataHashTable.Add(const aKey: string; AItem: Pointer);
var c: TFPObjectList; n: THTDataNode;
begin
  c := FindChainForAdd(aKey);
  n := THTDataNode(CreateNewNode(aKey));
  n.Data := AItem;
  c.Add(n);
end;

function TFPDataHashTable.Iterate(aMethod: TDataIteratorMethod): Pointer;
var
  i, j: Integer;
  c: TFPObjectList;
  go: Boolean;
begin
  Result := nil;
  go := True;
  for i := 0 to FHashTable.Count - 1 do
  begin
    c := TFPObjectList(FHashTable[i]);
    if c = nil then Continue;
    for j := 0 to c.Count - 1 do
    begin
      aMethod(THTDataNode(c[j]).Data, THTDataNode(c[j]).Key, go);
      if not go then
      begin
        Result := THTDataNode(c[j]).Data;
        Exit;
      end;
    end;
  end;
end;

function TFPDataHashTable.Iterate(aMethod: TDataIteratorCallBack): Pointer;
var
  i, j: Integer;
  c: TFPObjectList;
  go: Boolean;
begin
  Result := nil;
  go := True;
  for i := 0 to FHashTable.Count - 1 do
  begin
    c := TFPObjectList(FHashTable[i]);
    if c = nil then Continue;
    for j := 0 to c.Count - 1 do
    begin
      aMethod(THTDataNode(c[j]).Data, THTDataNode(c[j]).Key, go);
      if not go then
      begin
        Result := THTDataNode(c[j]).Data;
        Exit;
      end;
    end;
  end;
end;

function TFPStringHashTable.CreateNewNode(const aKey: string): THTCustomNode;
begin
  Result := THTStringNode.CreateWith(aKey);
end;

procedure TFPStringHashTable.AddNode(ANode: THTCustomNode);
var chain: TFPObjectList;
begin
  chain := FindChainForAdd(ANode.Key);
  chain.Add(ANode);
end;

procedure TFPStringHashTable.SetData(const Index, AValue: string);
begin
  THTStringNode(FindOrCreateNew(Index)).Data := AValue;
end;

function TFPStringHashTable.GetData(const index: string): string;
var n: THTCustomNode;
begin
  n := Find(index);
  if n = nil then Result := '' else Result := THTStringNode(n).Data;
end;

procedure TFPStringHashTable.Add(const aKey, aItem: string);
var c: TFPObjectList; n: THTStringNode;
begin
  c := FindChainForAdd(aKey);
  n := THTStringNode(CreateNewNode(aKey));
  n.Data := aItem;
  c.Add(n);
end;

function TFPStringHashTable.Iterate(aMethod: TStringIteratorMethod): string;
var
  i, j: Integer;
  c: TFPObjectList;
  go: Boolean;
begin
  Result := '';
  go := True;
  for i := 0 to FHashTable.Count - 1 do
  begin
    c := TFPObjectList(FHashTable[i]);
    if c = nil then Continue;
    for j := 0 to c.Count - 1 do
    begin
      aMethod(THTStringNode(c[j]).Data, THTStringNode(c[j]).Key, go);
      if not go then
      begin
        Result := THTStringNode(c[j]).Data;
        Exit;
      end;
    end;
  end;
end;

function TFPStringHashTable.Iterate(aMethod: TStringIteratorCallback): string;
var
  i, j: Integer;
  c: TFPObjectList;
  go: Boolean;
begin
  Result := '';
  go := True;
  for i := 0 to FHashTable.Count - 1 do
  begin
    c := TFPObjectList(FHashTable[i]);
    if c = nil then Continue;
    for j := 0 to c.Count - 1 do
    begin
      aMethod(THTStringNode(c[j]).Data, THTStringNode(c[j]).Key, go);
      if not go then
      begin
        Result := THTStringNode(c[j]).Data;
        Exit;
      end;
    end;
  end;
end;

destructor THTOwnedObjectNode.Destroy;
begin
  FData.Free;
  inherited Destroy;
end;

constructor TFPObjectHashTable.Create(AOwnsObjects: Boolean);
begin
  inherited Create;
  FOwnsObjects := AOwnsObjects;
end;

constructor TFPObjectHashTable.CreateWith(AHashTableSize: LongWord; aHashFunc: THashFunction; AOwnsObjects: Boolean);
begin
  inherited CreateWith(AHashTableSize, aHashFunc);
  FOwnsObjects := AOwnsObjects;
end;

function TFPObjectHashTable.CreateNewNode(const aKey: string): THTCustomNode;
begin
  if FOwnsObjects then Result := THTOwnedObjectNode.CreateWith(aKey)
  else Result := THTObjectNode.CreateWith(aKey);
end;

procedure TFPObjectHashTable.AddNode(ANode: THTCustomNode);
var chain: TFPObjectList;
begin
  chain := FindChainForAdd(ANode.Key);
  chain.Add(ANode);
end;

procedure TFPObjectHashTable.SetData(const Index: string; AObject: TObject);
begin
  THTObjectNode(FindOrCreateNew(Index)).Data := AObject;
end;

function TFPObjectHashTable.GetData(const index: string): TObject;
var n: THTCustomNode;
begin
  n := Find(index);
  if n = nil then Result := nil else Result := THTObjectNode(n).Data;
end;

procedure TFPObjectHashTable.Add(const aKey: string; AItem: TObject);
var c: TFPObjectList; n: THTObjectNode;
begin
  c := FindChainForAdd(aKey);
  n := THTObjectNode(CreateNewNode(aKey));
  n.Data := AItem;
  c.Add(n);
end;

function TFPObjectHashTable.Iterate(aMethod: TObjectIteratorMethod): TObject;
var
  i, j: Integer;
  c: TFPObjectList;
  go: Boolean;
begin
  Result := nil;
  go := True;
  for i := 0 to FHashTable.Count - 1 do
  begin
    c := TFPObjectList(FHashTable[i]);
    if c = nil then Continue;
    for j := 0 to c.Count - 1 do
    begin
      aMethod(THTObjectNode(c[j]).Data, THTObjectNode(c[j]).Key, go);
      if not go then
      begin
        Result := THTObjectNode(c[j]).Data;
        Exit;
      end;
    end;
  end;
end;

function TFPObjectHashTable.Iterate(aMethod: TObjectIteratorCallback): TObject;
var
  i, j: Integer;
  c: TFPObjectList;
  go: Boolean;
begin
  Result := nil;
  go := True;
  for i := 0 to FHashTable.Count - 1 do
  begin
    c := TFPObjectList(FHashTable[i]);
    if c = nil then Continue;
    for j := 0 to c.Count - 1 do
    begin
      aMethod(THTObjectNode(c[j]).Data, THTObjectNode(c[j]).Key, go);
      if not go then
      begin
        Result := THTObjectNode(c[j]).Data;
        Exit;
      end;
    end;
  end;
end;

{ ---- the bucket lists ---- }

destructor TCustomBucketList.Destroy;
begin
  Clear;
  inherited Destroy;
end;

procedure TCustomBucketList.Clear;
var i: Integer;
begin
  for i := 0 to High(FBuckets) do
  begin
    FBuckets[i].Count := 0;
    SetLength(FBuckets[i].Items, 0);
  end;
end;

function TCustomBucketList.GetBucketCount: Integer;
begin
  Result := Length(FBuckets);
end;

procedure TCustomBucketList.SetBucketCount(const Value: Integer);
begin
  SetLength(FBuckets, Value);
end;

function TCustomBucketList.FindItem(AItem: Pointer; out ABucket, AIndex: Integer): Boolean;
var i: Integer;
begin
  ABucket := BucketFor(AItem);
  AIndex := -1;
  Result := False;
  for i := 0 to FBuckets[ABucket].Count - 1 do
    if FBuckets[ABucket].Items[i].Item = AItem then
    begin
      AIndex := i;
      Result := True;
      Exit;
    end;
end;

procedure TCustomBucketList.GetBucketItem(AItem: Pointer; out ABucket, AIndex: Integer);
begin
  if not FindItem(AItem, ABucket, AIndex) then
    raise EListError.CreateFmt(SNoSuchItem, [AItem]);
end;

function TCustomBucketList.GetData(AItem: Pointer): Pointer;
var b, i: Integer;
begin
  GetBucketItem(AItem, b, i);
  Result := FBuckets[b].Items[i].Data;
end;

procedure TCustomBucketList.SetData(AItem: Pointer; const AData: Pointer);
var b, i: Integer;
begin
  GetBucketItem(AItem, b, i);
  FBuckets[b].Items[i].Data := AData;
end;

function TCustomBucketList.AddItem(ABucket: Integer; AItem, AData: Pointer): Pointer;
var n: Integer;
begin
  n := FBuckets[ABucket].Count;
  if n = Length(FBuckets[ABucket].Items) then
    SetLength(FBuckets[ABucket].Items, n * 2 + 4);
  FBuckets[ABucket].Items[n].Item := AItem;
  FBuckets[ABucket].Items[n].Data := AData;
  FBuckets[ABucket].Count := n + 1;
  Result := AData;
end;

function TCustomBucketList.DeleteItem(ABucket: Integer; AIndex: Integer): Pointer;
var i, n: Integer;
begin
  Result := FBuckets[ABucket].Items[AIndex].Data;
  n := FBuckets[ABucket].Count - 1;
  for i := AIndex to n - 1 do
    FBuckets[ABucket].Items[i] := FBuckets[ABucket].Items[i + 1];
  FBuckets[ABucket].Count := n;
end;

function TCustomBucketList.Add(AItem, AData: Pointer): Pointer;
var b, i: Integer;
begin
  if FindItem(AItem, b, i) then
    raise EListError.CreateFmt(SItemExists, [AItem]);
  Result := AddItem(b, AItem, AData);
end;

procedure TCustomBucketList.Assign(AList: TCustomBucketList);
var i, j: Integer;
begin
  if (AList = nil) or (AList = Self) then Exit;
  Clear;
  for i := 0 to High(AList.FBuckets) do
    for j := 0 to AList.FBuckets[i].Count - 1 do
      Add(AList.FBuckets[i].Items[j].Item, AList.FBuckets[i].Items[j].Data);
end;

function TCustomBucketList.Exists(AItem: Pointer): Boolean;
var b, i: Integer;
begin
  Result := FindItem(AItem, b, i);
end;

function TCustomBucketList.Find(AItem: Pointer; out AData: Pointer): Boolean;
var b, i: Integer;
begin
  AData := nil;
  Result := FindItem(AItem, b, i);
  if Result then AData := FBuckets[b].Items[i].Data;
end;

function TCustomBucketList.ForEach(AProc: TBucketProc; AInfo: Pointer): Boolean;
var i, j: Integer;
begin
  Result := True;
  for i := 0 to High(FBuckets) do
    for j := 0 to FBuckets[i].Count - 1 do
    begin
      AProc(AInfo, FBuckets[i].Items[j].Item, FBuckets[i].Items[j].Data, Result);
      if not Result then Exit;
    end;
end;

function TCustomBucketList.ForEach(AProc: TBucketProcObject): Boolean;
var i, j: Integer;
begin
  Result := True;
  for i := 0 to High(FBuckets) do
    for j := 0 to FBuckets[i].Count - 1 do
    begin
      AProc(FBuckets[i].Items[j].Item, FBuckets[i].Items[j].Data, Result);
      if not Result then Exit;
    end;
end;

function TCustomBucketList.Remove(AItem: Pointer): Pointer;
var b, i: Integer;
begin
  if FindItem(AItem, b, i) then Result := DeleteItem(b, i)
  else Result := nil;
end;

constructor TBucketList.Create(ABuckets: TBucketListSizes);
var n, i: Integer;
begin
  inherited Create;
  n := 2;
  for i := 1 to Ord(ABuckets) do n := n * 2;
  FBucketMask := Byte(n - 1);
  SetBucketCount(n);
end;

function TBucketList.BucketFor(AItem: Pointer): Integer;
begin
  { blocks are aligned: the low bits say nothing }
  Result := Integer((PtrUInt(AItem) shr 4) and FBucketMask);
end;

function TObjectBucketList.GetData(AItem: TObject): TObject;
begin
  Result := TObject(inherited GetData(Pointer(AItem)));
end;

procedure TObjectBucketList.SetData(AItem: TObject; const AData: TObject);
begin
  inherited SetData(Pointer(AItem), Pointer(AData));
end;

function TObjectBucketList.Add(AItem, AData: TObject): TObject;
begin
  Result := TObject(inherited Add(Pointer(AItem), Pointer(AData)));
end;

function TObjectBucketList.Remove(AItem: TObject): TObject;
begin
  Result := TObject(inherited Remove(Pointer(AItem)));
end;

end.
