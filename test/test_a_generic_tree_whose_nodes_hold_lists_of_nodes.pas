{ The usual tree. }
{$mode delphi}{$H+}
uses Generics.Collections;
type
  TTree<T> = class
  type
    TNode = class
      Value: T; Parent: TNode; Children: TObjectList<TNode>;
      constructor Create(const V: T; P: TNode); destructor Destroy; override;
      function Add(const V: T): TNode;
    end;
  private FRoot: TNode;
  public
    constructor Create(const V: T); destructor Destroy; override;
    function Count: Integer; property Root: TNode read FRoot;
  end;
constructor TTree<T>.TNode.Create(const V: T; P: TNode); begin Value := V; Parent := P; Children := TObjectList<TNode>.Create(True); end;
destructor TTree<T>.TNode.Destroy; begin Children.Free; inherited; end;
function TTree<T>.TNode.Add(const V: T): TNode; begin Result := TNode.Create(V, Self); Children.Add(Result); end;
constructor TTree<T>.Create(const V: T); begin FRoot := TNode.Create(V, nil); end;
destructor TTree<T>.Destroy; begin FRoot.Free; inherited; end;
function TTree<T>.Count: Integer;
  function Go(N: TNode): Integer; var C: TNode; begin Result := 1; for C in N.Children do Inc(Result, Go(C)); end;
begin Result := Go(FRoot); end;
var t: TTree<string>; u: TTree<Integer>;
begin
  t := TTree<string>.Create('r'); t.Root.Add('a').Add('b'); t.Root.Add('c'); WriteLn(t.Count, ' ', t.Root.Children[0].Children[0].Value, ' ', t.Root.Children[1].Parent.Value); t.Free;
  u := TTree<Integer>.Create(1); u.Root.Add(2); WriteLn(u.Count, u.Root.Children.Count, u.Root.Children[0].Value); u.Free;
end.
