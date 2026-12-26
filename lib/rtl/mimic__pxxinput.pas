{ SPDX-License-Identifier: 0BSD
  readline's way into input(prompt). }
unit mimic__pxxinput;

interface

uses pylib;

{ input(prompt) asks cb, a function of the prompt that returns the line }
procedure in_hook(const cb: Variant);

implementation

var InCb: Variant;

function InCall(const prompt: AnsiString): AnsiString;
var p, r: Variant;
begin
  p := prompt;
  r := pybound_callv1(InCb, p);
  Result := pystr_of(r);
end;

procedure in_hook(const cb: Variant);
begin
  InCb := cb;
  PyInputHook := @InCall;
end;

end.
