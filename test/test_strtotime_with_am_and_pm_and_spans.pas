program test_strtotime_with_am_and_pm_and_spans; {$mode objfpc}{$H+}
uses sysutils, dateutils;
procedure t(const s: string); var d: TDateTime; begin if TryStrToTime(s, d) then write(s, '=', FormatDateTime('hh:nn:ss.zzz', d), ' ') else write(s, '=no '); if TryStrToDateTime(s, d) then writeln(FormatDateTime('yyyy-mm-dd hh:nn:ss.zzz', d)) else writeln('no'); end;
begin
  t('12:30 PM'); t('1 pm'); t('11:5 am'); t('12:00 am'); t('12:15am'); t('13:00 pm'); t('pm 3:04'); t('PM'); t('3:04:05.678 p'); t('3:04 a'); t('12:13'); t('24:00'); t('0:0 am'); t('12-3-2024 1:02 pm'); t('1:02 pmx'); t('1:02  PM '); t('1:2:'); t('1::2'); t('1:2:3.4.5');  t('1:2:3.5'); t('1:2:3.05');  t('1:60'); t('1:2:3:4');
  writeln(HourSpan(36525.0, 36526.25):0:10, ' ', DaySpan(1.5, 3):0:12, ' ', WeekSpan(5, 5):0:12, ' ', YearSpan(36525, 1.5):0:9, ' ', MonthSpan(100, 200):0:9, ' ', MinuteSpan(1, 1.5):0:6, ' ', SecondSpan(1, 1.25):0:6, ' ', MilliSecondSpan(1, 1.25):0:4);
  writeln(DaysBetween(36526.9999999999, 36525), ' ', HoursBetween(1.0, 1.0 + 3/24), ' ', SecondsBetween(40000.1, 40000.1 + 7/86400), ' ', MonthsBetween(100, 200), ' ', YearsBetween(36525, 1.5), ' ', MinutesBetween(45000.1, 45000.1 + 59/1440), ' ', MilliSecondsBetween(45000.1, 45000.1 + 5/86400000));
end.
