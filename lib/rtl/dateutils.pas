{ SPDX-License-Identifier: Zlib }
unit dateutils;
{$MODE PXX}   { our dialect; the FPC-parity strict-* flags do not judge this file }
{ FPC-compatible DateUtils (feature-synapse-compile-check —
  ftpsend pulls it). Grown on demand; TDateTime plumbing lives in sysutils. }

interface

uses sysutils;

const
  ApproxDaysPerMonth = 30.4375;
  ApproxDaysPerYear  = 365.25;
  DaysPerWeek        = 7;
  WeeksPerFortnight  = 2;
  MonthsPerYear      = 12;
  OneHour            = 1 / 24;
  OneMinute          = 1 / 1440;
  OneSecond          = 1 / 86400;
  OneMilliSecond     = 1 / 86400000;
  DayMonday = 1; DayTuesday = 2; DayWednesday = 3; DayThursday = 4;
  DayFriday = 5; DaySaturday = 6; DaySunday = 7;
  RecodeLeaveFieldAsIs = High(Word);

function YearOf(const AValue: TDateTime): Word;
function MonthOf(const AValue: TDateTime): Word;
function DayOf(const AValue: TDateTime): Word;
function HourOf(const AValue: TDateTime): Word;
function MinuteOf(const AValue: TDateTime): Word;
function SecondOf(const AValue: TDateTime): Word;
function EncodeDateTime(Year, Month, Day, Hour, Minute, Second, MilliSecond: Word): TDateTime;
function DateOf(const AValue: TDateTime): TDateTime;
function TimeOf(const AValue: TDateTime): TDateTime;
function IsInLeapYear(const AValue: TDateTime): Boolean;
function IsPM(const AValue: TDateTime): Boolean;
function DaysInAYear(const AYear: Word): Word;
function DaysInYear(const AValue: TDateTime): Word;
function DaysInAMonth(const AYear, AMonth: Word): Word;
function DaysInMonth(const AValue: TDateTime): Word;
function IsValidDate(const AYear, AMonth, ADay: Word): Boolean;
function IsValidTime(const AHour, AMinute, ASecond, AMilliSecond: Word): Boolean;
function IsValidDateTime(const AYear, AMonth, ADay, AHour, AMinute, ASecond, AMilliSecond: Word): Boolean;
function Today: TDateTime;
function Yesterday: TDateTime;
function Tomorrow: TDateTime;
function IsSameDay(const AValue, ABasis: TDateTime): Boolean;
function IsToday(const AValue: TDateTime): Boolean;
function MilliSecondOf(const AValue: TDateTime): Word;
procedure DecodeDateTime(const AValue: TDateTime; out AYear, AMonth, ADay, AHour, AMinute, ASecond, AMilliSecond: Word);
function TryEncodeDateTime(const AYear, AMonth, ADay, AHour, AMinute, ASecond, AMilliSecond: Word; out AValue: TDateTime): Boolean;
function StartOfTheDay(const AValue: TDateTime): TDateTime;
function EndOfTheDay(const AValue: TDateTime): TDateTime;
function StartOfAMonth(const AYear, AMonth: Word): TDateTime;
function EndOfAMonth(const AYear, AMonth: Word): TDateTime;
function StartOfTheMonth(const AValue: TDateTime): TDateTime;
function EndOfTheMonth(const AValue: TDateTime): TDateTime;
function StartOfAYear(const AYear: Word): TDateTime;
function EndOfAYear(const AYear: Word): TDateTime;
function StartOfTheYear(const AValue: TDateTime): TDateTime;
function EndOfTheYear(const AValue: TDateTime): TDateTime;
{ 1 = Monday .. 7 = Sunday (ISO 8601) }
function DayOfTheWeek(const AValue: TDateTime): Word;
function StartOfTheWeek(const AValue: TDateTime): TDateTime;
function EndOfTheWeek(const AValue: TDateTime): TDateTime;
function DayOfTheYear(const AValue: TDateTime): Word;
function DayOfTheMonth(const AValue: TDateTime): Word;
function MonthOfTheYear(const AValue: TDateTime): Word;
function HourOfTheDay(const AValue: TDateTime): Word;
function MinuteOfTheDay(const AValue: TDateTime): Word;
function SecondOfTheDay(const AValue: TDateTime): LongWord;
function MilliSecondOfTheDay(const AValue: TDateTime): LongWord;
{ the ISO 8601 week: week 1 holds the first Thursday of the year }
procedure DecodeDateWeek(const AValue: TDateTime; out AYear, AWeekOfYear, ADayOfWeek: Word);
function WeekOfTheYear(const AValue: TDateTime; out AYear: Word): Word; overload;
function WeekOfTheYear(const AValue: TDateTime): Word; overload;
function WeekOf(const AValue: TDateTime): Word;
function WeeksInAYear(const AYear: Word): Word;
function WeeksInYear(const AValue: TDateTime): Word;
function EncodeDateWeek(const AYear, AWeekOfYear: Word; const ADayOfWeek: Word = 1): TDateTime;
function EncodeDateDay(const AYear, ADayOfYear: Word): TDateTime;
procedure DecodeDateDay(const AValue: TDateTime; out AYear, ADayOfYear: Word);
function YearSpan(const ANow, AThen: TDateTime): Double;
function MonthSpan(const ANow, AThen: TDateTime): Double;
function WeekSpan(const ANow, AThen: TDateTime): Double;
function WeeksBetween(const ANow, AThen: TDateTime): Integer;
function DaySpan(const ANow, AThen: TDateTime): Double;
function DaysBetween(const ANow, AThen: TDateTime): Integer;
function HourSpan(const ANow, AThen: TDateTime): Double;
function HoursBetween(const ANow, AThen: TDateTime): Int64;
function MinuteSpan(const ANow, AThen: TDateTime): Double;
function MinutesBetween(const ANow, AThen: TDateTime): Int64;
function SecondSpan(const ANow, AThen: TDateTime): Double;
function SecondsBetween(const ANow, AThen: TDateTime): Int64;
function MilliSecondSpan(const ANow, AThen: TDateTime): Double;
function MilliSecondsBetween(const ANow, AThen: TDateTime): Int64;
{ whole calendar years, months and days from the earlier to the later }
procedure PeriodBetween(const ANow, AThen: TDateTime; out Years, Months, Days: Word);
function YearsBetween(const ANow, AThen: TDateTime; AExact: Boolean = False): Integer;
function MonthsBetween(const ANow, AThen: TDateTime; AExact: Boolean = False): Integer;
function WithinPastYears(const ANow, AThen: TDateTime; const AYears: Integer): Boolean;
function WithinPastMonths(const ANow, AThen: TDateTime; const AMonths: Integer): Boolean;
function WithinPastWeeks(const ANow, AThen: TDateTime; const AWeeks: Integer): Boolean;
function WithinPastDays(const ANow, AThen: TDateTime; const ADays: Integer): Boolean;
function WithinPastHours(const ANow, AThen: TDateTime; const AHours: Int64): Boolean;
function WithinPastMinutes(const ANow, AThen: TDateTime; const AMinutes: Int64): Boolean;
function WithinPastSeconds(const ANow, AThen: TDateTime; const ASeconds: Int64): Boolean;
function WithinPastMilliSeconds(const ANow, AThen: TDateTime; const AMilliSeconds: Int64): Boolean;
function IncYear(const AValue: TDateTime; const ANumberOfYears: Integer = 1): TDateTime;
function IncWeek(const AValue: TDateTime; const ANumberOfWeeks: Integer = 1): TDateTime;
function IncDay(const AValue: TDateTime; const ANumberOfDays: Integer = 1): TDateTime;
function IncHour(const AValue: TDateTime; const ANumberOfHours: Int64 = 1): TDateTime;
function IncMinute(const AValue: TDateTime; const ANumberOfMinutes: Int64 = 1): TDateTime;
function IncSecond(const AValue: TDateTime; const ANumberOfSeconds: Int64 = 1): TDateTime;
function IncMilliSecond(const AValue: TDateTime; const ANumberOfMilliSeconds: Int64 = 1): TDateTime;
{ a field of $FFFF (RecodeLeaveFieldAsIs) keeps its value }
function RecodeDateTime(const AValue: TDateTime; const AYear, AMonth, ADay, AHour, AMinute, ASecond, AMilliSecond: Word): TDateTime;
function RecodeYear(const AValue: TDateTime; const AYear: Word): TDateTime;
function RecodeMonth(const AValue: TDateTime; const AMonth: Word): TDateTime;
function RecodeDay(const AValue: TDateTime; const ADay: Word): TDateTime;
function RecodeHour(const AValue: TDateTime; const AHour: Word): TDateTime;
function RecodeMinute(const AValue: TDateTime; const AMinute: Word): TDateTime;
function RecodeSecond(const AValue: TDateTime; const ASecond: Word): TDateTime;
function RecodeMilliSecond(const AValue: TDateTime; const AMilliSecond: Word): TDateTime;
function RecodeDate(const AValue: TDateTime; const AYear, AMonth, ADay: Word): TDateTime;
function RecodeTime(const AValue: TDateTime; const AHour, AMinute, ASecond, AMilliSecond: Word): TDateTime;
function SameDateTime(const A, B: TDateTime): Boolean;
function SameDate(const A, B: TDateTime): Boolean;
function SameTime(const A, B: TDateTime): Boolean;
function CompareDateTime(const A, B: TDateTime): Integer;
function CompareDate(const A, B: TDateTime): Integer;
function CompareTime(const A, B: TDateTime): Integer;
function DateTimeInRange(ADateTime, AStartDateTime, AEndDateTime: TDateTime; aInclusive: Boolean = True): Boolean;
{ both ends in UTC }
function DateTimeToUnix(const AValue: TDateTime): Int64;
function UnixToDateTime(const AValue: Int64): TDateTime;
function DateTimeToJulianDate(const AValue: TDateTime): Double;
function DateTimeToModifiedJulianDate(const AValue: TDateTime): Double;

implementation

const HalfMilliSecond = OneMilliSecond / 2;

{ A TDateTime before 1899-12-30 counts its day down and its time UP (-1.25 is
  06:00 of the day before): Linear is the plain number of days, FromLinear the
  way back. }
function Linear(const d: TDateTime): Double;
begin
  if d < 0 then Result := Int(d) - Frac(d) else Result := d;
end;

function FromLinear(const x: Double): TDateTime;
var day: Double;
begin
  if x >= 0 then begin Result := x; Exit; end;
  day := Int(x);
  if x < day then day := day - 1;
  Result := day - (x - day);
end;

function EncodeDateTime(Year, Month, Day, Hour, Minute, Second, MilliSecond: Word): TDateTime;
begin
  { before 1899-12-30 the time part counts away from zero }
  Result := EncodeDate(Year, Month, Day);
  if Result < 0 then Result := Result - EncodeTime(Hour, Minute, Second, MilliSecond)
  else Result := Result + EncodeTime(Hour, Minute, Second, MilliSecond);
end;

function YearOf(const AValue: TDateTime): Word;
var y, m, d: Word;
begin
  DecodeDate(AValue, y, m, d);
  Result := y;
end;

function MonthOf(const AValue: TDateTime): Word;
var y, m, d: Word;
begin
  DecodeDate(AValue, y, m, d);
  Result := m;
end;

function DayOf(const AValue: TDateTime): Word;
var y, m, d: Word;
begin
  DecodeDate(AValue, y, m, d);
  Result := d;
end;

function HourOf(const AValue: TDateTime): Word;
var h, mi, s, ms: Word;
begin
  DecodeTime(AValue, h, mi, s, ms);
  Result := h;
end;

function MinuteOf(const AValue: TDateTime): Word;
var h, mi, s, ms: Word;
begin
  DecodeTime(AValue, h, mi, s, ms);
  Result := mi;
end;

function SecondOf(const AValue: TDateTime): Word;
var h, mi, s, ms: Word;
begin
  DecodeTime(AValue, h, mi, s, ms);
  Result := s;
end;

function DateOf(const AValue: TDateTime): TDateTime;
begin
  Result := Int(AValue);
end;

function TimeOf(const AValue: TDateTime): TDateTime;
begin
  Result := Frac(AValue);
end;

function IsInLeapYear(const AValue: TDateTime): Boolean;
begin
  Result := IsLeapYear(YearOf(AValue));
end;

function IsPM(const AValue: TDateTime): Boolean;
begin
  Result := HourOf(AValue) >= 12;
end;

function DaysInAYear(const AYear: Word): Word;
begin
  if IsLeapYear(AYear) then Result := 366 else Result := 365;
end;

function DaysInYear(const AValue: TDateTime): Word;
begin
  Result := DaysInAYear(YearOf(AValue));
end;

function DaysInAMonth(const AYear, AMonth: Word): Word;
begin
  Result := MonthDays[IsLeapYear(AYear)][AMonth];
end;

function DaysInMonth(const AValue: TDateTime): Word;
var y, m, d: Word;
begin
  DecodeDate(AValue, y, m, d);
  Result := DaysInAMonth(y, m);
end;

function IsValidDate(const AYear, AMonth, ADay: Word): Boolean;
begin
  Result := (AYear >= 1) and (AYear <= 9999) and (AMonth >= 1) and (AMonth <= 12) and (ADay >= 1);
  if Result then Result := ADay <= DaysInAMonth(AYear, AMonth);
end;

function IsValidTime(const AHour, AMinute, ASecond, AMilliSecond: Word): Boolean;
begin
  Result := ((AHour < 24) and (AMinute < 60) and (ASecond < 60) and (AMilliSecond < 1000)) or
            ((AHour = 24) and (AMinute = 0) and (ASecond = 0) and (AMilliSecond = 0));
end;

function IsValidDateTime(const AYear, AMonth, ADay, AHour, AMinute, ASecond, AMilliSecond: Word): Boolean;
begin
  Result := IsValidDate(AYear, AMonth, ADay) and IsValidTime(AHour, AMinute, ASecond, AMilliSecond);
end;

function Today: TDateTime;
begin
  Result := Date;
end;

function Yesterday: TDateTime;
begin
  Result := Date - 1;
end;

function Tomorrow: TDateTime;
begin
  Result := Date + 1;
end;

function IsSameDay(const AValue, ABasis: TDateTime): Boolean;
begin
  Result := Int(AValue) = Int(ABasis);
end;

function IsToday(const AValue: TDateTime): Boolean;
begin
  Result := IsSameDay(AValue, Date);
end;

function MilliSecondOf(const AValue: TDateTime): Word;
var h, mi, s, ms: Word;
begin
  DecodeTime(AValue, h, mi, s, ms);
  Result := ms;
end;

procedure DecodeDateTime(const AValue: TDateTime; out AYear, AMonth, ADay, AHour, AMinute, ASecond, AMilliSecond: Word);
begin
  DecodeDate(AValue, AYear, AMonth, ADay);
  DecodeTime(AValue, AHour, AMinute, ASecond, AMilliSecond);
end;

function TryEncodeDateTime(const AYear, AMonth, ADay, AHour, AMinute, ASecond, AMilliSecond: Word; out AValue: TDateTime): Boolean;
begin
  AValue := 0;
  Result := IsValidDateTime(AYear, AMonth, ADay, AHour, AMinute, ASecond, AMilliSecond);
  if Result then AValue := EncodeDateTime(AYear, AMonth, ADay, AHour, AMinute, ASecond, AMilliSecond);
end;

function StartOfTheDay(const AValue: TDateTime): TDateTime;
begin
  Result := Int(AValue);
end;

function EndOfTheDay(const AValue: TDateTime): TDateTime;
var y, m, d: Word;
begin
  DecodeDate(AValue, y, m, d);
  Result := EncodeDateTime(y, m, d, 23, 59, 59, 999);
end;

function StartOfAMonth(const AYear, AMonth: Word): TDateTime;
begin
  Result := EncodeDate(AYear, AMonth, 1);
end;

function EndOfAMonth(const AYear, AMonth: Word): TDateTime;
begin
  Result := EndOfTheDay(EncodeDate(AYear, AMonth, DaysInAMonth(AYear, AMonth)));
end;

function StartOfTheMonth(const AValue: TDateTime): TDateTime;
var y, m, d: Word;
begin
  DecodeDate(AValue, y, m, d);
  Result := StartOfAMonth(y, m);
end;

function EndOfTheMonth(const AValue: TDateTime): TDateTime;
var y, m, d: Word;
begin
  DecodeDate(AValue, y, m, d);
  Result := EndOfAMonth(y, m);
end;

function StartOfAYear(const AYear: Word): TDateTime;
begin
  Result := EncodeDate(AYear, 1, 1);
end;

function EndOfAYear(const AYear: Word): TDateTime;
begin
  Result := EndOfAMonth(AYear, 12);
end;

function StartOfTheYear(const AValue: TDateTime): TDateTime;
begin
  Result := StartOfAYear(YearOf(AValue));
end;

function EndOfTheYear(const AValue: TDateTime): TDateTime;
begin
  Result := EndOfAYear(YearOf(AValue));
end;

{ 1 = Monday .. 7 = Sunday (ISO 8601) }
function DayOfTheWeek(const AValue: TDateTime): Word;
begin
  Result := (DayOfWeek(AValue) + 5) mod 7 + 1;
end;

function StartOfTheWeek(const AValue: TDateTime): TDateTime;
begin
  Result := Int(AValue) - DayOfTheWeek(AValue) + 1;
end;

function EndOfTheWeek(const AValue: TDateTime): TDateTime;
begin
  Result := EndOfTheDay(StartOfTheWeek(AValue) + 6);
end;

function DayOfTheYear(const AValue: TDateTime): Word;
begin
  Result := Trunc(Int(AValue) - StartOfTheYear(AValue)) + 1;
end;

function DayOfTheMonth(const AValue: TDateTime): Word;
begin
  Result := DayOf(AValue);
end;

function MonthOfTheYear(const AValue: TDateTime): Word;
begin
  Result := MonthOf(AValue);
end;

function HourOfTheDay(const AValue: TDateTime): Word;
begin
  Result := HourOf(AValue);
end;

function MinuteOfTheDay(const AValue: TDateTime): Word;
var h, mi, s, ms: Word;
begin
  DecodeTime(AValue, h, mi, s, ms);
  Result := h * 60 + mi;
end;

function SecondOfTheDay(const AValue: TDateTime): LongWord;
var h, mi, s, ms: Word;
begin
  DecodeTime(AValue, h, mi, s, ms);
  Result := (LongWord(h) * 60 + mi) * 60 + s;
end;

function MilliSecondOfTheDay(const AValue: TDateTime): LongWord;
var h, mi, s, ms: Word;
begin
  DecodeTime(AValue, h, mi, s, ms);
  Result := ((LongWord(h) * 60 + mi) * 60 + s) * 1000 + ms;
end;

{ the ISO 8601 week: week 1 holds the first Thursday of the year }
procedure DecodeDateWeek(const AValue: TDateTime; out AYear, AWeekOfYear, ADayOfWeek: Word);
var thu: TDateTime;
begin
  ADayOfWeek := DayOfTheWeek(AValue);
  thu := Int(AValue) - ADayOfWeek + 4;
  AYear := YearOf(thu);
  AWeekOfYear := (DayOfTheYear(thu) - 1) div 7 + 1;
end;

function WeekOfTheYear(const AValue: TDateTime; out AYear: Word): Word;
var w, dow: Word;
begin
  DecodeDateWeek(AValue, AYear, w, dow);
  Result := w;
end;

function WeekOfTheYear(const AValue: TDateTime): Word;
var y, w, dow: Word;
begin
  DecodeDateWeek(AValue, y, w, dow);
  Result := w;
end;

function WeekOf(const AValue: TDateTime): Word;
begin
  Result := WeekOfTheYear(AValue);
end;

function WeeksInAYear(const AYear: Word): Word;
begin
  Result := WeekOfTheYear(EncodeDate(AYear, 12, 28));
end;

function WeeksInYear(const AValue: TDateTime): Word;
var y: Word;
begin
  WeekOfTheYear(AValue, y);
  Result := WeeksInAYear(y);
end;

function EncodeDateWeek(const AYear, AWeekOfYear: Word; const ADayOfWeek: Word = 1): TDateTime;
begin
  if (AWeekOfYear < 1) or (AWeekOfYear > WeeksInAYear(AYear)) or (ADayOfWeek < 1) or (ADayOfWeek > 7) then
    raise EConvertError.CreateFmt('Invalid date week: %d %d %d', [AYear, AWeekOfYear, ADayOfWeek]);
  Result := StartOfTheWeek(EncodeDate(AYear, 1, 4)) + (Integer(AWeekOfYear) - 1) * 7 + ADayOfWeek - 1;
end;

function EncodeDateDay(const AYear, ADayOfYear: Word): TDateTime;
begin
  if (ADayOfYear < 1) or (ADayOfYear > DaysInAYear(AYear)) then
    raise EConvertError.CreateFmt('Invalid date day: %d %d', [AYear, ADayOfYear]);
  Result := EncodeDate(AYear, 1, 1) + ADayOfYear - 1;
end;

procedure DecodeDateDay(const AValue: TDateTime; out AYear, ADayOfYear: Word);
begin
  AYear := YearOf(AValue);
  ADayOfYear := DayOfTheYear(AValue);
end;

function YearSpan(const ANow, AThen: TDateTime): Double;
begin
  Result := (Abs(Linear(ANow) - Linear(AThen)) + HalfMilliSecond) / ApproxDaysPerYear;
end;

function MonthSpan(const ANow, AThen: TDateTime): Double;
begin
  Result := (Abs(Linear(ANow) - Linear(AThen)) + HalfMilliSecond) / ApproxDaysPerMonth;
end;

function WeekSpan(const ANow, AThen: TDateTime): Double;
begin
  Result := (Abs(Linear(ANow) - Linear(AThen)) + HalfMilliSecond) / 7;
end;

function WeeksBetween(const ANow, AThen: TDateTime): Integer;
begin
  Result := Trunc(WeekSpan(ANow, AThen));
end;

function DaySpan(const ANow, AThen: TDateTime): Double;
begin
  Result := Abs(Linear(ANow) - Linear(AThen)) + HalfMilliSecond;
end;

function DaysBetween(const ANow, AThen: TDateTime): Integer;
begin
  Result := Trunc(DaySpan(ANow, AThen));
end;

function HourSpan(const ANow, AThen: TDateTime): Double;
begin
  Result := (Abs(Linear(ANow) - Linear(AThen)) + HalfMilliSecond) * HoursPerDay;
end;

function HoursBetween(const ANow, AThen: TDateTime): Int64;
begin
  Result := Trunc(HourSpan(ANow, AThen));
end;

function MinuteSpan(const ANow, AThen: TDateTime): Double;
begin
  Result := (Abs(Linear(ANow) - Linear(AThen)) + HalfMilliSecond) * MinsPerDay;
end;

function MinutesBetween(const ANow, AThen: TDateTime): Int64;
begin
  Result := Trunc(MinuteSpan(ANow, AThen));
end;

function SecondSpan(const ANow, AThen: TDateTime): Double;
begin
  Result := (Abs(Linear(ANow) - Linear(AThen)) + HalfMilliSecond) * SecsPerDay;
end;

function SecondsBetween(const ANow, AThen: TDateTime): Int64;
begin
  Result := Trunc(SecondSpan(ANow, AThen));
end;

function MilliSecondSpan(const ANow, AThen: TDateTime): Double;
begin
  Result := (Abs(Linear(ANow) - Linear(AThen)) + HalfMilliSecond) * MSecsPerDay;
end;

function MilliSecondsBetween(const ANow, AThen: TDateTime): Int64;
begin
  Result := Trunc(MilliSecondSpan(ANow, AThen));
end;

{ whole calendar years, months and days from the earlier to the later }
procedure PeriodBetween(const ANow, AThen: TDateTime; out Years, Months, Days: Word);
var y1, m1, d1, y2, m2, d2: Word; a, b: TDateTime; n: Integer;
begin
  if ANow < AThen then begin a := ANow; b := AThen; end else begin a := AThen; b := ANow; end;
  DecodeDate(a, y1, m1, d1);
  DecodeDate(b, y2, m2, d2);
  n := (Integer(y2) - y1) * 12 + Integer(m2) - m1;
  if d2 < d1 then n := n - 1;
  Years := n div 12;
  Months := n mod 12;
  Days := Trunc(Int(b) - Int(IncMonth(a, n)));
end;

function YearsBetween(const ANow, AThen: TDateTime; AExact: Boolean = False): Integer;
var y, m, d: Word;
begin
  if AExact then begin PeriodBetween(ANow, AThen, y, m, d); Result := y; end
  else Result := Trunc(YearSpan(ANow, AThen));
end;

function MonthsBetween(const ANow, AThen: TDateTime; AExact: Boolean = False): Integer;
var y, m, d: Word;
begin
  if AExact then begin PeriodBetween(ANow, AThen, y, m, d); Result := y * 12 + m; end
  else Result := Trunc(MonthSpan(ANow, AThen));
end;

function WithinPastYears(const ANow, AThen: TDateTime; const AYears: Integer): Boolean;
begin
  Result := YearsBetween(ANow, AThen) <= AYears;
end;

function WithinPastMonths(const ANow, AThen: TDateTime; const AMonths: Integer): Boolean;
begin
  Result := MonthsBetween(ANow, AThen) <= AMonths;
end;

function WithinPastWeeks(const ANow, AThen: TDateTime; const AWeeks: Integer): Boolean;
begin
  Result := WeeksBetween(ANow, AThen) <= AWeeks;
end;

function WithinPastDays(const ANow, AThen: TDateTime; const ADays: Integer): Boolean;
begin
  Result := DaysBetween(ANow, AThen) <= ADays;
end;

function WithinPastHours(const ANow, AThen: TDateTime; const AHours: Int64): Boolean;
begin
  Result := HoursBetween(ANow, AThen) <= AHours;
end;

function WithinPastMinutes(const ANow, AThen: TDateTime; const AMinutes: Int64): Boolean;
begin
  Result := MinutesBetween(ANow, AThen) <= AMinutes;
end;

function WithinPastSeconds(const ANow, AThen: TDateTime; const ASeconds: Int64): Boolean;
begin
  Result := SecondsBetween(ANow, AThen) <= ASeconds;
end;

function WithinPastMilliSeconds(const ANow, AThen: TDateTime; const AMilliSeconds: Int64): Boolean;
begin
  Result := MilliSecondsBetween(ANow, AThen) <= AMilliSeconds;
end;

function IncYear(const AValue: TDateTime; const ANumberOfYears: Integer = 1): TDateTime;
begin
  Result := IncMonth(AValue, ANumberOfYears * 12);
end;

function IncWeek(const AValue: TDateTime; const ANumberOfWeeks: Integer = 1): TDateTime;
begin
  Result := FromLinear(Linear(AValue) + ANumberOfWeeks * 7);
end;

function IncDay(const AValue: TDateTime; const ANumberOfDays: Integer = 1): TDateTime;
begin
  Result := FromLinear(Linear(AValue) + ANumberOfDays);
end;

function IncHour(const AValue: TDateTime; const ANumberOfHours: Int64 = 1): TDateTime;
begin
  Result := FromLinear(Linear(AValue) + ANumberOfHours / HoursPerDay);
end;

function IncMinute(const AValue: TDateTime; const ANumberOfMinutes: Int64 = 1): TDateTime;
begin
  Result := FromLinear(Linear(AValue) + ANumberOfMinutes / MinsPerDay);
end;

function IncSecond(const AValue: TDateTime; const ANumberOfSeconds: Int64 = 1): TDateTime;
begin
  Result := FromLinear(Linear(AValue) + ANumberOfSeconds / SecsPerDay);
end;

function IncMilliSecond(const AValue: TDateTime; const ANumberOfMilliSeconds: Int64 = 1): TDateTime;
begin
  Result := FromLinear(Linear(AValue) + ANumberOfMilliSeconds / MSecsPerDay);
end;

{ a field of $FFFF (RecodeLeaveFieldAsIs) keeps its value }
function RecodeDateTime(const AValue: TDateTime; const AYear, AMonth, ADay, AHour, AMinute, ASecond, AMilliSecond: Word): TDateTime;
var y, m, d, h, mi, s, ms: Word;
begin
  DecodeDateTime(AValue, y, m, d, h, mi, s, ms);
  if AYear <> RecodeLeaveFieldAsIs then y := AYear;
  if AMonth <> RecodeLeaveFieldAsIs then m := AMonth;
  if ADay <> RecodeLeaveFieldAsIs then d := ADay;
  if AHour <> RecodeLeaveFieldAsIs then h := AHour;
  if AMinute <> RecodeLeaveFieldAsIs then mi := AMinute;
  if ASecond <> RecodeLeaveFieldAsIs then s := ASecond;
  if AMilliSecond <> RecodeLeaveFieldAsIs then ms := AMilliSecond;
  if not IsValidDateTime(y, m, d, h, mi, s, ms) then
    raise EConvertError.CreateFmt('Invalid date/time: %d-%d-%d %d:%d:%d.%d', [y, m, d, h, mi, s, ms]);
  Result := EncodeDateTime(y, m, d, h, mi, s, ms);
end;

function RecodeYear(const AValue: TDateTime; const AYear: Word): TDateTime;
begin
  Result := RecodeDateTime(AValue, AYear, RecodeLeaveFieldAsIs, RecodeLeaveFieldAsIs, RecodeLeaveFieldAsIs, RecodeLeaveFieldAsIs, RecodeLeaveFieldAsIs, RecodeLeaveFieldAsIs);
end;

function RecodeMonth(const AValue: TDateTime; const AMonth: Word): TDateTime;
begin
  Result := RecodeDateTime(AValue, RecodeLeaveFieldAsIs, AMonth, RecodeLeaveFieldAsIs, RecodeLeaveFieldAsIs, RecodeLeaveFieldAsIs, RecodeLeaveFieldAsIs, RecodeLeaveFieldAsIs);
end;

function RecodeDay(const AValue: TDateTime; const ADay: Word): TDateTime;
begin
  Result := RecodeDateTime(AValue, RecodeLeaveFieldAsIs, RecodeLeaveFieldAsIs, ADay, RecodeLeaveFieldAsIs, RecodeLeaveFieldAsIs, RecodeLeaveFieldAsIs, RecodeLeaveFieldAsIs);
end;

function RecodeHour(const AValue: TDateTime; const AHour: Word): TDateTime;
begin
  Result := RecodeDateTime(AValue, RecodeLeaveFieldAsIs, RecodeLeaveFieldAsIs, RecodeLeaveFieldAsIs, AHour, RecodeLeaveFieldAsIs, RecodeLeaveFieldAsIs, RecodeLeaveFieldAsIs);
end;

function RecodeMinute(const AValue: TDateTime; const AMinute: Word): TDateTime;
begin
  Result := RecodeDateTime(AValue, RecodeLeaveFieldAsIs, RecodeLeaveFieldAsIs, RecodeLeaveFieldAsIs, RecodeLeaveFieldAsIs, AMinute, RecodeLeaveFieldAsIs, RecodeLeaveFieldAsIs);
end;

function RecodeSecond(const AValue: TDateTime; const ASecond: Word): TDateTime;
begin
  Result := RecodeDateTime(AValue, RecodeLeaveFieldAsIs, RecodeLeaveFieldAsIs, RecodeLeaveFieldAsIs, RecodeLeaveFieldAsIs, RecodeLeaveFieldAsIs, ASecond, RecodeLeaveFieldAsIs);
end;

function RecodeMilliSecond(const AValue: TDateTime; const AMilliSecond: Word): TDateTime;
begin
  Result := RecodeDateTime(AValue, RecodeLeaveFieldAsIs, RecodeLeaveFieldAsIs, RecodeLeaveFieldAsIs, RecodeLeaveFieldAsIs, RecodeLeaveFieldAsIs, RecodeLeaveFieldAsIs, AMilliSecond);
end;

function RecodeDate(const AValue: TDateTime; const AYear, AMonth, ADay: Word): TDateTime;
begin
  Result := RecodeDateTime(AValue, AYear, AMonth, ADay, RecodeLeaveFieldAsIs, RecodeLeaveFieldAsIs, RecodeLeaveFieldAsIs, RecodeLeaveFieldAsIs);
end;

function RecodeTime(const AValue: TDateTime; const AHour, AMinute, ASecond, AMilliSecond: Word): TDateTime;
begin
  Result := RecodeDateTime(AValue, RecodeLeaveFieldAsIs, RecodeLeaveFieldAsIs, RecodeLeaveFieldAsIs, AHour, AMinute, ASecond, AMilliSecond);
end;

function SameDateTime(const A, B: TDateTime): Boolean;
begin
  Result := Abs(A - B) < OneMilliSecond;
end;

function SameDate(const A, B: TDateTime): Boolean;
begin
  Result := Trunc(A) = Trunc(B);
end;

function SameTime(const A, B: TDateTime): Boolean;
begin
  Result := Frac(Abs(A - B)) < OneMilliSecond;
end;

function CompareDateTime(const A, B: TDateTime): Integer;
begin
  if SameDateTime(A, B) then Result := 0 else if A > B then Result := 1 else Result := -1;
end;

function CompareDate(const A, B: TDateTime): Integer;
begin
  if SameDate(A, B) then Result := 0 else if A > B then Result := 1 else Result := -1;
end;

function CompareTime(const A, B: TDateTime): Integer;
begin
  if SameTime(A, B) then Result := 0 else if Frac(A) > Frac(B) then Result := 1 else Result := -1;
end;

function DateTimeInRange(ADateTime, AStartDateTime, AEndDateTime: TDateTime; aInclusive: Boolean = True): Boolean;
begin
  if aInclusive then Result := (AStartDateTime <= ADateTime) and (ADateTime <= AEndDateTime)
  else Result := (AStartDateTime < ADateTime) and (ADateTime < AEndDateTime);
end;

{ both ends in UTC }
function DateTimeToUnix(const AValue: TDateTime): Int64;
begin
  Result := Trunc((Int(AValue) - UnixDateDelta) * SecsPerDay) + SecondOfTheDay(AValue);
end;

function UnixToDateTime(const AValue: Int64): TDateTime;
begin
  Result := FromLinear(UnixDateDelta + AValue / SecsPerDay);
end;

function DateTimeToJulianDate(const AValue: TDateTime): Double;
begin
  Result := Linear(AValue) + 2415018.5;
end;

function DateTimeToModifiedJulianDate(const AValue: TDateTime): Double;
begin
  Result := Linear(AValue) + 15018;
end;

end.
