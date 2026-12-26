{ SPDX-License-Identifier: 0BSD }
unit mimic__pxxheap;
{$MODE PXX}
{ The heap's own counters, for tracemalloc. }

interface

function heap_now: Int64;
function heap_peak: Int64;

implementation

function heap_now: Int64;
var h: TFPCHeapStatus;
begin
  h := GetFPCHeapStatus;
  Result := Int64(h.CurrHeapUsed);
end;

function heap_peak: Int64;
var h: TFPCHeapStatus;
begin
  h := GetFPCHeapStatus;
  Result := Int64(h.MaxHeapUsed);
end;

end.
