{ fpexprpars: sum, count, avg, min, max }
{$mode objfpc}{$H+}
uses fpexprpars;
var p: TFPExpressionParser; z: TFPExprIdentifierDef;
procedure Go(const s: string; const v: array of Integer);
var x: Integer;
begin
  p.Expression := s; p.InitAggregate;
  for x in v do begin z.AsInteger := x; p.UpdateAggregate; end;
  WriteLn(s, ' ', p.HasAggregate, ' ', ArgToFloat(p.Evaluate): 0: 3);
end;
begin
  p := TFPExpressionParser.Create(nil); p.BuiltIns := AllBuiltIns; z := p.Identifiers.AddIntegerVariable('z', 1);
  Go('sum(z)', [5, 6]); Go('count', [5, 6, 7]); Go('sum(z) + count', [5, 6]); Go('avg(z)', [5, 6]); Go('min(z)', [5, 3, 6]); Go('max(z * 2)', [5, 3, 6]);
  Go('max(z) - min(z)', [-5, -3, -9]);
  p.Free;
end.
