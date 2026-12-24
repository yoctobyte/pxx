program ObjOverlayAndCleanupFrame;
{ An i386 object: the storage under an overlay nobody names must stay, and a
  routine with a temporary string opens its exception frame before anything
  else, so it needs its PC anchor by then. }
{$mode objfpc}{$H+}
type
  TM = array[1..12] of AnsiString;
  TR = record a, b: Byte; s: AnsiString; m, n: TM; w: Word; end;
  E = class n: Integer; end;
var
  r: TR;
  xa: Byte absolute r.a; xs: AnsiString absolute r.s;
  xm: TM absolute r.m; xr: TR absolute r;
  aft1: Boolean = True; aft2: Integer; aft3: AnsiString; aft4: TM;
  g: AnsiString = 'pascal';
function K(a: Integer): AnsiString;
begin if a > 2 then Result := 'long' + g else Result := 's'; end;
function obj_len(a: Integer): Integer; cdecl;
begin Result := Length(K(a)); end;
function obj_overlap: Integer; cdecl;
begin
  FillChar(r, SizeOf(r), 0);
  Result := 0;
  if PtrUInt(@aft1) - PtrUInt(@r) < SizeOf(r) then Result := Result + 1;
  if PtrUInt(@aft2) - PtrUInt(@r) < SizeOf(r) then Result := Result + 2;
  if PtrUInt(@aft3) - PtrUInt(@r) < SizeOf(r) then Result := Result + 4;
  if PtrUInt(@aft4) - PtrUInt(@r) < SizeOf(r) then Result := Result + 8;
  aft2 := 7; aft3 := 'x'; aft4[1] := 'y';
  if (r.w <> 0) or (Pointer(r.m[1]) <> nil) then Result := Result + 16;
end;
procedure Z; begin raise E.Create; end;
begin
  if g = 'x' then try Z; except end;
end.
