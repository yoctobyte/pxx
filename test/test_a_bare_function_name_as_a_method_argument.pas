{ P(F) with F a function without parameters: free, class and generic methods. }
{$mode delphi}
type TF = function: string; TG<T> = function: T; TFI = function: Integer;
 TR = record class procedure P(f: TF); static; class procedure Q(f: TG<string>); static; class function N(f: TF): Integer; static; end;
 TC<T> = class class procedure Go(f: TG<T>); static; procedure M(f: TG<T>); end;
class procedure TR.P(f: TF); begin WriteLn('P', f()); end; class procedure TR.Q(f: TG<string>); begin WriteLn('Q', f()); end; class function TR.N(f: TF): Integer; begin Result := Length(f()); end;
class procedure TC<T>.Go(f: TG<T>); begin WriteLn('Go', f()); end; procedure TC<T>.M(f: TG<T>); begin WriteLn('M', f()); end;
procedure A(f: TF); begin WriteLn('A', f()); end; procedure B(f: TG<string>); begin WriteLn('B', f()); end;
function S: string; begin Result := 's!'; end; function I: Integer; begin Result := 42; end;
var c: TC<Integer>;
begin A(S);
{1}B(S);
{2}TR.P(S);
{3}TR.Q(S);
{4}WriteLn(TR.N(S));
{5}TC<string>.Go(S);
{6}c := TC<Integer>.Create; c.M(I); c.Free;
end.
