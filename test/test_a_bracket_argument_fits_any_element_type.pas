{ `[1, 2]` picks the open array overload of any element type it converts to. }
{$mode objfpc}{$H+}
uses Variants;
procedure A(x: Byte); overload; begin WriteLn('b', x); end;
procedure A(const x: array of Byte); overload; begin WriteLn('ab', Length(x), x[High(x)]); end;
procedure D(x: Double); overload; begin WriteLn('d'); end;
procedure D(const x: array of Double); overload; begin WriteLn('ad', x[0]:0:1, x[1]:0:1); end;
procedure S(x: Single); overload; begin WriteLn('s'); end;
procedure S(const x: array of Single); overload; begin WriteLn('as', x[0]:0:1, x[1]:0:1); end;
procedure Q(x: Int64); overload; begin WriteLn('q'); end;
procedure Q(const x: array of Int64); overload; begin WriteLn('aq', x[0], x[1]); end;
procedure V(x: Integer); overload; begin WriteLn('i'); end;
procedure V(const x: array of Variant); overload; begin WriteLn('av', Length(x), Integer(x[1])); end;
procedure W(const x: string); overload; begin WriteLn('w'); end;
procedure W(const x: array of ShortString); overload; begin WriteLn('aw', x[0], x[1]); end;
begin
  A(3); A([1, 200]); D(1); D([1, 2]); D([1.5, 2]); S([1, 2.5]); Q([1, 2]); Q(5); V([4, 5]); W('x'); W(['ab', 'c']);
end.
