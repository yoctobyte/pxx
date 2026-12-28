{ SPDX-License-Identifier: Zlib }
unit gdeque;
{ A ring that grows at both ends; of fcl-stl by its interface.
  feature-p-fcl-stl-units }
{$mode objfpc}{$H+}
interface

type
  generic TDeque<T> = class
  private
  type
    PT = ^T;
    TArr = array of T;
  var
    FRing: TArr;
    FCount, FStart: SizeUInt;
    function Slot(i: SizeUInt): SizeUInt; inline;
    procedure SetValue(Position: SizeUInt; Value: T); inline;
    function GetValue(Position: SizeUInt): T; inline;
    function GetMutable(Position: SizeUInt): PT; inline;
  public
    constructor Create;
    destructor Destroy; override;
    function Size: SizeUInt; inline;
    procedure Clear;
    procedure PushBack(Value: T); inline;
    procedure PushFront(Value: T); inline;
    procedure PopBack; inline;
    procedure PopFront; inline;
    function Front: T; inline;
    function Back: T; inline;
    function IsEmpty: Boolean; inline;
    procedure Reserve(cap: SizeUInt);
    procedure Resize(cap: SizeUInt);
    procedure Insert(Position: SizeUInt; Value: T);
    procedure Erase(Position: SizeUInt);
    property Items[i: SizeUInt]: T read GetValue write SetValue; default;
    property Mutable[i: SizeUInt]: PT read GetMutable;
  end;

implementation

constructor TDeque.Create;
begin
  inherited Create;
  FCount := 0;
  FStart := 0;
end;

destructor TDeque.Destroy;
begin
  Clear;
  inherited Destroy;
end;

function TDeque.Slot(i: SizeUInt): SizeUInt;
{ the length of the ring is a power of two }
begin
  Result := (FStart + i) and SizeUInt(Length(FRing) - 1);
end;

function TDeque.GetValue(Position: SizeUInt): T;
begin
  Assert(Position < FCount, 'Deque access out of range');
  Result := FRing[Slot(Position)];
end;

procedure TDeque.SetValue(Position: SizeUInt; Value: T);
begin
  Assert(Position < FCount, 'Deque access out of range');
  FRing[Slot(Position)] := Value;
end;

function TDeque.GetMutable(Position: SizeUInt): PT;
begin
  Assert(Position < FCount, 'Deque access out of range');
  Result := @FRing[Slot(Position)];
end;

function TDeque.Size: SizeUInt;
begin
  Result := FCount;
end;

function TDeque.IsEmpty: Boolean;
begin
  Result := FCount = 0;
end;

function TDeque.Front: T;
begin
  Assert(FCount > 0, 'Accessing empty deque');
  Result := FRing[FStart];
end;

function TDeque.Back: T;
begin
  Assert(FCount > 0, 'Accessing empty deque');
  Result := FRing[Slot(FCount - 1)];
end;

procedure TDeque.Reserve(cap: SizeUInt);
var n, i: SizeUInt; r: TArr;
begin
  if cap <= SizeUInt(Length(FRing)) then Exit;
  n := 4;
  while n < cap do n := n * 2;
  r := nil;
  SetLength(r, n);
  i := 0;
  while i < FCount do
  begin
    r[i] := FRing[Slot(i)];
    Inc(i);
  end;
  FRing := r;
  FStart := 0;
end;

procedure TDeque.Clear;
begin
  FRing := nil;
  FCount := 0;
  FStart := 0;
end;

procedure TDeque.PushBack(Value: T);
begin
  if FCount = SizeUInt(Length(FRing)) then Reserve(FCount + 1);
  FRing[Slot(FCount)] := Value;
  Inc(FCount);
end;

procedure TDeque.PushFront(Value: T);
begin
  if FCount = SizeUInt(Length(FRing)) then Reserve(FCount + 1);
  FStart := (FStart + SizeUInt(Length(FRing)) - 1) and SizeUInt(Length(FRing) - 1);
  FRing[FStart] := Value;
  Inc(FCount);
end;

procedure TDeque.PopBack;
begin
  if FCount = 0 then Exit;
  Dec(FCount);
  FRing[Slot(FCount)] := Default(T);
end;

procedure TDeque.PopFront;
begin
  if FCount = 0 then Exit;
  FRing[FStart] := Default(T);
  FStart := Slot(1);
  Dec(FCount);
end;

procedure TDeque.Resize(cap: SizeUInt);
begin
  while FCount > cap do PopBack;
  Reserve(cap);
  FCount := cap;
end;

procedure TDeque.Insert(Position: SizeUInt; Value: T);
var i: SizeUInt;
begin
  Assert(Position <= FCount, 'Deque access out of range');
  PushBack(Value);
  i := FCount - 1;
  while i > Position do
  begin
    FRing[Slot(i)] := FRing[Slot(i - 1)];
    Dec(i);
  end;
  FRing[Slot(Position)] := Value;
end;

procedure TDeque.Erase(Position: SizeUInt);
begin
  if Position >= FCount then Exit;
  while Position + 1 < FCount do
  begin
    FRing[Slot(Position)] := FRing[Slot(Position + 1)];
    Inc(Position);
  end;
  PopBack;
end;

end.
