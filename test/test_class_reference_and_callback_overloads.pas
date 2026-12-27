{ @Proc and TFoo on class of and procedural parameters }
{$mode objfpc}{$H+}
type TA = class end; TCA = class of TA; TCb = procedure(x: Integer); TEv = procedure(x: Integer) of object;
TL = class procedure Add(c: TCA); overload; procedure Add(e: TEv); overload; procedure Add(c: TCb); overload; procedure H(x: Integer); procedure Add2(const s: string; c: TCb); overload; procedure Add2(const s: string; c: TCA); overload; procedure Add3(const s: string; c: TCA); overload; procedure Add3(const s: string; c: TCb); overload; end;
procedure TL.Add(c: TCA); begin WriteLn('class ', c.ClassName); end;
procedure TL.Add(e: TEv); begin WriteLn('event'); end;
procedure TL.Add(c: TCb); begin WriteLn('cb'); end;
procedure TL.Add2(const s: string; c: TCb); begin WriteLn('cb2'); end;
procedure TL.Add2(const s: string; c: TCA); begin WriteLn('class2 ', c.ClassName); end;
procedure TL.Add3(const s: string; c: TCb); begin WriteLn('cb3'); end;
procedure TL.Add3(const s: string; c: TCA); begin WriteLn('class3 ', c.ClassName); end;
procedure TL.H(x: Integer); begin end;
procedure P(x: Integer); begin end;
procedure G(c: TCA); overload; begin WriteLn('gclass'); end;
procedure G(c: TCb); overload; begin WriteLn('gcb'); end;
var l: TL;
begin l := TL.Create; l.Add(@P); l.Add(TA); l.Add(@l.H); l.Add2('a', @P); l.Add2('a', TA); l.Add3('a', @P); l.Add3('a', TA); G(@P); G(TA); end.
