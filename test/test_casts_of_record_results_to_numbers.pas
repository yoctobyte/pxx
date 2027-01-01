program test_casts_of_record_results_to_numbers; {$mode objfpc}{$modeswitch advancedrecords}
var kase: Integer;
type TV = record x, y: SmallInt; class operator explicit(a: TV): Integer; class operator explicit(a: TV): string; class function mk(a, b: Integer): TV; static; end; TW = record x, y: SmallInt; end; TB = packed record a, b, c, d, e, f, g, h: Byte; end; T1 = record b: Byte; end; TC = class function w: TW; virtual; end;
class operator TV.explicit(a: TV): Integer; begin result := a.x * 100 + a.y; end; class operator TV.explicit(a: TV): string; begin str(a.x, result); result := '<' + result + '>'; end; class function TV.mk(a, b: Integer): TV; begin result.x := a; result.y := b; end;
function mw(a, b: Integer): TW; begin result.x := a; result.y := b; end; function m8: TB; begin fillchar(result, 8, 1); end; function m1: T1; begin result.b := 65; end; function TC.w: TW; begin result := mw(2, 3); end;
var a: TV; w: TW; c: TC;
procedure main;
begin case kase of 0: write(Integer(TV.mk(5, 1))); 1: write(LongInt(TV.mk(5, 1))); 2: write(LongInt(a)); 3: write(string(TV.mk(6, 7))); 4: write(LongInt(mw(1, 1))); 5: write(LongInt(w)); 6: write(Int64(m8)); 7: write(Char(m1)); 8: write(TV(mw(8, 9)).x); 9: write(LongInt(c.w)); 10: write(LongWord(mw(1, 2))); 11: write(LongInt(a) + 1, LongInt(TV.mk(1, 1)) + 1); 12: write(Byte(m1) + 1); end; writeln;
end;
begin a := TV.mk(1, 2); w := mw(3, 4); c := TC.Create;
  for kase := 0 to 12 do main;
end.
