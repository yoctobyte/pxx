{ SPDX-License-Identifier: Zlib }
unit errors;
{ FPC's unit of that name: the text of an errno. }
interface

function StrError(err: LongInt): string;
procedure PError(const s: string; Errno: LongInt);

implementation

uses SysUtils;

function StrError(err: LongInt): string;
begin
  StrError := SysErrorMessage(err);
end;

procedure PError(const s: string; Errno: LongInt);
begin
  WriteLn(StdErr, s, ': ', StrError(Errno));
end;

end.
