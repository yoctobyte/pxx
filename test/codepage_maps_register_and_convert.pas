{ The codepage map units FPC's compiler uses (widestr.pas), generated from
  glibc's charmaps by tools/gen_charmaps.py: each registers itself with
  charset at initialization, and converts both ways. Output is fpc 3.2.2's. }
program codepage_maps_register_and_convert;
uses charset, cp437, cp646, cp850, cp852, cp856, cp866, cp874, cp1250,
     cp1251, cp1252, cp1253, cp1254, cp1255, cp1256, cp1257, cp1258,
     cp8859_1, cp8859_2, cp8859_5;
const cps: array[0..18] of word = (437, 20127, 850, 852, 856, 866, 874, 1250,
  1251, 1252, 1253, 1254, 1255, 1256, 1257, 1258, 28591, 28592, 28595);
var i, b, sum, rt: longint; p: punicodemap; u: tunicodechar; s: shortstring;
begin
  for i := 0 to High(cps) do
  begin
    p := getmap(cps[i]);
    if p = nil then begin writeln(cps[i], ' missing'); continue; end;
    sum := 0; rt := 0;
    for b := 0 to p^.lastchar do
    begin
      u := getunicode(char(b), p);
      sum := (sum * 31 + longint(u)) and $FFFFFF;
      if u <> $FFFF then
      begin
        s := getascii(u, p);
        if (Length(s) = 1) and (Ord(s[1]) = b) then Inc(rt);
      end;
    end;
    writeln(p^.cpname, ' ', p^.cp, ' ', p^.lastchar, ' ', p^.reversemaplength, ' ', sum, ' ', rt);
  end;
  writeln(mappingavailable('cp1251'), ' ', mappingavailable(1251), ' ', mappingavailable(9999));
  writeln(getascii($0416, getmap('cp1251'))[1] = #198, ' ', getunicode(#$C6, getmap(1251)));
end.
