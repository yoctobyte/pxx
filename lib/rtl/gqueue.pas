{ SPDX-License-Identifier: Zlib }
unit gqueue;
{ First in, first out; of fcl-stl by its interface. feature-p-fcl-stl-units }
{$mode objfpc}{$H+}
interface

uses gdeque;

type
  generic TQueue<T> = class
  private
  type
    TContainer = specialize TDeque<T>;
  var
    FData: TContainer;
  public
    constructor Create;
    destructor Destroy; override;
    procedure Push(value: T); inline;
    procedure Pop; inline;
    function Front: T; inline;
    function Size: SizeUInt; inline;
    function IsEmpty: Boolean; inline;
  end;

implementation

constructor TQueue.Create;
begin
  inherited Create;
  FData := TContainer.Create;
end;

destructor TQueue.Destroy;
begin
  FData.Free;
  inherited Destroy;
end;

procedure TQueue.Push(value: T);
begin
  FData.PushBack(value);
end;

procedure TQueue.Pop;
begin
  FData.PopFront;
end;

function TQueue.Front: T;
begin
  Result := FData.Front;
end;

function TQueue.Size: SizeUInt;
begin
  Result := FData.Size;
end;

function TQueue.IsEmpty: Boolean;
begin
  Result := FData.IsEmpty;
end;

end.
