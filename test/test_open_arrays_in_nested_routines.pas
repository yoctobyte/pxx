{ High, Length, for-in }
{$mode objfpc}
procedure O(d: array of Integer);
  procedure Pl(x: Integer); begin WriteLn('plain ', x, ' ', High(d), ' ', Length(d), ' ', d[1]); end;
begin Pl(1); end;
procedure O2(d: array of Integer; const e: array of string);
  procedure Pr(x: Integer); overload; var i: Integer; begin WriteLn('ov ', x, ' ', High(d), ' ', Length(e), ' ', d[1]); for i in d do Write(i, ' '); WriteLn(e[High(e)]); end;
  procedure Pr(x: string); overload; begin WriteLn(x); end;
begin Pr(2); Pr('a'); end;
procedure Q(var a: array of Integer);
  procedure In1; procedure In2; begin a[High(a)] := 77; end; begin In2; WriteLn(High(a)); end;
begin In1; end;
var z: array[0..3] of Integer;
begin O([1, 2, 3]); O2([4, 5], ['p', 'q', 'r']); Q(z); WriteLn(z[3]); end.
