{ Set, table, case, property, TGS.TK.kB. }
{$mode objfpc}{$H+}
type
generic TG<T> = class public type TK = (kA, kB, kC); TKs = set of TK; TInfo = class K: TK; S: TKs; end; const Names: array[TK] of string = ('a', 'b', 'c'); private FK: TK; public I: TInfo; procedure Go; function Kind(x: T): TK; property K: TK read FK write FK; end;
procedure TG.Go; var k1: TK; begin I := TInfo.Create; I.K := kB; I.S := [kA, kC]; for k1 := Low(TK) to High(TK) do if k1 in I.S then Write(Names[k1], ' '); WriteLn(Ord(I.K)); K := Kind(Default(T)); case K of kA: WriteLn('A'); kC: WriteLn('C'); else WriteLn('?'); end; end;
function TG.Kind(x: T): TK; begin Result := kC; if SizeOf(x) = 4 then Result := kA; end;
type TGI = specialize TG<Integer>; TGS = specialize TG<string>;
var k: TGS.TK;
begin TGI.Create.Go; TGS.Create.Go; k := TGS.TK.kB; WriteLn(Ord(k), Ord(High(TGS.TK)), Ord(TGI.TK.kC)); end.
