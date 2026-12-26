{ Helpers of three set types in one program. }
{$mode delphi}
{$modeswitch typehelpers}
uses SysUtils;
type TE = (ea, eb, ec); TES = set of TE; TBs = set of Byte; TR = record S: TES; B: TBs; end;
TSetHelper = record helper for TSysCharSet function Nm: string; end; TEH = record helper for TES function Nm: string; end; TBH = record helper for TBs function Nm: string; end;
function TSetHelper.Nm: string; begin Result := 'char'; end;
function TEH.Nm: string; begin Result := 'enum'; end;
function TBH.Nm: string; begin Result := 'byte'; end;
function F: TES; begin Result := []; end;
procedure P(const x: TES; var y: TBs; z: TSysCharSet); begin WriteLn(x.Nm, y.Nm, z.Nm); end;
var s: TSysCharSet; e: TES; bs: TBs; r: TR; begin WriteLn(s.Nm, e.Nm, bs.Nm, r.S.Nm, r.B.Nm, F.Nm); P(e, bs, s); end.
