{ SPDX-License-Identifier: 0BSD }
unit mimic__pxxctx;
{$MODE PXX}
{ Two objects per thread: the current context of lib/rtl/mimic_decimal.py and
  that of mimic_contextvars.py. The thread holds a reference to each. }

interface

uses pylib;

function px_ctx_get: Variant;          { None before the first px_ctx_set }
procedure px_ctx_set(const v: Variant);
function px_cvars_get: Variant;
procedure px_cvars_set(const v: Variant);

implementation

{ where the target has thread variables }
{$if defined(CPUX86_64) or defined(CPUI386) or defined(CPUAARCH64) or defined(CPUARM)}
threadvar
{$else}
var
{$endif}
  Current, CVars: Pointer;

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

function px_cvars_get: Variant;
begin
  if CVars = nil then Result := pynone
  else Result := TObject(CVars);
end;

procedure px_cvars_set(const v: Variant);
var old, p: Pointer;
begin
  p := pyvarobj(v);
  PXXObjRetain(p);
  old := CVars;
  CVars := p;
  if old <> nil then PXXObjRelease(old);
end;

end.
