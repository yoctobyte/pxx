{$mode objfpc}{$H+}
{ `uses TypInfo` replaced PString by a pointer to the unit's internal name
  strings: PString(@s)^ gave the wrong length and text.
  bug-p-uses-typinfo-replaces-pstring }
uses SysUtils, TypInfo;
type
  TCol = (cRed, cGreen);
  {$M+} TPub = class private FS: string; FC: TCol; published property S: string read FS write FS; property C: TCol read FC write FC; end; {$M-}
var s: string = 'hello'; p: PString; o: TPub; pi: PPropInfo; a: array[0..1] of string; pl: PPropList; i, n: Integer; pa: PAnsiString;
begin
  p := @s; WriteLn(p^, Length(p^), SizeOf(p^)); p^ := p^ + 'x'; WriteLn(s, PString(@s)^);
  a[1] := 'second'; p := @a[0]; Inc(p); WriteLn(p^); New(p); p^ := 'heap'; WriteLn(p^ + s); Dispose(p); pa := @s; WriteLn(pa^);
  o := TPub.Create; o.S := 'v'; SetEnumProp(o, 'C', 'cGreen'); pi := GetPropInfo(o, 'S'); WriteLn(pi^.Name, GetStrProp(o, 'S'), GetEnumProp(o, 'C'), GetEnumName(TypeInfo(TCol), 0));
  n := GetPropList(PTypeInfo(o.ClassInfo), pl); for i := 0 to n - 1 do Write(pl^[i]^.Name, ' ', pl^[i]^.PropType^.Name, ';'); WriteLn; FreeMem(pl); o.Free;
end.
