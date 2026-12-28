{ SPDX-License-Identifier: Zlib }
unit heaptrc;
{ FPC's heap checker by name, so that a program that names it compiles. It
  reports nothing: pxx has its own checks (-dPXX_HEAP_DEBUG).
  feature-p-heaptrc-cmem-and-lineinfo-units }
{$mode objfpc}{$H+}
interface

type
  TFillExtraInfoProc = procedure(p: Pointer);
  TDisplayExtraInfoProc = procedure(var f: Text; p: Pointer);

const
  TraceSize = 8;

var
  UseHeapTrace: Boolean = False;
  HaltOnError: Boolean = True;
  HaltOnNotReleased: Boolean = False;
  KeepReleased: Boolean = False;
  Add_Tail: Boolean = True;
  UseCRC: Boolean = True;
  PrintFaultyBlock: Boolean = False;
  PrintLeakedBlock: Boolean = False;
  GlobalSkipIfNoLeaks: Boolean = False;

procedure DumpHeap;
procedure DumpHeap(SkipIfNoLeaks: Boolean);
procedure SetHeapTraceOutput(const Name: string);
procedure CheckPointer(p: Pointer);

implementation

procedure DumpHeap;
begin
end;

procedure DumpHeap(SkipIfNoLeaks: Boolean);
begin
end;

procedure SetHeapTraceOutput(const Name: string);
begin
end;

procedure CheckPointer(p: Pointer);
begin
end;

end.
