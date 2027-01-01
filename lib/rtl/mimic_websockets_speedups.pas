{ SPDX-License-Identifier: Zlib }
unit mimic_websockets_speedups;
{$MODE PXX}   { our dialect; the FPC-parity strict-* flags do not judge this file }
{ `websockets.speedups`, the C extension of the websockets library, which its
  frames.py takes when it is there: `from .speedups import apply_mask`. Its
  stand-in in Python makes one integer of a whole message, and an integer is
  decimal here: a message of 64 KB took a second and a half. }

interface

uses pylib;

{ data xor mask over and over; mask has four bytes }
function apply_mask(const data, mask: Variant): TPyBytes;

implementation

function MaskBytes(const v: Variant): TPyBytes;
begin
  if (pyvartag(v) <> 7) or (pyvarobj(v) = nil) then
    raise TypeError.Create('expected a bytes-like object, ' + pytype_name_v(v) + ' found');
  Result := bytes(v);
end;

function apply_mask(const data, mask: Variant): TPyBytes;
var d, m: TPyBytes; i, n: Integer; w: LongWord; p, q: NativeInt;
begin
  m := MaskBytes(mask);
  if m.FLen <> 4 then raise ValueError.Create('mask must contain 4 bytes');
  d := MaskBytes(data);
  n := d.FLen;
  Result := TPyBytes.Create(n);
  if n = 0 then Exit;
  Move(PByte(m.FData)^, w, 4);
  p := NativeInt(d.FData);
  q := NativeInt(Result.FData);
  for i := 0 to n div 4 - 1 do PLongWord(q + i * 4)^ := PLongWord(p + i * 4)^ xor w;
  for i := n div 4 * 4 to n - 1 do PByte(q + i)^ := PByte(p + i)^ xor PByte(NativeInt(m.FData) + i and 3)^;
end;

end.
