{ SPDX-License-Identifier: Zlib }
unit gstack;
{ Last in, first out; of fcl-stl by its interface. feature-p-fcl-stl-units }
{$mode objfpc}{$H+}
interface

uses gvector;

type
  generic TStack<T> = class
  private
  type
    TContainer = specialize TVector<T>;
  var
    FData: TContainer;
  public
    constructor Create;
    destructor Destroy; override;
    procedure Clear;
    procedure Push(x: T); inline;
    procedure Pop; inline;
    function Top: T; inline;
    function Size: LongInt; inline;
    function IsEmpty: Boolean; inline;
  end;

implementation

constructor TStack.Create;
begin
  inherited Create;
  FData := TContainer.Create;
end;

destructor TStack.Destroy;
begin
  FData.Free;
  inherited Destroy;
end;

procedure TStack.Clear;
begin
  FData.Clear;
end;

procedure TStack.Push(x: T);
begin
  FData.PushBack(x);
end;

procedure TStack.Pop;
begin
  FData.PopBack;
end;

function TStack.Top: T;
begin
  Result := FData.Back;
end;

function TStack.Size: LongInt;
begin
  Result := FData.Size;
end;

function TStack.IsEmpty: Boolean;
begin
  Result := FData.IsEmpty;
end;

end.
