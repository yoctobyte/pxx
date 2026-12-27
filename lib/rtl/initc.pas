{ SPDX-License-Identifier: Zlib }
unit initc;
{ FPC's unit of that name: the program links the C library, and its errno. }
interface

uses ctypes;

function fpgetCerrno: cint;
procedure fpsetCerrno(err: cint);

property cerrno: cint read fpgetCerrno write fpsetCerrno;

const
  clib = 'c';

implementation

function geterrnolocation: pcint; cdecl; external clib name '__errno_location';

function fpgetCerrno: cint;
begin
  fpgetCerrno := geterrnolocation^;
end;

procedure fpsetCerrno(err: cint);
begin
  geterrnolocation^ := err;
end;

end.
