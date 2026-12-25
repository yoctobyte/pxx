{ SPDX-License-Identifier: 0BSD }
unit mimic__pxxcodec;
{$MODE PXX}
{ How codecs hands its registered error handlers to str.encode() and
  bytes.decode(): both ask these two when they do not know errors=. }

interface

uses pylib;

procedure set_hooks(const enc, dec: Variant);

implementation

{$if declared(PyCodecEncHook)}
function CallHook(const f, a, b, c: Variant): Variant;
var r: Variant;
begin
  r := pybound_callv3(f, a, b, c);
  Result := r;
end;
{$endif}

procedure set_hooks(const enc, dec: Variant);
begin
{$if declared(PyCodecEncHook)}
  PyCodecCall := @CallHook;
  PyCodecEncHook := enc;
  PyCodecDecHook := dec;
{$endif}
end;

end.
