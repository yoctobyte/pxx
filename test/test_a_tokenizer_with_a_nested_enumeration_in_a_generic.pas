{ Everyday program. }
{$mode objfpc}{$H+}
uses Generics.Collections;
type
  generic TG<T> = class
  public type
    PItem = ^TItem;
    TItem = record V: T; Next: PItem; end;
    TKind = (kA, kB);
    TInfo = class Name: string; Kind: TKind; Owner: TInfo; Kids: array of TInfo; function Depth: Integer; end;
  private type TInfoList = specialize TObjectList<TInfo>; TItems = specialize TList<TItem>;
  public
    Infos: TInfoList; Items: TItems;
    constructor Create; destructor Destroy; override;
    function Add(const N: string; O: TInfo): TInfo;
    procedure Push(const V: T);
  end;
function TG.TInfo.Depth: Integer; begin if Owner = nil then Result := 0 else Result := Owner.Depth + 1; end;
constructor TG.Create; begin Infos := TInfoList.Create(True); Items := TItems.Create; end;
destructor TG.Destroy; begin Infos.Free; Items.Free; inherited; end;
function TG.Add(const N: string; O: TInfo): TInfo;
begin Result := TInfo.Create; Result.Name := N; Result.Owner := O; Result.Kind := kB; if O <> nil then begin SetLength(O.Kids, Length(O.Kids) + 1); O.Kids[High(O.Kids)] := Result; end; Infos.Add(Result); end;
procedure TG.Push(const V: T); var I: TItem; begin I.V := V; I.Next := nil; Items.Add(I); end;
type TGI = specialize TG<Integer>; TGS = specialize TG<string>;
var g: TGI; s: TGS; a, b, c: TGI.TInfo; i: Integer; p: TGI.PItem; it: TGI.TItem;
begin
  g := TGI.Create; a := g.Add('root', nil); b := g.Add('kid', a); c := g.Add('grand', b);
  WriteLn(c.Depth, b.Depth, a.Depth, ' ', Length(a.Kids), ' ', a.Kids[0].Name, ' ', Ord(c.Kind));
  for i := 1 to 3 do g.Push(i * 5); it := g.Items[1]; p := @it; WriteLn(p^.V, ' ', p^.Next = nil, ' ', g.Items.Count); g.Free;
  s := TGS.Create; s.Push('x'); s.Push('y'); WriteLn(s.Items[1].V, s.Infos.Count, s.Add('q', nil).Depth); s.Free;
end.
