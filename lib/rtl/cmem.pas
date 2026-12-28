{ SPDX-License-Identifier: Zlib }
unit cmem;
{ FPC's `uses cmem` puts the program's heap on libc. pxx keeps its own heap;
  the C functions are here under FPC's names.
  feature-p-heaptrc-cmem-and-lineinfo-units }
{$mode objfpc}{$H+}
interface

function Malloc(Size: PtrUInt): Pointer; cdecl; external 'c' name 'malloc';
procedure Free(p: Pointer); cdecl; external 'c' name 'free';
function ReAlloc(p: Pointer; Size: PtrUInt): Pointer; cdecl; external 'c' name 'realloc';
function CAlloc(UnitSize, UnitCount: PtrUInt): Pointer; cdecl; external 'c' name 'calloc';

implementation

end.
