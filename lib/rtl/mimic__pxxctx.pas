{ SPDX-License-Identifier: 0BSD }
unit mimic__pxxctx;
{$MODE PXX}
{ One object per thread, for lib/rtl/mimic_decimal.py's current context. The
  thread holds a reference to it. }

interface

uses pylib;

function px_ctx_get: Variant;          { None before the first px_ctx_set }
procedure px_ctx_set(const v: Variant);

implementation

{ where the target has thread variables }
{$if defined(CPUX86_64) or defined(CPUI386) or defined(CPUAARCH64) or defined(CPUARM)}
threadvar
{$else}
var
{$endif}
  Current: Pointer;

function px_ctx_get: Variant;
begin
  if Current = nil then Result := pynone
  else Result := TObject(Current);
end;

procedure px_ctx_set(const v: Variant);
var old, p: Pointer;
begin
  p := pyvarobj(v);
  PXXObjRetain(p);
  old := Current;
  Current := p;
  if old <> nil then PXXObjRelease(old);
end;

end.
