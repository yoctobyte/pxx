{$mode objfpc}{$H+}
uses {$ifndef PXX}cwstring,{$endif} SysUtils;
var w: WideString; pw: PWideString; pu: PUnicodeString; d: TDateTime; pd: PDateTime; dd: TDate; tt: TTime; h: THandle; hr: HResult; s: AnsiString; ps: PString; p8: PUTF8String; v: ValSInt; t: TThreadID; p: Pointer;
begin
  w := 'wide'; pw := @w; WriteLn(Length(pw^), pw^); WriteLn(pw^[2]); p := @w; WriteLn(Length(PWideString(p)^), PWideString(p)^); pw^ := 'other'; WriteLn(w); PWideString(p)^ := 'third'; WriteLn(w, Length(w));
  d := EncodeDate(2024, 3, 5); pd := @d; WriteLn(FormatDateTime('yyyy-mm-dd', pd^)); dd := d; tt := EncodeTime(4, 5, 6, 0); WriteLn(FormatDateTime('yyyy-mm-dd', dd), ' ', FormatDateTime('hh:nn:ss', tt));
  h := -1; hr := HResult($80004005); WriteLn(h, ' ', hr, ' ', THandle(5), ' ', High(THandle)); s := 'abc'; ps := @s; WriteLn(ps^, ps^[1]); p8 := @s; WriteLn(Length(p8^)); PString(p) := nil; v := Low(ValSInt); WriteLn(v); t := High(TThreadID); WriteLn(t);
  pd := @dd; pd^ := pd^ + 1; WriteLn(FormatDateTime('dd', dd)); WriteLn(SizeOf(pd^), SizeOf(h), SizeOf(t));
end.
