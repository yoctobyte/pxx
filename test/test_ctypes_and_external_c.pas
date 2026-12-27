{ sizes, signs, pointers; external of the library c }
{$mode objfpc}{$H+}
uses ctypes;
function strlen(s: PChar): csize_t; cdecl; external 'c' name 'strlen';
function labs(x: clong): clong; cdecl; external 'c' name 'labs';
var p: pcint; i: cint;
begin
WriteLn('cint8 ', SizeOf(cint8), SizeOf(pcint8^), Low(cint8) < 0);
WriteLn('cchar ', SizeOf(cchar), SizeOf(pcchar^), Low(cchar) < 0);
WriteLn('cschar ', SizeOf(cschar), SizeOf(pcschar^), Low(cschar) < 0);
WriteLn('cuint8 ', SizeOf(cuint8), SizeOf(pcuint8^), Low(cuint8) < 0);
WriteLn('cuchar ', SizeOf(cuchar), SizeOf(pcuchar^), Low(cuchar) < 0);
WriteLn('cint16 ', SizeOf(cint16), SizeOf(pcint16^), Low(cint16) < 0);
WriteLn('cshort ', SizeOf(cshort), SizeOf(pcshort^), Low(cshort) < 0);
WriteLn('csshort ', SizeOf(csshort), SizeOf(pcsshort^), Low(csshort) < 0);
WriteLn('cuint16 ', SizeOf(cuint16), SizeOf(pcuint16^), Low(cuint16) < 0);
WriteLn('cushort ', SizeOf(cushort), SizeOf(pcushort^), Low(cushort) < 0);
WriteLn('cint32 ', SizeOf(cint32), SizeOf(pcint32^), Low(cint32) < 0);
WriteLn('cint ', SizeOf(cint), SizeOf(pcint^), Low(cint) < 0);
WriteLn('csint ', SizeOf(csint), SizeOf(pcsint^), Low(csint) < 0);
WriteLn('csigned ', SizeOf(csigned), SizeOf(pcsigned^), Low(csigned) < 0);
WriteLn('cuint32 ', SizeOf(cuint32), SizeOf(pcuint32^), Low(cuint32) < 0);
WriteLn('cuint ', SizeOf(cuint), SizeOf(pcuint^), Low(cuint) < 0);
WriteLn('cunsigned ', SizeOf(cunsigned), SizeOf(pcunsigned^), Low(cunsigned) < 0);
WriteLn('cint64 ', SizeOf(cint64), SizeOf(pcint64^), Low(cint64) < 0);
WriteLn('clonglong ', SizeOf(clonglong), SizeOf(pclonglong^), Low(clonglong) < 0);
WriteLn('cslonglong ', SizeOf(cslonglong), SizeOf(pcslonglong^), Low(cslonglong) < 0);
WriteLn('cuint64 ', SizeOf(cuint64), SizeOf(pcuint64^), Low(cuint64) < 0);
WriteLn('culonglong ', SizeOf(culonglong), SizeOf(pculonglong^), Low(culonglong) < 0);
WriteLn('clong ', SizeOf(clong), SizeOf(pclong^), Low(clong) < 0);
WriteLn('cslong ', SizeOf(cslong), SizeOf(pcslong^), Low(cslong) < 0);
WriteLn('culong ', SizeOf(culong), SizeOf(pculong^), Low(culong) < 0);
WriteLn('csize_t ', SizeOf(csize_t), SizeOf(pcsize_t^), Low(csize_t) < 0);
WriteLn(SizeOf(cfloat), SizeOf(cdouble), SizeOf(cbool)); i := 7; p := @i; p^ := p^ + 1; WriteLn(i, ' ', strlen('hello'), ' ', labs(-5));
end.
