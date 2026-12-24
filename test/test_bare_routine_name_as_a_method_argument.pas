{$mode delphi}
type TF = function(const a: Integer): Integer; TC = class F: TF; constructor Create(g: TF); overload; constructor Create(n: Integer; g: TF); overload; class function K(g: TF): Integer; class function K2(n: Integer; g: TF): Integer; static; function M(g: TF; n: Integer): Integer; virtual; class procedure P(g: TF); function In1: Integer; end;
 TD = class(TC) constructor Create; function M(g: TF; n: Integer): Integer; override; end;
function Rev(const a: Integer): Integer; begin Result := -a; end;
constructor TC.Create(g: TF); begin F := g; end; constructor TC.Create(n: Integer; g: TF); begin F := g; end; class function TC.K(g: TF): Integer; begin Result := g(3); end; class function TC.K2(n: Integer; g: TF): Integer; begin Result := g(n); end;
function TC.M(g: TF; n: Integer): Integer; begin Result := g(n); end; class procedure TC.P(g: TF); begin WriteLn(g(6)); end; function TC.In1: Integer; begin Result := K(Rev) + M(Rev, 1); end;
constructor TD.Create; begin inherited Create(Rev); end; function TD.M(g: TF; n: Integer): Integer; begin Result := inherited M(Rev, n) * 2; end;
var c: TC;
begin WriteLn(TC.K(Rev)); WriteLn(TC.K2(4, Rev)); TC.P(Rev); c := TC.Create(Rev); WriteLn(c.F(1)); c := TC.Create(2, Rev); WriteLn(c.M(Rev, 5), c.K(Rev), c.In1); c := TD.Create; WriteLn(c.M(Rev, 7), c.F(8)); end.
