{ SPDX-License-Identifier: 0BSD }
unit mimic__pxxcodec;
{$MODE PXX}
{ How codecs hands its registered error handlers to str.encode() and
  bytes.decode(): both ask these two when they do not know errors=. }

interface

uses pylib;

procedure set_hooks(const enc, dec: Variant);

implementation

procedure set_hooks(const enc, dec: Variant);
begin
{$if declared(PyCodecEncHook)}
  PyCodecEncHook := enc;
  PyCodecDecHook := dec;
{$endif}
end;

end.
