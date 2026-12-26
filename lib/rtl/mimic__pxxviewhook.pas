{ SPDX-License-Identifier: 0BSD
  How memoryview() and .cast() of the runtime reach mimic__pxxview.py. }
unit mimic__pxxviewhook;

interface

uses pylib;

{ make(value, format): the view, or None when the value has no buffer }
procedure vw_hook(const make: Variant);

implementation

var VwMake: Variant;

function VwCall(const v: Variant; const fmt: AnsiString): Variant;
var f: Variant;
begin
  f := fmt;
  Result := pybound_callv2(VwMake, v, f);
end;

procedure vw_hook(const make: Variant);
begin
  VwMake := make;
  PyViewMaker := @VwCall;
end;

end.
