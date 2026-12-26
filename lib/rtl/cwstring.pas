{ SPDX-License-Identifier: Zlib }
unit cwstring;
{ fpc's unit that installs the C library as the converter of wide strings. pxx
  converts between UTF-8 and UTF-16 by itself, so a program that names it in
  its uses clause needs nothing from it. }

interface

procedure SetCWidestringManager;

implementation

procedure SetCWidestringManager;
begin
end;

end.
