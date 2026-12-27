{ as contnrs does it }
{$mode objfpc}
uses Classes;
type TCb = procedure(data: TObject; arg: Pointer) of object; TScb = procedure(data: TObject; arg: Pointer);
  TX = class l: TFPList; procedure Hit(d: TObject; a: Pointer); procedure Go(p: TCb); procedure Go(p: TScb); end;
procedure TX.Hit(d: TObject; a: Pointer); begin WriteLn('hit ', d <> nil, a = nil); end;
procedure TX.Go(p: TCb); begin l.ForEachCall(TListCallback(p), nil); end;
procedure TX.Go(p: TScb); begin l.ForEachCall(TListStaticCallback(p), nil); end;
procedure S(d: TObject; a: Pointer); begin WriteLn('static ', d <> nil); end;
var x: TX; begin x := TX.Create; x.l := TFPList.Create; x.l.Add(x); x.Go(@x.Hit); x.Go(@S); x.l.Free; x.Free; end.
