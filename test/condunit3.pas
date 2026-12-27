unit condunit3;
{$mode objfpc}
interface
uses condunit4;
function D: string;
implementation
{$if LIM > 5}const R = 'big';{$else}const R = 'small';{$endif}
{$if declared(MainOnly)}const Q = 'main';{$else}const Q = 'none';{$endif}
{$if SizeOf(TW) = 1}const Z = 'one';{$else}const Z = 'other';{$endif}
function D: string; begin D := R + Q + Z; end;
end.
