{ Finalize released no interface held in a record, did nothing for an interface
  variable or n of them, and emptied only the first element of an array of two
  or more dimensions.
  bug-p-finalize-of-interfaces-and-of-arrays-of-two-dimensions }
{$mode objfpc}{$H+}
type
  TI = class(TInterfacedObject) n: Integer; constructor Create(k: Integer); destructor Destroy; override; end;
  TR = array[0..1] of IInterface; TC = record i: IInterface; s: AnsiString; end; TRC = array[0..1] of TC;
  TD = array of IInterface; TS = array of AnsiString; TSD = array[0..1] of TS; TSR = array[0..1] of AnsiString;
constructor TI.Create(k: Integer); begin inherited Create; n := k; end;
destructor TI.Destroy; begin write('d', n, ' '); inherited; end;
{ flat, assign nil }
procedure p1; var a: array[0..2] of IInterface; i: Integer; begin for i := 0 to 2 do a[i] := TI.Create(i); a[0] := nil; write('end '); end;
{ flat, Finalize count }
procedure p2; var a: array[0..2] of IInterface; i: Integer; begin for i := 0 to 2 do a[i] := TI.Create(i); Finalize(a[0], 2); write('end '); end;
{ flat, Finalize one }
procedure p3; var a: array[0..2] of IInterface; i: Integer; begin for i := 0 to 2 do a[i] := TI.Create(i); Finalize(a[1]); write('end '); end;
{ flat, Finalize whole }
procedure p4; var a: array[0..2] of IInterface; i: Integer; begin for i := 0 to 2 do a[i] := TI.Create(i); Finalize(a); write('end '); end;
{ one variable }
procedure p5; var a: array[0..2] of IInterface; b: IInterface; i: Integer; begin for i := 0 to 2 do a[i] := TI.Create(i); b := TI.Create(7); Finalize(b); write('end '); end;
{ rows, Finalize count }
procedure p6; var a: array[0..2] of TR; i: Integer; begin for i := 0 to 2 do a[i][1] := TI.Create(i); Finalize(a[0], 2); write('end '); end;
{ rows, Finalize one row }
procedure p7; var a: array[0..2] of TR; i: Integer; begin for i := 0 to 2 do a[i][1] := TI.Create(i); Finalize(a[1]); write('end '); end;
{ rows, Finalize whole array }
procedure p8; var a: array[0..2] of TR; i: Integer; begin for i := 0 to 2 do a[i][1] := TI.Create(i); Finalize(a); write('end '); end;
{ rows, no Finalize }
procedure p9; var a: array[0..2] of TR; i: Integer; begin for i := 0 to 2 do a[i][1] := TI.Create(i); write('end '); end;
{ rows of records, count }
procedure p10; var a: array[0..2] of TRC; i: Integer; begin for i := 0 to 2 do a[i][1].i := TI.Create(i); Finalize(a[0], 2); write('end '); end;
{ rows of records, whole }
procedure p11; var a: array[0..2] of TRC; i: Integer; begin for i := 0 to 2 do a[i][1].i := TI.Create(i); Finalize(a); write('end '); end;
{ records, count }
procedure p12; var a: array[0..2] of TC; i: Integer; begin for i := 0 to 2 do a[i].i := TI.Create(i); Finalize(a[0], 2); write('end '); end;
{ records, whole }
procedure p13; var a: array[0..2] of TC; i: Integer; begin for i := 0 to 2 do a[i].i := TI.Create(i); Finalize(a); write('end '); end;
{ record, one }
procedure p14; var a: array[0..2] of TC; i: Integer; begin for i := 0 to 2 do a[i].i := TI.Create(i); Finalize(a[2]); write('end '); end;
{ dynamic, count }
procedure p15; var a: array of IInterface; i: Integer; begin for i := 0 to 2 do begin if i = 0 then SetLength(a, 3); a[i] := TI.Create(i); end; Finalize(a[0], 2); write('end '); end;
{ dynamic, whole }
procedure p16; var a: array of IInterface; i: Integer; begin for i := 0 to 2 do begin if i = 0 then SetLength(a, 3); a[i] := TI.Create(i); end; Finalize(a); write('end '); end;
{ dynamic records, count }
procedure p17; var a: array of TC; i: Integer; begin for i := 0 to 2 do begin if i = 0 then SetLength(a, 3); a[i].i := TI.Create(i); end; Finalize(a[1], 2); write('end '); end;
{ pointer, count }
procedure p18; var a: ^IInterface; i: Integer; begin for i := 0 to 2 do begin if i = 0 then begin GetMem(a, 3 * SizeOf(Pointer)); FillChar(a^, 3 * SizeOf(Pointer), 0); end; a[i] := TI.Create(i); end; Finalize(a^, 3); FreeMem(a); write('end '); end;
{ pointer to records }
procedure p19; var a: ^TC; i: Integer; begin for i := 0 to 2 do begin if i = 0 then begin GetMem(a, 3 * SizeOf(TC)); FillChar(a^, 3 * SizeOf(TC), 0); end; a[i].i := TI.Create(i); end; Finalize(a^, 3); FreeMem(a); write('end '); end;
{ two then reuse }
procedure p20; var a: array[0..2] of IInterface; i: Integer; begin for i := 0 to 2 do a[i] := TI.Create(i); Finalize(a[0], 2); Initialize(a[0], 2); a[0] := TI.Create(8); write('end '); end;
procedure Rows;
var a: array[0..2] of TSD; r: array[0..2] of TSR; f: record m: array[0..1, 0..1] of AnsiString; end;
    c: array[0..1] of TRC; i, j: Integer;
begin
  for i := 0 to 2 do begin SetLength(a[i][1], 2); a[i][1][0] := 'x' + Chr(65 + i); r[i][0] := 'r' + Chr(48 + i); r[i][1] := 'q' + Chr(48 + i); end;
  Finalize(a); for i := 0 to 2 do write(Length(a[i][1])); writeln;
  Finalize(r); for i := 0 to 2 do write('[', r[i][0], r[i][1], ']'); writeln;
  for i := 0 to 1 do for j := 0 to 1 do begin f.m[i, j] := 'm' + Chr(48 + i) + Chr(48 + j); c[i][j].s := 's' + Chr(48 + i * 2 + j); end;
  Finalize(f.m); for i := 0 to 1 do for j := 0 to 1 do write('[', f.m[i, j], ']'); writeln;
  Finalize(c); for i := 0 to 1 do for j := 0 to 1 do write('[', c[i][j].s, ']'); writeln;
end;
begin
  p1; writeln;
  p2; writeln;
  p3; writeln;
  p4; writeln;
  p5; writeln;
  p6; writeln;
  p7; writeln;
  p8; writeln;
  p9; writeln;
  p10; writeln;
  p11; writeln;
  p12; writeln;
  p13; writeln;
  p14; writeln;
  p15; writeln;
  p16; writeln;
  p17; writeln;
  p18; writeln;
  p19; writeln;
  p20; writeln;
  Rows;
end.
