{ vtVariant, vtInterface, vtWideChar, and short strings of every shape, by Format and by hand. }
{$mode objfpc}{$H+}
uses SysUtils, Variants, Classes;
type TS = string[10]; TR = record N: TS; end; PS = ^TS; IT = interface function G: Integer; end; TI = class(TInterfacedObject, IT) function G: Integer; destructor Destroy; override; end;
function TI.G: Integer; begin G := 77; end; destructor TI.Destroy; begin WriteLn('gone'); inherited; end;
function FS: TS; begin FS := 'res'; end; function FV: Variant; begin FV := 'var' + IntToStr(3); end;
procedure E(const p: array of const); var k: Integer; begin for k := 0 to High(p) do case p[k].VType of vtVariant: Write('v', VarToStr(p[k].VVariant^), ' '); vtInterface: Write('i', IT(p[k].VInterface).G, ' '); vtWideChar: Write('w', p[k].VWideChar, ' '); vtInteger: Write(p[k].VInteger, ' '); vtAnsiString: Write('s', AnsiString(p[k].VAnsiString), ' '); vtString: Write('s', p[k].VString^, ' '); else Write('?', p[k].VType, ' '); end; WriteLn; end;
procedure L; var i: IT; v: Variant; r: TR; a: array[0..1] of TS; p: PS; w: WideChar; u: UnicodeString; n: Integer; va: array of Variant;
begin i := TI.Create; r.N := 'field'; a[1] := 'elem'; p := @a[1]; w := 'w'; u := 'uni'; v := 2.5; SetLength(va, 2); va[1] := 'arr';
for n := 1 to 3 do E([i, v, FV, FV, r.N, a[1], p^, FS, w, va[1], n]);
WriteLn(Format('%s|%s|%s|%s|%s|%6s|%s', [r.N, a[1], p^, FS, w, FV, v]));
WriteLn(Format('%s %s', [u[1], u])); v := 42; WriteLn(Format('%s', [v])); v := True; WriteLn(Format('%s', [v])); v := 1.25;  end;
begin L; WriteLn('end'); end.
