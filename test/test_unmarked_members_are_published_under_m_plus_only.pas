{$mode objfpc}{$H+}
uses SysUtils, TypInfo, Classes;
type
  TA = class procedure Aa; end;
{$M+} TPub = class published procedure Bb; end;
{$M-}{$M+}
  TM = class procedure Cc; public procedure Dd; end;
{$TYPEINFO OFF}
  TN = class procedure Ee; end;
  TK = class(TM) procedure Ff; private procedure Gg; end;
  TP = class(TPersistent) private FN: Integer; property Q: Integer read FN; published property N: Integer read FN; end;
{$Z1}{$M+}
  TE = (e1, e2);
{$M-}
  TQ = class(TP) procedure Hh; end;
procedure TA.Aa; begin end; procedure TPub.Bb; begin end; procedure TM.Cc; begin end; procedure TM.Dd; begin end; procedure TN.Ee; begin end; procedure TK.Ff; begin end; procedure TK.Gg; begin end; procedure TQ.Hh; begin end;
procedure Sh(o: TObject); const n: array[0..7] of string = ('Aa', 'Bb', 'Cc', 'Dd', 'Ee', 'Ff', 'Gg', 'Hh'); var i: Integer;
begin Write(o.ClassName, ':'); for i := 0 to 7 do if o.MethodAddress(n[i]) <> nil then Write(' ', n[i]); WriteLn; end;
begin
  Sh(TA.Create); Sh(TPub.Create); Sh(TM.Create); Sh(TN.Create); Sh(TK.Create); Sh(TQ.Create); WriteLn(SizeOf(TE));
  WriteLn({$ifopt M+}'on'{$else}'off'{$endif}); {$M+} WriteLn({$ifopt M+}'on'{$else}'off'{$endif});
  WriteLn(IsPublishedProp(TQ.Create, 'N'), IsPublishedProp(TQ.Create, 'Q'));
end.
