{ A nested class has a field of it. }
{$mode objfpc}{$H+}
type
generic TG<T> = class type TK = (kA, kB); TInfo = class K: TK; end; var I: TInfo; procedure Go; end;
procedure TG.Go; begin I := TInfo.Create; I.K := kB; WriteLn(Ord(I.K)); end;
type TGI = specialize TG<Integer>; TGS = specialize TG<string>;
begin TGI.Create.Go; TGS.Create.Go; end.
