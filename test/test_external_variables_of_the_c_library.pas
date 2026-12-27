{ by address, by reference, two names for one }
{$mode objfpc}
{ variables of the C library, by address, by reference, in a unit's interface }
{$linklib c}
type TV = array[0..1] of PChar;
var environ: PPChar; cvar; external;
    optind: LongInt; cvar; external;
    opterr: LongInt; cvar; external;
    oi: LongInt; external name 'optind';
    k: Integer;
    c_stdout: Pointer; external 'c' name 'stdout';
    tzname: TV; cvar; external;
var p: PLongInt;
function fputs(s: PChar; f: Pointer): LongInt; cdecl; external 'c';
function fflush(f: Pointer): LongInt; cdecl; external 'c';
procedure tzset; cdecl; external 'c';
procedure Twice(var x: LongInt); begin x := x * 2; end;
begin
  writeln(environ <> nil, ' ', environ^ <> nil, ' ', optind, oi, opterr);
  oi := 5; writeln(optind); Inc(optind, 2); Twice(oi); writeln(oi, ' ', optind + opterr);
  p := @optind; p^ := 9; k := oi; writeln(k, ' ', SizeOf(oi), SizeOf(tzname));
  tzset; writeln(tzname[0] <> nil, tzname[1] <> nil);
  for k := 1 to 3 do optind := optind + k; k := oi; writeln(k);
  flush(output); fputs('hi'#10, c_stdout); fflush(nil);
end.
