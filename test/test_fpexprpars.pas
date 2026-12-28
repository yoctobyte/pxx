{ fpexprpars: values, types and messages }
{$mode objfpc}{$H+}
uses Classes, SysUtils, fpexprpars;
var p: TFPExpressionParser;
procedure E(const s: string);
var r: TFPExpressionResult;
begin
  Write('[', s, '] ');
  try
    p.Expression := s; r := p.Evaluate; Write(ResultTypeName(r.ResultType), ' ');
    case r.ResultType of rtBoolean: WriteLn(r.ResBoolean); rtInteger: WriteLn(r.ResInteger); rtFloat: WriteLn(r.ResFloat:0:6); rtCurrency: WriteLn(CurrToStr(r.ResCurrency)); rtDateTime: WriteLn(FormatDateTime('yyyy-mm-dd hh:nn:ss', r.ResDateTime)); rtString: WriteLn('"', r.ResString, '"'); end;
  except on x: Exception do WriteLn(x.ClassName, ': ', x.Message); end;
end;
procedure Cb(var Result: TFPExpressionResult; const Args: TExprParameterArray); begin Result.ResInteger := Args[0].ResInteger * 10 + Length(Args); end;
procedure Cf(var Result: TFPExpressionResult; const Args: TExprParameterArray); begin Result.ResFloat := ArgToFloat(Args[0]) + Args[1].ResFloat; end;
type TH = class procedure V(var Result: TFPExpressionResult; constref AName: ShortString); procedure Ev(var Result: TFPExpressionResult; const Args: TExprParameterArray); end;
procedure TH.V(var Result: TFPExpressionResult; constref AName: ShortString); begin Result.ResInteger := Length(AName); end;
procedure TH.Ev(var Result: TFPExpressionResult; const Args: TExprParameterArray); begin Result.ResString := Args[0].ResString + '!'; end;
var h: TH; d: TFPExprIdentifierDef;
begin
  p := TFPExpressionParser.Create(nil); h := TH.Create;
  E(''); E('1'); E('1+2*3'); E('(1+2)*3'); E('7/2'); E('6/2'); E('7 mod 3'); E('-5'); E('--5'); E('2^10'); E('2^3^2'); E('-2^2'); E('1.5+1'); E('1e3'); E('1.5e-2'); E('$ff'); E('&17'); E('%101'); E('1 = 1'); E('1 <> 2'); E('1 < 2'); E('2 <= 2'); E('3 > 4'); E('3 >= 4'); E('1.5 > 1');
  E('''abc'''); E('''a''''b'''); E('''a''+''b'''); E('''a'' < ''b'''); E('true'); E('True and false'); E('true or false'); E('true xor true'); E('not true'); E('not 5'); E('5 and 3'); E('5 or 2'); E('5 xor 1'); E('1 < 2 and 3 < 4'); E('(1 < 2) and (3 < 4)');
  E('1+'); E('+1'); E('(1'); E('1)'); E('1 2'); E('foo'); E('foo(1)'); E('1 + ''a'''); E('''abc'); E('1..2'); E('1.2.3'); E('@'); E('1 +* 2'); E('1/0'); E('1 mod 0'); E('true + false'); E('-true'); E('-''a'''); E('1 = ''a'''); E('*2'); E('()'); E('5 !'); E('1a'); E('a.b'); E('"id"');
  E('not 1 = 2'); E('not true and false'); E('true and not false'); E('2*-3'); E('2--3'); E('2^-1'); E('-2*3'); E('1-2-3'); E('100/10/5'); E('7 mod 4 mod 2'); E('2*3 mod 4'); E('1 < 2 < 3'); E('true = false'); E('true < false'); E('1 and true'); E('1.5 mod 2'); E('''a'' - ''b'''); E('''a'' * 2'); E('''a'' ^ 2'); E('not ''a'''); E('not 1.5'); E('1.5 and 1'); E('-1.5'); E('9223372036854775807'); E('$'); E('1e'); E('1 + (2 * (3 + 4)) - 5'); E('.5'); E('5.'); E('1.5e+2'); E('_a'); E('MOD'); E('1 MOD 2'); E('NOT TRUE'); E('4 mod 1.5');
  p.BuiltIns := AllBuiltIns;
  E('pi'); E('cos(0)'); E('sin(1)'); E('sqr(3)'); E('sqrt(16)'); E('abs(-3)'); E('abs(-2.5)'); E('int(2.7)'); E('frac(2.75)'); E('trunc(2.7)'); E('round(2.5)'); E('exp(1)'); E('ln(10)'); E('log(100)'); E('arctan(1)'); E('sin(1, 2)'); E('sin()'); E('sin'); E('sin(''a'')');
  E('length(''abc'')'); E('copy(''abcdef'', 2, 3)'); E('delete(''abcdef'', 2, 3)'); E('pos(''c'', ''abc'')'); E('lowercase(''ABC'')'); E('uppercase(''abc'')'); E('stringreplace(''aXbX'', ''x'', ''-'', true, true)'); E('comparetext(''a'', ''B'')');
  E('encodedate(2020, 2, 29)'); E('encodetime(1, 2, 3, 0)'); E('encodedatetime(2020, 2, 29, 4, 5, 6, 7)'); E('yearof(encodedate(2020, 2, 29))'); E('monthof(encodedate(2020, 2, 29))'); E('dayofweek(encodedate(2020, 2, 29))'); E('incday(encodedate(2020, 2, 29), 1)'); E('encodedate(2020, 2, 29) + 1');
  E('inttostr(5)'); E('strtoint(''12'')'); E('strtointdef(''x'', 3)'); E('floattostr(1.5)'); E('strtofloat(''1.5'')'); E('booltostr(true)'); E('strtobool(''true'')'); E('datetostr(encodedate(2020, 2, 29))'); E('formatdatetime(''yyyy'', encodedate(2020, 2, 29))'); E('strtodate(''x'')');
  E('shl(1, 4)'); E('shr(16, 2)'); E('iffs(true, ''a'', ''b'')'); E('ifff(false, 1.5, 2.5)'); E('iffi(true, 1, 2)'); E('ifS(true, ''a'', ''b'')'); E('ifI(false, 1, 2)'); E('if(1 < 2, 3, 4)'); E('if(false, 3, 4.5)'); E('if(1, 2, 3)'); E('if(true, 1, ''a'')'); E('case(2, 0, 1, 10, 2, 20)'); E('case(5, 0, 1, 10, 2, 20)'); E('case(2, 0, 1, 10, 2)'); E('case(2, 0)'); E('case(''b'', 1, ''a'', 10, ''b'', 20)');
  p.Identifiers.AddIntegerVariable('x', 7); p.Identifiers.AddFloatVariable('y', 2.5); p.Identifiers.AddStringVariable('s', 'str'); p.Identifiers.AddBooleanVariable('b', True); p.Identifiers.AddDateTimeVariable('dt', EncodeDate(2021, 1, 2)); p.Identifiers.AddCurrencyVariable('cu', 12.5);
  E('x*2'); E('X+y'); E('s+''q'''); E('b and (x > 3)'); E('dt + 1'); E('cu * 2'); E('cu + 1'); E('cu + y'); E('cu / 2'); E('x = y');
  p.Identifiers.AddFunction('cb', 'I', 'II', @Cb); p.Identifiers.AddFunction('cf', 'F', 'FF', @Cf); p.Identifiers.AddFunction('ev', 'S', 'S', @h.Ev); p.Identifiers.AddVariable('vv', rtInteger, @h.V);
  E('cb(4, 5)'); E('cf(1, 2)'); E('ev(''hi'')'); E('vv + 1'); E('cb(1)'); E('cb(1, 2, 3)'); E('cb(1.5, 2)'); E('ev(3)'); E('Cb (1 , 2)');
  E('if(b, x, 2)'); E('if(b, cu, 2)'); E('if (b, 1, 2)'); E('case(x, 0, x, 1)'); E('case(x, 0, 1, ''a'')'); E('case(x, 0, ''a'', 1)'); E('case(y, 0, 1.5, 1, 2.5, 2)'); E('ifF(b, 1, 2)'); E('dt - dt'); E('dt * 2'); E('dt > encodedate(2020, 1, 1)'); E('dt + 0.5'); E('dt + x'); E('cu ^ 2'); E('cu = 12.5'); E('-cu'); E('-dt'); E('s < ''z'''); E('pi()'); E('date() > 0'); E('date() > encodedate(2020, 1, 1)'); E('strtofloatdef(''x'', 1)'); E('formatfloat(''0.00'', 2)'); E('shortdayname(1)'); E('longmonthname(3)'); E('extracthour(encodetime(5, 6, 7, 8))'); E('extractmsec(encodetime(5, 6, 7, 8))');
  p.Expression := 'x + 1'; WriteLn(p.AsInteger); p.Identifiers.IdentifierByName('X').AsInteger := 100; WriteLn(p.AsInteger, ' ', p.ResultType = rtInteger); try WriteLn(p.AsString); except on x: Exception do WriteLn(x.Message); end; try WriteLn(p.AsFloat:0:2); except on x: Exception do WriteLn(x.Message); end;
  try p.Identifiers.AddIntegerVariable('X', 1); except on x: Exception do WriteLn(x.Message); end; WriteLn(p.Identifiers[0].Name, p.Identifiers[0].Value, p.Identifiers.IndexOfIdentifier('Y'), p.Identifiers.IndexOfIdentifier('zz'), p.Identifiers.FindIdentifier('zz') = nil);
  d := p.IdentifierByName('y'); WriteLn(d.Name, ' ', d.AsFloat:0:2, ' ', d.Value, ' ', Ord(d.ResultType), ' ', d.ParameterTypes); try d.AsInteger := 3; except on x: Exception do WriteLn(x.Message); end; try p.Identifiers.IdentifierByName('zz'); except on x: Exception do WriteLn(x.Message); end;
  WriteLn(BuiltinIdentifiers.IdentifierCount, ' ', BuiltinIdentifiers.Identifiers[0].Name); WriteLn(p.HasAggregate);
  p.Free;
end.
