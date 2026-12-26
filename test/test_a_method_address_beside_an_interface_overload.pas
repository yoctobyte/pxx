{ Which overload @obj.Method takes. }
{$mode objfpc}{$H+}
type IVis = interface procedure Visit(p: Integer); end; TSumV = class(TInterfacedObject, IVis) S: Integer; procedure Visit(p: Integer); end; TEach = procedure(p: Integer) of object; TP = procedure(p: Integer);
procedure TSumV.Visit(p: Integer); begin Inc(S, p); end; procedure Glob(p: Integer); begin WriteLn('glob', p); end;
procedure Each(n: Integer; const v: IVis); overload; begin Write('i '); v.Visit(n); end; procedure Each(n: Integer; e: TEach); overload; begin Write('m '); e(n); end; procedure Each(n: Integer; e: TP); overload; begin Write('p '); e(n); end;
var sv: TSumV; iv: IVis; begin sv := TSumV.Create; iv := sv; Each(3, sv); Each(4, iv); Each(5, @sv.Visit); Each(6, @Glob); WriteLn(sv.S); iv := nil; end.
