{ A record/object/class FIELD whose type is a fixed array of dynamic arrays --
  named (`TParts = array[1..3] of TArr`) or inline (`array[1..3] of TArr`,
  `array[1..3] of array of LongInt`). Each slot is a handle: SizeOf, Length,
  SetLength (also through implicit Self in a method, FPC cmsgs.pas:132),
  element access, assignment, and a record copy that shares and then
  reallocates one slot. Output is fpc 3.2.2's.
  bug-p-a-record-field-of-a-named-fixed-array-of-dynamic-arrays-loses-its-element-depth }
program fixed_array_of_dynamic_arrays_as_a_field;
{$mode objfpc}
type
  TArr = array of longint;
  TParts = array[1..3] of TArr;
  TRec = record a: longint; parts: TParts; z: longint; end;
  TRec2 = record a: longint; parts: array[1..3] of TArr; z: longint; end;
  TRec3 = record a: longint; parts: array[1..3] of array of longint; z: longint; end;
  TObj = object
    parts: TParts;
    procedure Make(n: longint);
  end;
  TCls = class
    parts: array[1..3] of TArr;
    procedure Make(n: longint);
  end;
procedure TObj.Make(n: longint);
var i: longint;
begin
  for i := 1 to 3 do SetLength(parts[i], n + i);
end;
procedure TCls.Make(n: longint);
var i: longint;
begin
  for i := 1 to 3 do SetLength(parts[i], n * i);
  parts[2][n] := n;
end;
procedure Trip(n: longint; var total: longint);
var r, c: TRec; o: TObj; t: TArr;
begin
  SetLength(r.parts[1], n);
  SetLength(r.parts[3], n + 2);
  r.parts[3][n] := 7;
  c := r;
  SetLength(c.parts[1], n + 5);
  t := r.parts[3];
  r.parts[2] := t;
  o.Make(n);
  total := total + Length(r.parts[1]) + Length(c.parts[1]) + Length(r.parts[2])
           + c.parts[3][n] + Length(o.parts[3]);
end;
var r: TRec; r3: TRec3; o: TObj; c: TCls; i, total: longint;
begin
  { three handle slots, on any pointer width; the three spellings agree }
  writeln(SizeOf(r.parts) = 3 * SizeOf(Pointer), ' ',
          SizeOf(TRec2) = SizeOf(TRec), ' ', SizeOf(TRec3) = SizeOf(TRec));
  r.a := 11; r.z := 22;
  SetLength(r.parts[2], 9);
  r.parts[2][8] := 5;
  writeln(Length(r.parts[2]), ' ', Length(r.parts[1]), ' ', r.parts[2][8], ' ', r.a, ' ', r.z);
  SetLength(r3.parts[3], 2); r3.parts[3][1] := 42;
  writeln(Length(r3.parts[3]), ' ', r3.parts[3][1]);
  o.Make(2);
  writeln(Length(o.parts[1]), ' ', Length(o.parts[3]));
  c := TCls.Create; c.Make(7); writeln(Length(c.parts[3]), ' ', c.parts[2][7]); c.Free;
  total := 0;
  for i := 1 to 2000 do Trip(4, total);
  writeln(total);
end.
