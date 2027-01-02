unit names_scope_levels_unit;
{$mode objfpc}{$H+}
interface
type TKind = (kA, kB, kC); TNum = Integer;
  TBase = class V: Integer; procedure Run; virtual; function Tag: string; virtual; class function Cls: string; virtual; end;
const Size = 11; Mask = 3;
var Level: Integer = 1;
function Describe(k: TKind): string;
function Peek: Integer;
implementation
const Hidden = 5; Size2 = Size * 2;
type TPriv = (kZ, kY); 
var Level2: Integer = 20;
procedure Helper; begin Level2 := Level2 + Size2; end;
function Describe(k: TKind): string; begin Helper; str(Ord(k) + Ord(kY) + Hidden, Result); end;
function Peek: Integer; begin Peek := Level2 + Level; end;
procedure TBase.Run; begin V := V + Size; end;
function TBase.Tag: string; begin Tag := 'base'; end;
class function TBase.Cls: string; begin Cls := 'TBase'; end;
initialization
  Level := Level + 1;
end.
