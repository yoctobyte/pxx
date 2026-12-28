{ SPDX-License-Identifier: Zlib }
unit lineinfo;
{ FPC's `uses lineinfo` adds line numbers to its back traces. pxx prints none;
  the unit is here so that a program that names it compiles.
  feature-p-heaptrc-cmem-and-lineinfo-units }
{$mode objfpc}{$H+}
interface

function GetLineInfo(Addr: PtrUInt; var Func, Source: ShortString; var Line: LongInt): Boolean;

implementation

function GetLineInfo(Addr: PtrUInt; var Func, Source: ShortString; var Line: LongInt): Boolean;
begin
  Func := '';
  Source := '';
  Line := 0;
  Result := False;
end;

end.
