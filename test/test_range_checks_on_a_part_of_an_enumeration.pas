{ Succ, Inc, fields }
{$mode objfpc}{$R+}
uses SysUtils;
type TDay = (Mon, Tue, Wed, Thu, Fri, Sat, Sun); TWork = Mon..Fri; TR = record w: TWork; d: TDay; end;
var w: TWork; r: TR; k: Integer; c: TObject; d: TDay;
begin
  for k := 0 to 9 do try w := Thu; r.w := Fri; r.d := Sat; d := Sun; case k of 0: w := Succ(w); 1: begin Inc(w); Inc(w); end; 2: r.w := Succ(r.w); 3: Inc(r.w); 4: r.d := Succ(r.d); 5: Inc(r.d, 2); 6: begin w := Mon; w := Pred(w); end; 7: w := d; 8: begin w := Mon; Dec(w); end; 9: r.w := Pred(r.d); end; WriteLn(k, ' ', Ord(w), Ord(r.w), Ord(r.d)); except on e: ERangeError do WriteLn(k, ' range'); end;
end.
