{$mode objfpc}{$H+}
uses SysUtils, DateUtils;
var d, e: TDateTime; s, f: string; i, y, m, w, k: Word; t: TDateTime;
procedure P(const x: string); begin
  if TryISOStrToDateTime(x, t) then Write(FormatDateTime('yyyymmdd-hhnnsszzz', t)) else Write('no'); Write(' '); 
  if TryISO8601ToDate(x, t, True) then Write(FormatDateTime('yyyymmdd-hhnnsszzz', t)) else Write('no'); Write(' '); 
  if TryISOStrToDate(x, t) then Write(FormatDateTime('yyyymmdd', t)) else Write('no'); Write(' '); 
  if TryISOStrToTime(x, t) then Write(FormatDateTime('hhnnsszzz', t)) else Write('no'); WriteLn(' <', x); end;
procedure Z(const x: string); var o: Integer; begin if TryISOTZStrToTZOffset(x, o) then WriteLn(x, '=', o) else WriteLn(x, ' no'); end;
procedure Sc(const f, x: string); begin try WriteLn(f, '|', x, '|', FormatDateTime('yyyymmdd-hhnnsszzz', ScanDateTime(f, x))) except on e: Exception do WriteLn(f, '|', x, '|', e.ClassName, ' ', e.Message) end; end;
begin
  d := EncodeDateTime(2024, 8, 29, 13, 45, 10, 250); e := EncodeDateTime(2021, 1, 2, 3, 4, 5, 6);
  WriteLn(DateToISO8601(d));
  WriteLn(HourOfTheYear(d), ' ', MinuteOfTheYear(d), ' ', SecondOfTheYear(d), ' ', MilliSecondOfTheYear(d));
  WriteLn(HourOfTheMonth(d), ' ', MinuteOfTheMonth(d), ' ', SecondOfTheMonth(d), ' ', MilliSecondOfTheMonth(d), ' ', WeekOfTheMonth(d));
  WriteLn(HourOfTheWeek(d), ' ', MinuteOfTheWeek(d), ' ', SecondOfTheWeek(d), ' ', MilliSecondOfTheWeek(d));
  WriteLn(MinuteOfTheHour(d), ' ', SecondOfTheHour(d), ' ', MilliSecondOfTheHour(d), ' ', SecondOfTheMinute(d), ' ', MilliSecondOfTheMinute(d), ' ', MilliSecondOfTheSecond(d));
  for i := 1 to 14 do begin e := EncodeDate(2023, i mod 12 + 1, 1 + i * 2); DecodeDateMonthWeek(e, y, m, w, k); Write(y, '-', m, '-', w, '-', k, ' '); if EncodeDateMonthWeek(y, m, w, k) <> e then Write('BAD '); DecodeDayOfWeekInMonth(e, y, m, w, k); Write(y, '-', m, '-', w, '-', k, ' '); if EncodeDayOfWeekInMonth(y, m, w, k) <> e then Write('BAD '); WriteLn(NthDayOfWeek(e), ' ', WeekOfTheMonth(e, y, m), y, m); end;
  WriteLn(FormatDateTime('yyyymmdd-hhnnsszzz', StartOfADay(2024, 60)), ' ', FormatDateTime('yyyymmdd-hhnnsszzz', EndOfADay(2024, 60)), ' ', FormatDateTime('yyyymmdd', StartOfADay(2024, 5, 6)), ' ', FormatDateTime('yyyymmdd-hhnnsszzz', EndOfADay(2024, 5, 6)), ' ', FormatDateTime('yyyymmdd', StartOfAWeek(2024, 6)), ' ', FormatDateTime('yyyymmdd', StartOfAWeek(2024, 6, 3)), ' ', FormatDateTime('yyyymmdd-hhnnsszzz', EndOfAWeek(2024, 6)), ' ', FormatDateTime('yyyymmdd-hhnnsszzz', EndOfAWeek(2024, 6, 2)));
  WriteLn(IsSameMonth(d, d + 2), IsSameMonth(d, d + 3), IsValidDateDay(2023, 366), IsValidDateDay(2024, 366), IsValidDateDay(0, 1), IsValidDateWeek(2020, 53, 7), IsValidDateWeek(2021, 53, 7), IsValidDateWeek(2021, 5, 8), IsValidDateMonthWeek(2021, 5, 4, 7), IsValidDateMonthWeek(2021, 5, 5, 7), IsValidDateMonthWeek(2020, 4, 5, 7));
  WriteLn(PreviousDayOfWeek(1), PreviousDayOfWeek(2), PreviousDayOfWeek(7));
  WriteLn(TimeInRange(EncodeTime(12, 0, 0, 0), EncodeTime(11, 0, 0, 0), EncodeTime(13, 0, 0, 0)), TimeInRange(d, d, d, False), DateInRange(d, d - 1, d + 1), DateInRange(d, d, d), DateInRange(d, d, d, False));
  WriteLn(DateTimeToDosDateTime(d), ' ', DateTimeToStr(DosDateTimeToDateTime(DateTimeToDosDateTime(d)))); WriteLn(DateTimeToMac(d), ' ', DateTimeToStr(MacToDateTime(3500000000)), ' ', MacTimestampToUnix(3500000000), ' ', UnixTimestampToMac(1000000000));
  WriteLn(DateTimeToStr(JulianDateToDateTime(2460000.25)), ' ', DateTimeToStr(ModifiedJulianDateToDateTime(60000.75)), ' ', TryJulianDateToDateTime(2460000.5, t), DateTimeToStr(t), ' ', TryModifiedJulianDateToDateTime(60000, t), DateTimeToStr(t));
  WriteLn(FloatToStr(EncodeTimeInterval(30, 5, 6, 7)), ' ', TryEncodeTimeInterval(1, 60, 0, 0, t), TryEncodeTimeInterval(100, 59, 0, 0, t), FloatToStr(t)); 
  WriteLn(TryEncodeDateDay(2023, 366, t), TryEncodeDateDay(2024, 366, t), DateToStr(t), TryEncodeDateWeek(2021, 53, t), TryEncodeDateWeek(2020, 53, t, 5), DateToStr(t), TryEncodeDateMonthWeek(2020, 4, 5, 7, t), TryEncodeDateMonthWeek(2020, 4, 5, 2, t), DateToStr(t), TryEncodeDayOfWeekInMonth(2020, 4, 5, 7, t), TryEncodeDayOfWeekInMonth(2020, 4, 5, 3, t), DateToStr(t), TryRecodeDateTime(d, 2000, 2, 30, 1, 1, 1, 1, t), TryRecodeDateTime(d, 2000, 2, 29, 1, 1, 1, 1, t), DateTimeToStr(t));
  WriteLn(DateTimeToStr(UniversalTimeToLocal(d, 90)), ' ', DateTimeToStr(LocalTimeToUniversal(d, 90)));
  P('2024-02-29T10:20:30Z'); P('20240229T102030'); P('2024-02-29 10:20:30.5'); P('2024-02-29T10:20:30.123Z'); P('2024-02-29T10:20:30+01:30'); P('2024-02-29T10:20:30.250-0200'); P('2024-02-29'); P('10:20'); P('1020'); P('10'); P('102030'); P('10:20:30'); P('2024-02-30'); P('x'); P(''); P('20240229'); P('2024-02-29T10:20'); P('2024-02-29T10:20:30+05'); P('10:20:30.5'); P('25:00'); P('2024'); P('2024-02-29 10:20:30'); P('2024-02-29T10:20:30.5'); P('2024-02-29t10:20'); P('2024-02-29T10:20:30.123456Z');
  Z('Z'); Z('+01:30'); Z('-02'); Z('-0230'); Z('+1'); Z(''); Z('x'); Z('+01:3');
  WriteLn(DateToISO8601(ISO8601ToDateDef('zz', d))); try WriteLn(DateToISO8601(ISO8601ToDate('zz'))) except on e: Exception do WriteLn(e.ClassName, ' ', e.Message) end;
  try d := EncodeDateDay(2023, 366) except on e: Exception do WriteLn(e.ClassName, ' ', e.Message) end; try d := EncodeDateWeek(2021, 53) except on e: Exception do WriteLn(e.ClassName, ' ', e.Message) end; try d := EncodeDateMonthWeek(2021, 1, 9, 1) except on e: Exception do WriteLn(e.ClassName, ' ', e.Message) end; try d := EncodeDayOfWeekInMonth(2021, 1, 9, 1) except on e: Exception do WriteLn(e.ClassName, ' ', e.Message) end; try d := EncodeDateTime(2021, 13, 9, 1, 1, 1, 1) except on e: Exception do WriteLn(e.ClassName, ' ', e.Message) end; try d := EncodeDateTime(2021, 1, 9, 1, 61, 1, 1) except on e: Exception do WriteLn(e.ClassName, ' ', e.Message) end; try d := RecodeMonth(d, 13) except on e: Exception do WriteLn(e.ClassName, ' ', e.Message) end; try d := JulianDateToDateTime(-1e9); WriteLn('j') except on e: Exception do WriteLn(e.ClassName, ' ', e.Message) end;
  Sc('yyyy-mm-dd hh:nn:ss', '2024-02-29 13:14:15'); Sc('dd/mm/yy', '05/06/24'); Sc('d mmm yyyy', '7 Mar 2021'); Sc('dddd d mmmm yyyy', 'Sunday 7 March 2021'); Sc('hh:nn am/pm', '03:04 pm'); Sc('yyyymmdd', '20240102'); Sc('hh:nn:ss.zzz', '01:02:03.456'); Sc('yyyy-mm', '2020x05'); Sc('mm/dd/yyyy', '13/01/2020');
end.
