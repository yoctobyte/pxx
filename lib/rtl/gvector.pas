{ SPDX-License-Identifier: Zlib }
unit gvector;
{ A growing array, of fcl-stl by its interface. feature-p-fcl-stl-units }
{$mode objfpc}{$H+}
interface

type
  generic TVector<T> = class
  private
  type
    PT = ^T;
    TArr = array of T;
  var
    FItems: TArr;
    FCount: SizeUInt;
    procedure SetValue(Position: SizeUInt; const Value: T); inline;
    function GetValue(Position: SizeUInt): T; inline;
    function GetMutable(Position: SizeUInt): PT; inline;
    procedure Grow;
  type
    TVectorEnumerator = class
    private
      FVector: TVector;
      FNext: SizeUInt;
      function GetCurrent: T; inline;
    public
      constructor Create(AVector: TVector);
      function GetEnumerator: TVectorEnumerator; inline;
      function MoveNext: Boolean; inline;
      property Current: T read GetCurrent;
    end;
  public
    constructor Create;
    function Size: SizeUInt; inline;
    procedure PushBack(const Value: T); inline;
    procedure PopBack; inline;
    function IsEmpty: Boolean; inline;
    procedure Insert(Position: SizeUInt; const Value: T);
    procedure Erase(Position: SizeUInt);
    procedure Clear; inline;
    function Front: T; inline;
    function Back: T; inline;
    procedure Reserve(Num: SizeUInt);
    procedure Resize(Num: SizeUInt);
    function GetEnumerator: TVectorEnumerator; inline;
    property Items[i: SizeUInt]: T read GetValue write SetValue; default;
    property Mutable[i: SizeUInt]: PT read GetMutable;
  end;

implementation

constructor TVector.TVectorEnumerator.Create(AVector: TVector);
begin
  inherited Create;
  FVector := AVector;
end;

function TVector.TVectorEnumerator.GetEnumerator: TVectorEnumerator;
begin
  Result := Self;
end;

function TVector.TVectorEnumerator.GetCurrent: T;
begin
  Result := FVector.FItems[FNext - 1];
end;

function TVector.TVectorEnumerator.MoveNext: Boolean;
begin
  Result := FNext < FVector.FCount;
  if Result then Inc(FNext);
end;

constructor TVector.Create;
begin
  inherited Create;
  FCount := 0;
end;

function TVector.GetValue(Position: SizeUInt): T;
begin
  Assert(Position < FCount, 'Vector position out of range');
  Result := FItems[Position];
end;

procedure TVector.SetValue(Position: SizeUInt; const Value: T);
begin
  Assert(Position < FCount, 'Vector position out of range');
  FItems[Position] := Value;
end;

function TVector.GetMutable(Position: SizeUInt): PT;
begin
  Assert(Position < FCount, 'Vector position out of range');
  Result := @FItems[Position];
end;

function TVector.Size: SizeUInt;
begin
  Result := FCount;
end;

function TVector.IsEmpty: Boolean;
begin
  Result := FCount = 0;
end;

function TVector.Front: T;
begin
  Assert(FCount > 0, 'Accessing element of empty vector');
  Result := FItems[0];
end;

function TVector.Back: T;
begin
  Assert(FCount > 0, 'Accessing element of empty vector');
  Result := FItems[FCount - 1];
end;

procedure TVector.Grow;
begin
  if FCount < 4 then SetLength(FItems, 4)
  else SetLength(FItems, FCount * 2);
end;

procedure TVector.PushBack(const Value: T);
var v: T;
begin
  if FCount = SizeUInt(Length(FItems)) then
  begin
    v := Value;          { it may be one of ours, about to move }
    Grow;
    FItems[FCount] := v;
  end
  else
    FItems[FCount] := Value;
  Inc(FCount);
end;

procedure TVector.PopBack;
begin
  if FCount = 0 then Exit;
  Dec(FCount);
  FItems[FCount] := Default(T);     { let go of what it holds }
end;

procedure TVector.Insert(Position: SizeUInt; const Value: T);
var i: SizeUInt; v: T;
begin
  Assert(Position <= FCount, 'Vector position out of range');
  v := Value;
  if FCount = SizeUInt(Length(FItems)) then Grow;
  i := FCount;
  while i > Position do
  begin
    FItems[i] := FItems[i - 1];
    Dec(i);
  end;
  FItems[Position] := v;
  Inc(FCount);
end;

procedure TVector.Erase(Position: SizeUInt);
begin
  if Position >= FCount then Exit;
  Dec(FCount);
  while Position < FCount do
  begin
    FItems[Position] := FItems[Position + 1];
    Inc(Position);
  end;
  FItems[FCount] := Default(T);
end;

procedure TVector.Clear;
begin
  FItems := nil;
  FCount := 0;
end;

procedure TVector.Reserve(Num: SizeUInt);
begin
  if Num > SizeUInt(Length(FItems)) then SetLength(FItems, Num);
end;

procedure TVector.Resize(Num: SizeUInt);
begin
  while FCount > Num do PopBack;
  Reserve(Num);
  FCount := Num;
end;

function TVector.GetEnumerator: TVectorEnumerator;
begin
  Result := TVectorEnumerator.Create(Self);
end;

end.
