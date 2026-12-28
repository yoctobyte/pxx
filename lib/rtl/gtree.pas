{ SPDX-License-Identifier: Zlib }
unit gtree;
{ A tree whose nodes have any number of children; of fcl-stl by its interface.
  A tree frees its nodes. feature-p-fcl-stl-units }
{$mode objfpc}{$H+}
interface

uses gvector, gstack, gqueue;

type
  generic TTreeNode<T> = class
  public type
    TTreeNodeList = specialize TVector<TTreeNode>;
  protected
    FData: T;
    FChildren: TTreeNodeList;
  public
    constructor Create;
    constructor Create(const AData: T);
    destructor Destroy; override;
    property Data: T read FData write FData;
    property Children: TTreeNodeList read FChildren;
  end;

  generic TDepthFirstCallback<T> = procedure(const AData: T);
  generic TBreadthFirstCallback<T> = procedure(const AData: T);

  generic TTree<T> = class
  public type
    TTreeNodeType = specialize TTreeNode<T>;
    TDepthFirstCallbackType = specialize TDepthFirstCallback<T>;
    TBreadthFirstCallbackType = specialize TBreadthFirstCallback<T>;
  private type
    TStackType = specialize TStack<TTreeNodeType>;
    TQueueType = specialize TQueue<TTreeNodeType>;
  private
    FRoot: TTreeNodeType;
  public
    constructor Create;
    destructor Destroy; override;
    procedure DepthFirstTraverse(Callback: TDepthFirstCallbackType);
    procedure BreadthFirstTraverse(Callback: TBreadthFirstCallbackType);
    property Root: TTreeNodeType read FRoot write FRoot;
  end;

implementation

constructor TTreeNode.Create;
begin
  inherited Create;
  FChildren := TTreeNodeList.Create;
end;

constructor TTreeNode.Create(const AData: T);
begin
  Create;
  FData := AData;
end;

destructor TTreeNode.Destroy;
var i: SizeUInt;
begin
  i := FChildren.Size;
  while i > 0 do
  begin
    Dec(i);
    FChildren[i].Free;
  end;
  FChildren.Free;
  inherited Destroy;
end;

constructor TTree.Create;
begin
  inherited Create;
  FRoot := nil;
end;

destructor TTree.Destroy;
begin
  FRoot.Free;
  inherited Destroy;
end;

procedure TTree.DepthFirstTraverse(Callback: TDepthFirstCallbackType);
{ a node, then its children, the last one first as in fpc }
var s: TStackType; n: TTreeNodeType; i: SizeUInt;
begin
  if FRoot = nil then Exit;
  s := TStackType.Create;
  s.Push(FRoot);
  while not s.IsEmpty do
  begin
    n := s.Top;
    s.Pop;
    Callback(n.Data);
    i := 0;
    while i < n.Children.Size do
    begin
      s.Push(n.Children[i]);
      Inc(i);
    end;
  end;
  s.Free;
end;

procedure TTree.BreadthFirstTraverse(Callback: TBreadthFirstCallbackType);
var q: TQueueType; n: TTreeNodeType; i: SizeUInt;
begin
  if FRoot = nil then Exit;
  q := TQueueType.Create;
  q.Push(FRoot);
  while not q.IsEmpty do
  begin
    n := q.Front;
    q.Pop;
    Callback(n.Data);
    i := 0;
    while i < n.Children.Size do
    begin
      q.Push(n.Children[i]);
      Inc(i);
    end;
  end;
  q.Free;
end;

end.
