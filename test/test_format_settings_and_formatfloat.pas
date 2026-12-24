{$mode objfpc}{$H+}
uses SysUtils;
const F: array[0..33] of string = ('0', '#', '0.00', '#.##', '0.###', '#,##0.00', ',0', '000', '00.0', '0.0#', '#,###', '0%', '$0.00', '0.00;(0.00)', '0.00;(0.00);zero', '0;-0;', ';neg', '0.00E+00', '0.###E-0', '#.#E+0', '00.0e+000', '"x"0.0', '0.0"kg"', '000-00-0000', '(0)', '', '0.0 ''q''', '#0.0', '0,0.0', '0.0,', 'abc', '0.', '.00', '#####');
  V: array[0..9] of Double = (0, 1, -1, 1234.567, -1234.567, 0.5, 0.004, 1e10, 123456789.125, -0.004);
var i, j: Integer; fs: TFormatSettings; c: Currency; d: Double;
begin
  for i := 0 to High(F) do begin Write('[', F[i], ']'); for j := 0 to High(V) do Write(' |', FormatFloat(F[i], V[j])); WriteLn; end;
  fs := DefaultFormatSettings; fs.DecimalSeparator := ','; fs.ThousandSeparator := '.'; fs.CurrencyString := 'EUR'; fs.CurrencyFormat := 3; fs.NegCurrFormat := 8; fs.ShortDateFormat := 'yyyy-mm-dd'; fs.DateSeparator := '-'; fs.TimeSeparator := '.'; fs.LongTimeFormat := 'hh:nn'; fs.ShortMonthNames[3] := 'mrt';
  WriteLn(FormatFloat('#,##0.00', 1234567.891, fs), ' ', FloatToStr(3.25, fs), ' ', FloatToStrF(1234.5, ffNumber, 15, 2, fs), ' ', FloatToStrF(-1234.5, ffCurrency, 15, 2, fs), ' ', FloatToStrF(0.00012, ffExponent, 5, 2, fs), ' ', Format('%.2f %n %m %g %e %d', [1.5, 1234.5, 2.5, 0.25, 1.25, 7], fs));
  WriteLn(StrToFloat('2,25', fs):0:2, ' ', StrToFloatDef('2.25', -1, fs):0:2, ' ', TryStrToFloat('1,5', d, fs), d:0:1, ' ', StrToFloatDef('x', 7, fs):0:1); WriteLn(DateToStr(45000.5, fs), ' ', TimeToStr(45000.5, fs), ' ', DateTimeToStr(45000.5, fs), ' ', FormatDateTime('dd mmm yyyy hh:nn', 45000.5, fs), ' ', DateToStr(StrToDate('2024-02-03', fs)), ' ', TimeToStr(StrToTime('10.20', fs)), ' ', DateTimeToStr(StrToDateTime('2024-02-03 10.20.30', fs)));
  DefaultFormatSettings.DecimalSeparator := ','; WriteLn(FloatToStr(1.5), ' ', DecimalSeparator, Format(' %.1f', [2.5]), ' ', 2.5:0:1, ' ', StrToFloatDef('1.5', -1):0:1, StrToFloatDef('1,5', -1):0:1); DecimalSeparator := '.'; ThousandSeparator := ' '; WriteLn(FormatFloat('#,##0.0', 1234.5), ' ', FloatToStrF(1234.5, ffNumber, 10, 1), DefaultFormatSettings.ThousandSeparator);
  FormatSettings.ShortDateFormat := 'yyyy/mm/dd'; WriteLn(DateToStr(45000), ' ', ShortDateFormat, FormatSettings.TimeAMString, TimePMString, ' ', ListSeparator, CurrencyDecimals, CurrencyFormat, NegCurrFormat, TwoDigitYearCenturyWindow, FormatSettings.LongDayNames[1]); TimeAMString := 'vm'; WriteLn(FormatDateTime('hh ampm', 45000.25), FormatDateTime('h am/pm', 45000.25));
  c := 1234.5; ThousandSeparator := ','; WriteLn(CurrToStrF(c, ffCurrency, 2), ' ', CurrToStrF(c, ffFixed, 1), ' ', FormatCurr('#,##0.00', c), ' ', FloatToStrF(1.5, ffGeneral, 4, 2));
end.
