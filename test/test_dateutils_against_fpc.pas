{$mode objfpc}{$H+}
{ DateUtils against fpc 3.2.2 }
uses SysUtils, DateUtils;
function S(d: TDateTime): string; begin Result := FormatDateTime('yyyy-mm-dd hh:nn:ss.zzz', d); end;
var a, b: TDateTime; y, m, d, w, dw, h, mi, sc, ms: Word; i: Integer;
begin
  a := EncodeDateTime(2024, 2, 29, 13, 45, 30, 250); b := EncodeDateTime(2021, 11, 3, 23, 5, 59, 999);
  WriteLn(DaysBetween(a, b), ' ', WeeksBetween(a, b), ' ', MonthsBetween(a, b), ' ', YearsBetween(b, a), ' ', HoursBetween(a, b), ' ', MinutesBetween(b, a), ' ', SecondsBetween(a, b), ' ', MilliSecondsBetween(a, b));
  WriteLn(YearsBetween(a, b, True), ' ', MonthsBetween(a, b, True)); PeriodBetween(a, b, y, m, d); WriteLn(y, ' ', m, ' ', d);
  WriteLn(S(IncYear(a)), ' ', S(IncMonth(a, -13)), ' ', S(IncWeek(a, 3)), ' ', S(IncDay(a)), ' ', S(IncHour(a, 30)), ' ', S(IncMinute(a, -900)), ' ', S(IncSecond(a, 86400)), ' ', S(IncMilliSecond(a, 751)));
  WriteLn(S(StartOfTheDay(a)), S(EndOfTheDay(a)), S(StartOfTheWeek(a)), S(EndOfTheWeek(a)), S(StartOfTheMonth(a)), S(EndOfTheMonth(a)), S(StartOfTheYear(a)), S(EndOfTheYear(a)));
  WriteLn(DayOfTheWeek(a), ' ', DayOfTheYear(a), ' ', DaysInMonth(a), ' ', DaysInYear(b), ' ', WeeksInAYear(2020), ' ', WeeksInAYear(2021), ' ', SecondOfTheDay(a), ' ', MinuteOfTheDay(a), ' ', MilliSecondOfTheDay(a), ' ', MilliSecondOf(a), ' ', IsPM(a), IsInLeapYear(a));
  for i := 0 to 11 do begin b := EncodeDate(2015 + i, 1, 1); DecodeDateWeek(b, y, w, dw); Write(y, '-', w, '-', dw, ' '); b := EncodeDate(2015 + i, 12, 31); Write(WeekOfTheYear(b, y), ' ', y, '; '); end; WriteLn;
  WriteLn(S(EncodeDateWeek(2024, 9, 4)), S(EncodeDateWeek(2020, 53)), S(EncodeDateDay(2024, 366)));
  WriteLn(S(RecodeYear(a, 2020)), S(RecodeMonth(a, 5)), S(RecodeDay(a, 1)), S(RecodeHour(a, 0)), S(RecodeMinute(a, 1)), S(RecodeSecond(a, 2)), S(RecodeMilliSecond(a, 3)), S(RecodeDate(a, 1999, 12, 31)), S(RecodeTime(a, 1, 2, 3, 4)));
  try RecodeYear(a, 2023) except on e: EConvertError do WriteLn('EConvertError') end;
  WriteLn(SameDate(a, a + 0.1), SameTime(a, a + 1), CompareDateTime(a, a + 1), CompareDate(a, a + 0.1), CompareTime(a, a + 0.1), SameDateTime(a, a), IsValidDate(2023, 2, 29), IsValidTime(24, 0, 0, 0), IsValidDateTime(2023, 2, 28, 24, 0, 0, 1));
  WriteLn(DateTimeToUnix(a), ' ', DateTimeToUnix(EncodeDate(1970, 1, 1)), ' ', DateTimeToUnix(EncodeDateTime(1969, 12, 31, 23, 59, 58, 0)), ' ', S(UnixToDateTime(1709214330)), ' ', S(UnixToDateTime(0)));
  DecodeDateTime(a, y, m, d, h, mi, sc, ms); WriteLn(y, ' ', m, ' ', d, ' ', h, ' ', mi, ' ', sc, ' ', ms); WriteLn(TryEncodeDateTime(2023, 13, 1, 0, 0, 0, 0, b), DateTimeInRange(a, a, a), WithinPastDays(a, a - 3, 3), WithinPastDays(a, a - 4.5, 3), YearSpan(a, a - 100):0:4, ' ', HourSpan(a, a - 1):0:3, ' ', DateTimeToJulianDate(a):0:4);
  b := EncodeDateTime(1899, 12, 28, 6, 0, 0, 0); WriteLn(b:0:3, ' ', S(IncHour(b, 12)), ' ', S(IncHour(b, 60)), ' ', S(IncDay(b, 5)), ' ', S(IncMinute(EncodeDate(1900, 1, 1), -4320 * 2)));
  WriteLn(OneHour * 24:0:3, HoursPerDay, SecsPerDay, IsSameDay(a, a), Int(Today) = Today, Tomorrow - Yesterday:0:0);
end.
