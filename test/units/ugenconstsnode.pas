{$mode objfpc}{$H+}
unit ugenconstsnode;
interface
uses ugenconsts;
type
  generic TNode<T> = class
  public type TList = specialize TVec<TNode>;
  public D: T; C: TList; constructor Create;
  end;
implementation
constructor TNode.Create; begin C := TList.Create; end;
end.
