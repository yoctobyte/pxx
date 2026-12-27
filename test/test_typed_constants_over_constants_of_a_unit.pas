{ strings and numbers }
uses untypedconstunit;
const AllFiles: string[3] = '*.*'; Lim: Byte = 9;
procedure P; const AllFiles: string[1] = '#'; Lim: array[0..1] of Byte = (3, 4);
begin WriteLn(Succ(Byte(AllFiles[0])), AllFiles[1], Lim[1]); Lim[1] := 5; WriteLn(Lim[1]); end;
procedure Q; var AllFiles: string[5]; Lim: Integer; begin AllFiles := 'abc'; Lim := 2; WriteLn(AllFiles, Length(AllFiles), Lim, untypedconstunit.Lim, untypedconstunit.AllFiles); end;
begin WriteLn(Succ(Byte(AllFiles[0])), AllFiles, Lim); P; Q; Inc(Lim); WriteLn(Lim); end.
