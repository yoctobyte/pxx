{ F(p: PR) and F(p: PS). }
{$mode objfpc}
type R = record a: Integer; end; PR = ^R; S = record b: Integer; end; PS = ^S;
procedure F(p: PR); overload; begin WriteLn('pr'); end;
procedure F(p: PS); overload; begin WriteLn('ps'); end;
function GR: PR; begin GR := nil; end; function GS: PS; begin GS := nil; end;
procedure H(c: TClass); overload; begin WriteLn('cls'); end;
procedure H(p: PS); overload; begin WriteLn('ps'); end;
var x: PR; y: PS; c: TClass; r1: R; s1: S;
begin F(x); F(y); F(GR); F(GS); F(PR(nil)); F(PS(c)); H(y); H(c); H(GS); end.
