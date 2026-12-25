{ A class method names its helper members bare; a helper names the constants of its class, inherits from its ancestor helper; constants under with. }
program a5;
{$mode objfpc}{$H+}{$modeswitch advancedrecords}
type TC = class const K = 5; KS = 'ks'; KT: Integer = 6; KA: array[0..1] of Integer = (7, 8); procedure M; class function CM: Integer; function V: Integer; end;
 TD = class(TC) procedure N; end;
 TH = class helper for TC function Ex: Integer; property Px: Integer read Ex; procedure Say(x: Integer); class function St: string; static; function V: Integer; class function CM: Integer; end; TH2 = class helper(TH) for TD function V: Integer; end;
 TR = record const RK = 11; var a: Integer; procedure Q; end;
 TRH = record helper for TR function Dbl: Integer; end;
var K, KT, Ex, Px, RK, Dbl: Integer; KS: string;
function TC.V: Integer; begin Result := 1; end;
procedure TC.M; begin WriteLn(K, KS, KT, KA[1]); end; class function TC.CM: Integer; begin Result := 8; end;
procedure TD.N; begin WriteLn(K, KS, KT, Ex, Px, V, St); Say(Ex + 1); Say(Self.V); end;
function TH2.V: Integer; begin Result := inherited V + 1000; end; class function TH.CM: Integer; begin Result := inherited CM + 1; end;
function TH.Ex: Integer; begin Result := K + 100; end;
function TH.V: Integer; begin Result := inherited V + 20; end;
procedure TH.Say(x: Integer); begin WriteLn('say', x); end;
class function TH.St: string; begin Result := 'st'; end;
procedure TR.Q; begin WriteLn(RK, Dbl); end;
function TRH.Dbl: Integer; begin Result := a * 2; end;
var d: TD; r: TR;
begin K := 1; KT := 2; Ex := 3; Px := 4; RK := 6; KS := 'g'; Dbl := 9; d := TD.Create; d.M; d.N; with d do WriteLn(K, KS, KT, KA[0], Ex, Px, V); r.a := 21; r.Q; with r do WriteLn(RK, a, Dbl); WriteLn(K, KS, KT, Ex, RK, Dbl, TD.CM); end.
