{ IFPObserver, Supports }
{$mode objfpc}{$H+}
uses Classes, SysUtils;
type TW = class(TObject, IFPObserver) procedure FPOObservedChanged(ASender: TObject; Operation: TFPObservedOperation; Data: Pointer); end;
procedure TW.FPOObservedChanged(ASender: TObject; Operation: TFPObservedOperation; Data: Pointer);
begin WriteLn('changed ', Ord(Operation), ' ', ASender = nil); end;
var w: TW; i: IFPObserver;
begin w := TW.Create; WriteLn(Supports(w, IFPObserver)); i := w; i.FPOObservedChanged(nil, ooDeleteItem, nil); i := nil; w.Free; WriteLn('done'); end.
