{ SPDX-License-Identifier: 0BSD }
unit mimic__pxxsysc;
{$MODE PXX}
{ The system calls under lib/rtl/mimic__pxxosx.py: one routine, and the numbers
  each processor has for them. }

interface

uses platform, pylib;

{ Call k with these arguments. An int is itself, a str its zero-terminated text,
  bytes or a bytearray where its bytes are, a list of those an iovec array. A
  call that fails raises the OSError of its errno, with path in its text. }
function sc_call(k: Integer; args: TPyList; const path: AnsiString): Int64;
{ the integer of n bytes at a place in b }
function sc_word(b: TPyBytes; at, n: Integer): Int64;
{ how wide a C long is here, in bytes }
function sc_long: Integer;

implementation

const
  SC_LAST = 53;
  { one line of ten; the order is that of the constants in mimic__pxxosx.py }
{$ifdef CPUX86_64}
  NR: array[0..SC_LAST] of Integer = (
    61, 247, 293, 105, 106, 113, 114, 117, 119, 118,
    120, 116, 188, 191, 194, 197, 189, 192, 195, 198,
    190, 193, 196, 199, 81, 161, 259, 19, 20, 295,
    296, 327, 328, 221, 285, 326, 275, 290, 319, 146,
    147, 145, 144, 143, 142, 203, 148, 434, 308, 272,
    283, 286, 287, 16);
{$else}{$ifdef CPU_I386}
  NR: array[0..SC_LAST] of Integer = (
    114, 284, 331, 213, 214, 203, 204, 208, 210, 209,
    211, 206, 226, 229, 232, 235, 227, 230, 233, 236,
    228, 231, 234, 237, 133, 61, 297, 145, 146, 333,
    334, 378, 379, 272, 324, 377, 313, 328, 356, 159,
    160, 157, 156, 155, 154, 241, 423, 434, 346, 310,
    322, 411, 410, 54);
{$else}{$ifdef CPU_ARM32}
  NR: array[0..SC_LAST] of Integer = (
    114, 280, 359, 213, 214, 203, 204, 208, 210, 209,
    211, 206, 226, 229, 232, 235, 227, 230, 233, 236,
    228, 231, 234, 237, 133, 61, 324, 145, 146, 361,
    362, 392, 393, 270, 352, 391, 340, 356, 385, 159,
    160, 157, 156, 155, 154, 241, 423, 434, 375, 337,
    350, 411, 410, 54);
{$else}   { the asm-generic table: aarch64, riscv32 }
  NR: array[0..SC_LAST] of Integer = (
    260, 95, 59, 146, 144, 145, 143, 147, 149, 148,
    150, 159, 5, 8, 11, 14, 6, 9, 12, 15,
    7, 10, 13, 16, 50, 51, 33, 65, 66, 69,
    70, 286, 287, 223, 47, 285, 76, 19, 279, 125,
    126, 120, 119, 121, 118, 122, {$ifdef CPU64}127{$else}423{$endif}, 434, 268, 97,
    85, {$ifdef CPU64}86, 87{$else}411, 410{$endif}, 29);
{$endif}{$endif}{$endif}

function sc_long: Integer;
begin
  Result := SizeOf(NativeInt);
end;

function sc_word(b: TPyBytes; at, n: Integer): Int64;
begin
  Result := 0;
  if (at < 0) or (at + n > b.FLen) then Exit;
  if n = 4 then Result := PInteger(NativeInt(b.FData) + at)^
  else Result := PInt64(NativeInt(b.FData) + at)^;
end;

function sc_call(k: Integer; args: TPyList; const path: AnsiString): Int64;
var a: array[0..5] of Int64; s: array[0..5] of AnsiString;
    vec: array of NativeInt; i, j, n: Integer; v, w: Variant; r: Int64; o: TObject; l: TPyList; b: TPyBytes;
begin
  if (k < 0) or (k > SC_LAST) or (args.count > 6) then pyos_raise_oserror(-38);
  for i := 0 to 5 do a[i] := 0;
  n := 0;
  for i := 0 to args.count - 1 do
  begin
    v := args.at(i);
    if pyvartag(v) = 7 then
    begin
      o := TObject(pyvarobj(v));
      if o is TPyBytes then
      begin
        b := TPyBytes(o);
        a[i] := NativeInt(b.FData);
      end
      else
      begin
        l := TPyList(o);
        SetLength(vec, l.count * 2 + 1);
        for j := 0 to l.count - 1 do
        begin
          w := l.at(j);
          b := TPyBytes(TObject(pyvarobj(w)));
          vec[2 * j] := NativeInt(b.FData);
          vec[2 * j + 1] := b.FLen;
        end;
        a[i] := NativeInt(@vec[0]);
      end;
    end
    else if (pyvartag(v) = 5) or (pyvartag(v) = 6) then
    begin
      s[i] := v;
      a[i] := NativeInt(PChar(s[i]));
    end
    else
      a[i] := pyvar_as_int(v);
  end;
  repeat
    r := PalRawSyscall(NR[k], a[0], a[1], a[2], a[3], a[4], a[5]);
{$ifndef CPU64}
    r := Integer(r);
{$endif}
    if r = -4 then PalDrainPending;
  until r <> -4;
  if r < 0 then
    if path = '' then pyos_raise_oserror(r) else pyos_raise_ioerror(r, path, '');
  Result := r;
end;

end.
