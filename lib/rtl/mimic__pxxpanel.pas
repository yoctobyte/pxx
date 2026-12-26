{ SPDX-License-Identifier: 0BSD }
unit mimic__pxxpanel;
{$MODE PXX}
{ The system's panel library for lib/rtl/mimic_curses_panel.py. Handles are
  numbers. }

interface

uses pylib;

function new_panel(a: NativeInt): NativeInt; cdecl; external 'libpanelw.so.6';
function del_panel(a: NativeInt): Integer; cdecl; external 'libpanelw.so.6';
function hide_panel(a: NativeInt): Integer; cdecl; external 'libpanelw.so.6';
function show_panel(a: NativeInt): Integer; cdecl; external 'libpanelw.so.6';
function top_panel(a: NativeInt): Integer; cdecl; external 'libpanelw.so.6';
function bottom_panel(a: NativeInt): Integer; cdecl; external 'libpanelw.so.6';
function panel_hidden(a: NativeInt): Integer; cdecl; external 'libpanelw.so.6';
function move_panel(a: NativeInt; b: Integer; c: Integer): Integer; cdecl; external 'libpanelw.so.6';
function replace_panel(a: NativeInt; b: NativeInt): Integer; cdecl; external 'libpanelw.so.6';
function panel_above(a: NativeInt): NativeInt; cdecl; external 'libpanelw.so.6';
function panel_below(a: NativeInt): NativeInt; cdecl; external 'libpanelw.so.6';
function panel_window(a: NativeInt): NativeInt; cdecl; external 'libpanelw.so.6';
procedure update_panels; cdecl; external 'libpanelw.so.6';

implementation

end.
