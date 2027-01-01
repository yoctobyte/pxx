program test_casts_of_records_to_pointers_and_classes; {$mode objfpc}
var kase: Integer;
type TP = record p: Pointer; end; TO_ = class n: Integer; end; IA = interface function q: Integer; end; TI = class(TInterfacedObject, IA) function q: Integer; end; TF = function: Integer; PI_ = ^Integer; TPC = record c: PChar; end;
function TI.q: Integer; begin result := 6; end; function ff: Integer; begin result := 8; end;
var o: TO_; i: IA; r, f: TP; pc: TPC; k: Integer = 12; kk: TP; function mp: TP; begin result := r; end; function mf: TP; begin result := f; end; function mc: TPC; begin result := pc; end; function mk: TP; begin result := kk; end;
procedure main;
begin case kase of 0: write(Pointer(r) = pointer(o)); 1: write(TO_(r).n); 2: write(PInteger(kk)^); 3: write(TF(f)()); 4: write(PI_(kk)^); 5: write(string(PChar(pc))); 6: write(Pointer(mp) = pointer(o)); 7: write(TO_(mp).n); 8: write(PInteger(mk)^); 9: write(TF(mf)()); 10: write(PI_(mk)^); 11: write(string(PChar(mc))); 12: write(TObject(mp) = o); end; writeln;
end;
begin o := TO_.Create; o.n := 9; r.p := o; f.p := @ff; pc.c := 'xyz'; kk.p := @k;
  for kase := 0 to 12 do main;
end.
