{ SPDX-License-Identifier: Zlib }
unit glinkedlist;
{ A list linked both ways; of fcl-stl by its interface. An item knows its list,
  so a value can be put beside it. feature-p-fcl-stl-units }
{$mode delphi}{$H+}
interface

type
  TCollectionNotification = (cnAdded, cnRemoved, cnExtracted);
  TCollectionNotifyEvent<T> = procedure(Sender: TObject; const Item: T;
    Action: TCollectionNotification) of object;

  TLinkedList<T> = class
  type
    PItem = ^TItem;
    TItem = record
    private
      List: TLinkedList<T>;
    public
      Data: T;
      Prev: PItem;
      Next: PItem;
      function IsFirst: Boolean; inline;
      function IsLast: Boolean; inline;
      function IsSingle: Boolean; inline;
      function InsertAfter(const Value: T): PItem; inline;
      function InsertBefore(const Value: T): PItem; inline;
    end;
    TTraverseFunc = function(Item: PItem; ud: Pointer): Boolean;
  private
    FCount: Integer;
    FFirst, FLast: PItem;
    FOnNotify: TCollectionNotifyEvent<T>;
    function NewItem(const Value: T): PItem;
  protected
    procedure DoNotify(const Item: T; Action: TCollectionNotification);
    procedure Traverse(cb: TTraverseFunc; ud: Pointer);
    procedure LinkAfter(Pos, Item: PItem);
    procedure LinkBefore(Pos, Item: PItem);
    procedure Unlink(Item: PItem);
  public
    destructor Destroy; override;
    procedure Clear;
    procedure Delete(Item: PItem);
    function InsertFirst(const Value: T): PItem;
    function InsertLast(const Value: T): PItem;
    function InsertAfter(Item: PItem; const Value: T): PItem;
    function InsertBefore(Item: PItem; const Value: T): PItem;
    procedure RotateLeft;
    procedure RotateRight;
    property Count: Integer read FCount;
    property First: PItem read FFirst;
    property Last: PItem read FLast;
    property OnNotify: TCollectionNotifyEvent<T> read FOnNotify write FOnNotify;
  type
    TEnumerator = class
    private
      FList: TLinkedList<T>;
      FCurrent: PItem;
    protected
      function DoGetCurrent: T;
      function DoMoveNext: Boolean;
    public
      constructor Create(AList: TLinkedList<T>);
      function MoveNext: Boolean;
      property Current: T read DoGetCurrent;
    end;
    function GetEnumerator: TEnumerator; reintroduce;
  end;

implementation

function TLinkedList<T>.TItem.IsFirst: Boolean;
begin
  Result := Prev = nil;
end;

function TLinkedList<T>.TItem.IsLast: Boolean;
begin
  Result := Next = nil;
end;

function TLinkedList<T>.TItem.IsSingle: Boolean;
begin
  Result := (Prev = nil) and (Next = nil);
end;

function TLinkedList<T>.TItem.InsertAfter(const Value: T): PItem;
begin
  Result := List.InsertAfter(@Self, Value);
end;

function TLinkedList<T>.TItem.InsertBefore(const Value: T): PItem;
begin
  Result := List.InsertBefore(@Self, Value);
end;

destructor TLinkedList<T>.Destroy;
begin
  Clear;
  inherited Destroy;
end;

function TLinkedList<T>.NewItem(const Value: T): PItem;
begin
  New(Result);
  Result^.List := Self;
  Result^.Data := Value;
  Result^.Prev := nil;
  Result^.Next := nil;
end;

procedure TLinkedList<T>.DoNotify(const Item: T; Action: TCollectionNotification);
begin
  if Assigned(FOnNotify) then FOnNotify(Self, Item, Action);
end;

procedure TLinkedList<T>.Traverse(cb: TTraverseFunc; ud: Pointer);
{ until cb says False }
var p, n: PItem;
begin
  p := FFirst;
  while p <> nil do
  begin
    n := p^.Next;
    if not cb(p, ud) then Break;
    p := n;
  end;
end;

procedure TLinkedList<T>.LinkAfter(Pos, Item: PItem);
begin
  if Pos = nil then
  begin
    FFirst := Item;
    FLast := Item;
    Exit;
  end;
  Item^.Prev := Pos;
  Item^.Next := Pos^.Next;
  if Pos^.Next = nil then FLast := Item else Pos^.Next^.Prev := Item;
  Pos^.Next := Item;
end;

procedure TLinkedList<T>.LinkBefore(Pos, Item: PItem);
begin
  if Pos = nil then
  begin
    FFirst := Item;
    FLast := Item;
    Exit;
  end;
  Item^.Next := Pos;
  Item^.Prev := Pos^.Prev;
  if Pos^.Prev = nil then FFirst := Item else Pos^.Prev^.Next := Item;
  Pos^.Prev := Item;
end;

procedure TLinkedList<T>.Unlink(Item: PItem);
begin
  if Item^.Prev = nil then FFirst := Item^.Next else Item^.Prev^.Next := Item^.Next;
  if Item^.Next = nil then FLast := Item^.Prev else Item^.Next^.Prev := Item^.Prev;
  Item^.Prev := nil;
  Item^.Next := nil;
end;

procedure TLinkedList<T>.Delete(Item: PItem);
begin
  if Item = nil then Exit;
  Unlink(Item);
  Dec(FCount);
  DoNotify(Item^.Data, cnRemoved);
  Dispose(Item);
end;

procedure TLinkedList<T>.Clear;
begin
  while FFirst <> nil do Delete(FFirst);
end;

function TLinkedList<T>.InsertAfter(Item: PItem; const Value: T): PItem;
begin
  Result := NewItem(Value);
  LinkAfter(Item, Result);
  Inc(FCount);
  DoNotify(Value, cnAdded);
end;

function TLinkedList<T>.InsertBefore(Item: PItem; const Value: T): PItem;
begin
  Result := NewItem(Value);
  LinkBefore(Item, Result);
  Inc(FCount);
  DoNotify(Value, cnAdded);
end;

function TLinkedList<T>.InsertFirst(const Value: T): PItem;
begin
  Result := InsertBefore(FFirst, Value);
end;

function TLinkedList<T>.InsertLast(const Value: T): PItem;
begin
  Result := InsertAfter(FLast, Value);
end;

procedure TLinkedList<T>.RotateLeft;
var p: PItem;
begin
  p := FFirst;
  if (p = nil) or (p = FLast) then Exit;
  Unlink(p);
  LinkAfter(FLast, p);
end;

procedure TLinkedList<T>.RotateRight;
var p: PItem;
begin
  p := FLast;
  if (p = nil) or (p = FFirst) then Exit;
  Unlink(p);
  LinkBefore(FFirst, p);
end;

constructor TLinkedList<T>.TEnumerator.Create(AList: TLinkedList<T>);
begin
  inherited Create;
  FList := AList;
  FCurrent := nil;
end;

function TLinkedList<T>.TEnumerator.DoGetCurrent: T;
begin
  Result := FCurrent^.Data;
end;

function TLinkedList<T>.TEnumerator.DoMoveNext: Boolean;
begin
  if FCurrent = nil then FCurrent := FList.FFirst
  else FCurrent := FCurrent^.Next;
  Result := FCurrent <> nil;
end;

function TLinkedList<T>.TEnumerator.MoveNext: Boolean;
begin
  Result := DoMoveNext;
end;

function TLinkedList<T>.GetEnumerator: TEnumerator;
begin
  Result := TEnumerator.Create(Self);
end;

end.
