{ SPDX-License-Identifier: 0BSD }
unit mimic__pxxpickle;
{$MODE PXX}
{ What lib/rtl/mimic_pickle.py needs from the runtime. }

interface

uses pylib;

{ the program's class of that name, None if it has none }
function pk_class(const name: AnsiString): Variant;
{ an instance, without __init__ }
function pk_new(const cls: Variant): Variant;
{ has the class of the object a method of that name }
function pk_defines(const v: Variant; const name: AnsiString): Boolean;
{ o.__dict__[name] = value }
procedure pk_store(const v: Variant; const name: AnsiString; const val: Variant);

implementation

type
  TPkEntry = record      { two slots of 8 bytes on every target }
    Name: PRttiStr;
    {$if sizeof(Pointer) = 4} NameHigh: LongInt; {$endif}
    Rtti: Pointer;
    {$if sizeof(Pointer) = 4} RttiHigh: LongInt; {$endif}
  end;
  PPkEntry = ^TPkEntry;

function pk_class(const name: AnsiString): Variant;
var reg: Pointer; e: PPkEntry; i: Integer; r: Variant;
begin
  r := pynone;
  reg := __rttireg();
  if reg <> nil then
    { the program's own classes come after those of the modules it imports }
    for i := Integer(PInt64(reg)^) - 1 downto 0 do
    begin
      e := PPkEntry(NativeInt(reg) + 8 + i * 16);
      if e^.Name^ = name then
      begin
        PPyVarRec(@r)^.VType := 11;
        PPyVarRec(@r)^.Payload := Int64(NativeInt(e^.Rtti));
        Break;
      end;
    end;
  Result := r;
end;

function pk_new(const cls: Variant): Variant;
var c: PClassRTTI; n: Pointer;
begin
  c := PClassRTTI(Pointer(NativeInt(PPyVarRec(@cls)^.Payload)));
  n := PXXObjAlloc(c^.InstanceSize);
  FillChar(n^, c^.InstanceSize, 0);
  PPointer(n)^ := c^.VMTPtr;
  { a class over dict or list has its container's own fields to set up }
  if TObject(n) is TPyDict then TPyDict(n).Create
  else if TObject(n) is TPyList then TPyList(n).Create;
  Result := TObject(n);
  PXXObjRelease(n);     { the Variant holds the one reference now }
end;

function pk_defines(const v: Variant; const name: AnsiString): Boolean;
begin
  Result := (pyvartag(v) = 7) and (pyvarobj(v) <> nil) and
            (PyFindDunder(GetInstanceRTTI(pyvarobj(v)), name) <> nil);
end;

procedure pk_store(const v: Variant; const name: AnsiString; const val: Variant);
begin
  pydynattr_set_raw(pyvarobj(v), name, val);
end;

end.
