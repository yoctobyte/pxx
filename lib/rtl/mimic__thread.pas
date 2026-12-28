{ SPDX-License-Identifier: 0BSD }
{ CPython's `_thread`, the part that library modules ask for: get_ident. Without
  --threadsafe there is one thread, and the threads unit does not compile. }
unit mimic__thread;

interface

function get_ident: Int64;

implementation

{$ifdef PXX_THREADSAFE}
uses palthread;
{$endif}

function get_ident: Int64;
begin
  {$ifdef PXX_THREADSAFE}
  Result := PalThreadSelf;
  {$else}
  Result := 1;
  {$endif}
end;

end.
