{ SPDX-License-Identifier: Zlib }
unit gpriorityqueue;
{ The greatest first, by TCompare.c(a, b) = a before b; of fcl-stl by its
  interface. A binary heap. feature-p-fcl-stl-units }
{$mode objfpc}{$H+}
interface

uses gvector;

type
  generic TPriorityQueue<T, TCompare> = class
  private
  type
    TContainer = specialize TVector<T>;
  var
    FData: TContainer;
  public
    constructor Create;
    destructor Destroy; override;
    function Top: T; inline;
    procedure Pop;
    procedure Push(value: T);
    function Size: SizeUInt; inline;
    function IsEmpty: Boolean; inline;
  end;

implementation

constructor TPriorityQueue.Create;
begin
  inherited Create;
  FData := TContainer.Create;
end;

destructor TPriorityQueue.Destroy;
begin
  FData.Free;
  inherited Destroy;
end;

function TPriorityQueue.Top: T;
begin
  Result := FData.Front;
end;

function TPriorityQueue.Size: SizeUInt;
begin
  Result := FData.Size;
end;

function TPriorityQueue.IsEmpty: Boolean;
begin
  Result := FData.IsEmpty;
end;

procedure TPriorityQueue.Push(value: T);
var i, up: SizeUInt;
begin
  FData.PushBack(value);
  i := FData.Size - 1;
  while i > 0 do
  begin
    up := (i - 1) div 2;
    if not TCompare.c(FData[up], value) then Break;
    FData[i] := FData[up];
    i := up;
  end;
  FData[i] := value;
end;

procedure TPriorityQueue.Pop;
var i, k, n: SizeUInt; v: T;
begin
  if FData.IsEmpty then Exit;
  v := FData.Back;
  FData.PopBack;
  n := FData.Size;
  if n = 0 then Exit;
  i := 0;
  while 2 * i + 1 < n do
  begin
    k := 2 * i + 1;
    if (k + 1 < n) and TCompare.c(FData[k], FData[k + 1]) then Inc(k);
    if not TCompare.c(v, FData[k]) then Break;
    FData[i] := FData[k];
    i := k;
  end;
  FData[i] := v;
end;

end.
