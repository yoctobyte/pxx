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
{ --- the rest of FPC's DateUtils --- }
function IsSameMonth(const AValue, ABasis: TDateTime): Boolean;
function IsValidDateDay(const AYear, ADayOfYear: Word): Boolean;
function IsValidDateWeek(const AYear, AWeekOfYear, ADayOfWeek: Word): Boolean;
function IsValidDateMonthWeek(const AYear, AMonth, AWeekOfMonth, ADayOfWeek: Word): Boolean;
function PreviousDayOfWeek(DayOfWeek: Word): Word;
function StartOfAWeek(const AYear, AWeekOfYear: Word; const ADayOfWeek: Word = 1): TDateTime;
function EndOfAWeek(const AYear, AWeekOfYear: Word; const ADayOfWeek: Word = 7): TDateTime;
function StartOfADay(const AYear, AMonth, ADay: Word): TDateTime; overload;
function StartOfADay(const AYear, ADayOfYear: Word): TDateTime; overload;
function EndOfADay(const AYear, AMonth, ADay: Word): TDateTime; overload;
function EndOfADay(const AYear, ADayOfYear: Word): TDateTime; overload;
function HourOfTheYear(const AValue: TDateTime): Word;
function MinuteOfTheYear(const AValue: TDateTime): LongWord;
function SecondOfTheYear(const AValue: TDateTime): LongWord;
function MilliSecondOfTheYear(const AValue: TDateTime): Int64;
{ week 1 of a month holds its first Thursday }
function WeekOfTheMonth(const AValue: TDateTime): Word; overload;
function WeekOfTheMonth(const AValue: TDateTime; out AYear, AMonth: Word): Word; overload;
function HourOfTheMonth(const AValue: TDateTime): Word;
function MinuteOfTheMonth(const AValue: TDateTime): Word;
function SecondOfTheMonth(const AValue: TDateTime): LongWord;
function MilliSecondOfTheMonth(const AValue: TDateTime): LongWord;
function HourOfTheWeek(const AValue: TDateTime): Word;
function MinuteOfTheWeek(const AValue: TDateTime): Word;
function SecondOfTheWeek(const AValue: TDateTime): LongWord;
function MilliSecondOfTheWeek(const AValue: TDateTime): LongWord;
function MinuteOfTheHour(const AValue: TDateTime): Word;
function SecondOfTheHour(const AValue: TDateTime): Word;
function MilliSecondOfTheHour(const AValue: TDateTime): LongWord;
function SecondOfTheMinute(const AValue: TDateTime): Word;
function MilliSecondOfTheMinute(const AValue: TDateTime): LongWord;
function MilliSecondOfTheSecond(const AValue: TDateTime): Word;
function TryEncodeDateWeek(const AYear, AWeekOfYear: Word; out AValue: TDateTime; const ADayOfWeek: Word = 1): Boolean;
function TryEncodeDateDay(const AYear, ADayOfYear: Word; out AValue: TDateTime): Boolean;
function EncodeDateMonthWeek(const AYear, AMonth, AWeekOfMonth, ADayOfWeek: Word): TDateTime;
procedure DecodeDateMonthWeek(const AValue: TDateTime; out AYear, AMonth, AWeekOfMonth, ADayOfWeek: Word);
function TryEncodeDateMonthWeek(const AYear, AMonth, AWeekOfMonth, ADayOfWeek: Word; out AValue: TDateTime): Boolean;
{ an amount of time: the hours may pass 23 }
function TryEncodeTimeInterval(Hour, Min, Sec, MSec: Word; out Time: TDateTime): Boolean;
function EncodeTimeInterval(Hour, Minute, Second, MilliSecond: Word): TDateTime;
function TryRecodeDateTime(const AValue: TDateTime; const AYear, AMonth, ADay, AHour, AMinute, ASecond, AMilliSecond: Word; out AResult: TDateTime): Boolean;
function TimeInRange(ATime, AStartTime, AEndTime: TDateTime; AInclusive: Boolean = True): Boolean;
function DateInRange(ADate, AStartDate, AEndDate: TDateTime; AInclusive: Boolean = True): Boolean;
function NthDayOfWeek(const AValue: TDateTime): Word;
procedure DecodeDayOfWeekInMonth(const AValue: TDateTime; out AYear, AMonth, ANthDayOfWeek, ADayOfWeek: Word);
function EncodeDayOfWeekInMonth(const AYear, AMonth, ANthDayOfWeek, ADayOfWeek: Word): TDateTime;
function TryEncodeDayOfWeekInMonth(const AYear, AMonth, ANthDayOfWeek, ADayOfWeek: Word; out AValue: TDateTime): Boolean;
procedure InvalidDateTimeError(const AYear, AMonth, ADay, AHour, AMinute, ASecond, AMilliSecond: Word; const ABaseDate: TDateTime = 0);
procedure InvalidDateWeekError(const AYear, AWeekOfYear, ADayOfWeek: Word);
procedure InvalidDateDayError(const AYear, ADayOfYear: Word);
procedure InvalidDateMonthWeekError(const AYear, AMonth, AWeekOfMonth, ADayOfWeek: Word);
procedure InvalidDayOfWeekInMonthError(const AYear, AMonth, ANthDayOfWeek, ADayOfWeek: Word);
function JulianDateToDateTime(const AValue: Double): TDateTime;
function TryJulianDateToDateTime(const AValue: Double; out ADateTime: TDateTime): Boolean;
function ModifiedJulianDateToDateTime(const AValue: Double): TDateTime;
function TryModifiedJulianDateToDateTime(const AValue: Double; out ADateTime: TDateTime): Boolean;
{ Mac time counts seconds from 1904 }
function UnixTimeStampToMac(const AValue: Int64): Int64;
function MacTimeStampToUnix(const AValue: Int64): Int64;
function DateTimeToMac(const AValue: TDateTime): Int64;
function MacToDateTime(const AValue: Int64): TDateTime;
function DateTimeToDosDateTime(const AValue: TDateTime): LongInt;
function DosDateTimeToDateTime(AValue: LongInt): TDateTime;
{ TZOffset: minutes east of UTC }
function UniversalTimeToLocal(UT: TDateTime): TDateTime; overload;
function UniversalTimeToLocal(UT: TDateTime; TZOffset: Integer): TDateTime; overload;
function LocalTimeToUniversal(LT: TDateTime): TDateTime; overload;
function LocalTimeToUniversal(LT: TDateTime; TZOffset: Integer): TDateTime; overload;
{ reads a text by a FormatDateTime pattern }
function ScanDateTime(const Pattern, s: string; const fmt: TFormatSettings; startpos: Integer = 1): TDateTime; overload;
function ScanDateTime(const Pattern, s: string; startpos: Integer = 1): TDateTime; overload;
function TryISOStrToDate(const aString: string; out outDate: TDateTime): Boolean;
function TryISOStrToTime(const aString: string; out outTime: TDateTime): Boolean;
{ the zone is accepted and not applied; ISO8601ToDate applies it }
function TryISOStrToDateTime(const aString: string; out outDateTime: TDateTime): Boolean;
{ TZOffset: the minutes to add to reach UTC, so '+01:30' gives -90 }
function TryISOTZStrToTZOffset(const TZ: string; out TZOffset: Integer): Boolean;
function DateToISO8601(const ADate: TDateTime; AInputIsUTC: Boolean = True): string;
function ISO8601ToDate(const DateString: string; ReturnUTC: Boolean = True): TDateTime;
function ISO8601ToDateDef(const DateString: string; ReturnUTC: Boolean; aDefault: TDateTime): TDateTime; overload;
function ISO8601ToDateDef(const DateString: string; aDefault: TDateTime; ReturnUTC: Boolean = True): TDateTime; overload;
function TryISO8601ToDate(const DateString: string; out ADateTime: TDateTime; ReturnUTC: Boolean = True): Boolean;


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
  if not IsValidDateTime(Year, Month, Day, Hour, Minute, Second, MilliSecond) then
    InvalidDateTimeError(Year, Month, Day, Hour, Minute, Second, MilliSecond);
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
  if not TryEncodeDateWeek(AYear, AWeekOfYear, Result, ADayOfWeek) then
    InvalidDateWeekError(AYear, AWeekOfYear, ADayOfWeek);
end;

function EncodeDateDay(const AYear, ADayOfYear: Word): TDateTime;
begin
  if not TryEncodeDateDay(AYear, ADayOfYear, Result) then InvalidDateDayError(AYear, ADayOfYear);
end;

procedure DecodeDateDay(const AValue: TDateTime; out AYear, ADayOfYear: Word);
begin
  AYear := YearOf(AValue);
  ADayOfYear := DayOfTheYear(AValue);
end;

function YearSpan(const ANow, AThen: TDateTime): Double;
begin
  Result := Abs(Linear(ANow) - Linear(AThen)) / ApproxDaysPerYear;
end;

function MonthSpan(const ANow, AThen: TDateTime): Double;
begin
  Result := Abs(Linear(ANow) - Linear(AThen)) / ApproxDaysPerMonth;
end;

function WeekSpan(const ANow, AThen: TDateTime): Double;
begin
  Result := Abs(Linear(ANow) - Linear(AThen)) / 7;
end;

function WeeksBetween(const ANow, AThen: TDateTime): Integer;
begin
  Result := Trunc((Abs(Linear(ANow) - Linear(AThen)) + HalfMilliSecond) / 7);
end;

function DaySpan(const ANow, AThen: TDateTime): Double;
begin
  Result := Abs(Linear(ANow) - Linear(AThen));
end;

function DaysBetween(const ANow, AThen: TDateTime): Integer;
begin
  Result := Trunc(Abs(Linear(ANow) - Linear(AThen)) + HalfMilliSecond);
end;

function HourSpan(const ANow, AThen: TDateTime): Double;
begin
  Result := Abs(Linear(ANow) - Linear(AThen)) * HoursPerDay;
end;

function HoursBetween(const ANow, AThen: TDateTime): Int64;
begin
  Result := Trunc((Abs(Linear(ANow) - Linear(AThen)) + HalfMilliSecond) * HoursPerDay);
end;

function MinuteSpan(const ANow, AThen: TDateTime): Double;
begin
  Result := Abs(Linear(ANow) - Linear(AThen)) * MinsPerDay;
end;

function MinutesBetween(const ANow, AThen: TDateTime): Int64;
begin
  Result := Trunc((Abs(Linear(ANow) - Linear(AThen)) + HalfMilliSecond) * MinsPerDay);
end;

function SecondSpan(const ANow, AThen: TDateTime): Double;
begin
  Result := Abs(Linear(ANow) - Linear(AThen)) * SecsPerDay;
end;

function SecondsBetween(const ANow, AThen: TDateTime): Int64;
begin
  Result := Trunc((Abs(Linear(ANow) - Linear(AThen)) + HalfMilliSecond) * SecsPerDay);
end;

function MilliSecondSpan(const ANow, AThen: TDateTime): Double;
begin
  Result := Abs(Linear(ANow) - Linear(AThen)) * MSecsPerDay;
end;

function MilliSecondsBetween(const ANow, AThen: TDateTime): Int64;
begin
  Result := Trunc((Abs(Linear(ANow) - Linear(AThen)) + HalfMilliSecond) * MSecsPerDay);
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
  else Result := Trunc((Abs(Linear(ANow) - Linear(AThen)) + HalfMilliSecond) / ApproxDaysPerYear);
end;

function MonthsBetween(const ANow, AThen: TDateTime; AExact: Boolean = False): Integer;
var y, m, d: Word;
begin
  if AExact then begin PeriodBetween(ANow, AThen, y, m, d); Result := y * 12 + m; end
  else Result := Trunc((Abs(Linear(ANow) - Linear(AThen)) + HalfMilliSecond) / ApproxDaysPerMonth);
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
begin
  if not TryRecodeDateTime(AValue, AYear, AMonth, ADay, AHour, AMinute, ASecond, AMilliSecond, Result) then
    InvalidDateTimeError(AYear, AMonth, ADay, AHour, AMinute, ASecond, AMilliSecond);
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

{ --- the rest of FPC's DateUtils --- }

function IsSameMonth(const AValue, ABasis: TDateTime): Boolean;
begin
  Result := (YearOf(AValue) = YearOf(ABasis)) and (MonthOf(AValue) = MonthOf(ABasis));
end;

function IsValidDateDay(const AYear, ADayOfYear: Word): Boolean;
begin
  Result := (AYear >= 1) and (AYear <= 9999) and (ADayOfYear >= 1) and (ADayOfYear <= DaysInAYear(AYear));
end;

function IsValidDateWeek(const AYear, AWeekOfYear, ADayOfWeek: Word): Boolean;
begin
  Result := (AYear >= 1) and (AYear <= 9999) and (ADayOfWeek >= 1) and (ADayOfWeek <= 7) and (AWeekOfYear >= 1);
  if Result then Result := AWeekOfYear <= WeeksInAYear(AYear);
end;

function IsValidDateMonthWeek(const AYear, AMonth, AWeekOfMonth, ADayOfWeek: Word): Boolean;
begin
  Result := (AYear >= 1) and (AYear <= 9999) and (AMonth >= 1) and (AMonth <= 12) and
            (AWeekOfMonth >= 1) and (AWeekOfMonth <= 5) and (ADayOfWeek >= 1) and (ADayOfWeek <= 7);
end;

function PreviousDayOfWeek(DayOfWeek: Word): Word;
begin
  if (DayOfWeek < 1) or (DayOfWeek > 7) then
    raise EConvertError.CreateFmt('Invalid day of week: %d', [DayOfWeek]);
  if DayOfWeek = 1 then Result := 7 else Result := DayOfWeek - 1;
end;

function StartOfAWeek(const AYear, AWeekOfYear: Word; const ADayOfWeek: Word = 1): TDateTime;
begin
  Result := EncodeDateWeek(AYear, AWeekOfYear, ADayOfWeek);
end;

function EndOfAWeek(const AYear, AWeekOfYear: Word; const ADayOfWeek: Word = 7): TDateTime;
begin
  Result := EndOfTheDay(EncodeDateWeek(AYear, AWeekOfYear, ADayOfWeek));
end;

function StartOfADay(const AYear, AMonth, ADay: Word): TDateTime;
begin
  Result := EncodeDate(AYear, AMonth, ADay);
end;

function StartOfADay(const AYear, ADayOfYear: Word): TDateTime;
begin
  Result := EncodeDateDay(AYear, ADayOfYear);
end;

function EndOfADay(const AYear, AMonth, ADay: Word): TDateTime;
begin
  Result := EndOfTheDay(EncodeDate(AYear, AMonth, ADay));
end;

function EndOfADay(const AYear, ADayOfYear: Word): TDateTime;
begin
  Result := EndOfTheDay(EncodeDateDay(AYear, ADayOfYear));
end;

{ milliseconds since the start of the day that lies `days` back }
function MsSince(const AValue: TDateTime; days: Integer): Int64;
begin
  Result := Int64(days) * 86400000 + MilliSecondOfTheDay(AValue);
end;

function MilliSecondOfTheYear(const AValue: TDateTime): Int64;
begin
  Result := MsSince(AValue, DayOfTheYear(AValue) - 1);
end;

function SecondOfTheYear(const AValue: TDateTime): LongWord;
begin
  Result := MilliSecondOfTheYear(AValue) div 1000;
end;

function MinuteOfTheYear(const AValue: TDateTime): LongWord;
begin
  Result := MilliSecondOfTheYear(AValue) div 60000;
end;

function HourOfTheYear(const AValue: TDateTime): Word;
begin
  Result := MilliSecondOfTheYear(AValue) div 3600000;
end;

function WeekOfTheMonth(const AValue: TDateTime; out AYear, AMonth: Word): Word;
var w, d: Word;
begin
  DecodeDateMonthWeek(AValue, AYear, AMonth, w, d);
  Result := w;
end;

function WeekOfTheMonth(const AValue: TDateTime): Word;
var y, m, w, d: Word;
begin
  DecodeDateMonthWeek(AValue, y, m, w, d);
  Result := w;
end;

function MilliSecondOfTheMonth(const AValue: TDateTime): LongWord;
begin
  Result := MsSince(AValue, DayOf(AValue) - 1);
end;

function SecondOfTheMonth(const AValue: TDateTime): LongWord;
begin
  Result := MilliSecondOfTheMonth(AValue) div 1000;
end;

function MinuteOfTheMonth(const AValue: TDateTime): Word;
begin
  Result := MilliSecondOfTheMonth(AValue) div 60000;
end;

function HourOfTheMonth(const AValue: TDateTime): Word;
begin
  Result := MilliSecondOfTheMonth(AValue) div 3600000;
end;

function MilliSecondOfTheWeek(const AValue: TDateTime): LongWord;
begin
  Result := MsSince(AValue, DayOfTheWeek(AValue) - 1);
end;

function SecondOfTheWeek(const AValue: TDateTime): LongWord;
begin
  Result := MilliSecondOfTheWeek(AValue) div 1000;
end;

function MinuteOfTheWeek(const AValue: TDateTime): Word;
begin
  Result := MilliSecondOfTheWeek(AValue) div 60000;
end;

function HourOfTheWeek(const AValue: TDateTime): Word;
begin
  Result := MilliSecondOfTheWeek(AValue) div 3600000;
end;

function MinuteOfTheHour(const AValue: TDateTime): Word;
begin
  Result := MinuteOf(AValue);
end;

function SecondOfTheHour(const AValue: TDateTime): Word;
begin
  Result := MinuteOf(AValue) * 60 + SecondOf(AValue);
end;

function MilliSecondOfTheHour(const AValue: TDateTime): LongWord;
begin
  Result := MilliSecondOfTheDay(AValue) mod 3600000;
end;

function SecondOfTheMinute(const AValue: TDateTime): Word;
begin
  Result := SecondOf(AValue);
end;

function MilliSecondOfTheMinute(const AValue: TDateTime): LongWord;
begin
  Result := MilliSecondOfTheDay(AValue) mod 60000;
end;

function MilliSecondOfTheSecond(const AValue: TDateTime): Word;
begin
  Result := MilliSecondOf(AValue);
end;

procedure InvalidDateTimeError(const AYear, AMonth, ADay, AHour, AMinute, ASecond, AMilliSecond: Word; const ABaseDate: TDateTime = 0);
var y, m, d, h, n, s, z: Word;

  function Own(v, base: Word): Word;
  begin
    if (v = RecodeLeaveFieldAsIs) and (ABaseDate <> 0) then Own := base else Own := v;
  end;

begin
  DecodeDateTime(ABaseDate, y, m, d, h, n, s, z);
  raise EConvertError.CreateFmt('Invalid date/timestamp : "%.4d-%.2d-%.2d %.2d:%.2d:%.2d.%.3d"',
    [Own(AYear, y), Own(AMonth, m), Own(ADay, d), Own(AHour, h), Own(AMinute, n), Own(ASecond, s), Own(AMilliSecond, z)]);
end;

procedure InvalidDateWeekError(const AYear, AWeekOfYear, ADayOfWeek: Word);
begin
  raise EConvertError.CreateFmt('%d %d %d is not a valid dateweek', [AYear, AWeekOfYear, ADayOfWeek]);
end;

procedure InvalidDateDayError(const AYear, ADayOfYear: Word);
begin
  raise EConvertError.CreateFmt('Year %d does not have a day number %d', [AYear, ADayOfYear]);
end;

procedure InvalidDateMonthWeekError(const AYear, AMonth, AWeekOfMonth, ADayOfWeek: Word);
begin
  raise EConvertError.CreateFmt('Year %d, month %d, Week %d and day %d is not a valid date.', [AYear, AMonth, AWeekOfMonth, ADayOfWeek]);
end;

procedure InvalidDayOfWeekInMonthError(const AYear, AMonth, ANthDayOfWeek, ADayOfWeek: Word);
begin
  raise EConvertError.CreateFmt('Year %d Month %d NDow %d DOW %d is not a valid date', [AYear, AMonth, ANthDayOfWeek, ADayOfWeek]);
end;

function TryEncodeDateWeek(const AYear, AWeekOfYear: Word; out AValue: TDateTime; const ADayOfWeek: Word = 1): Boolean;
var jan4: TDateTime;
begin
  Result := IsValidDateWeek(AYear, AWeekOfYear, ADayOfWeek);
  if not Result then Exit;
  { 4 January is always in week 1 }
  jan4 := EncodeDate(AYear, 1, 4);
  AValue := jan4 - DayOfTheWeek(jan4) + (AWeekOfYear - 1) * 7 + ADayOfWeek;
end;

function TryEncodeDateDay(const AYear, ADayOfYear: Word; out AValue: TDateTime): Boolean;
begin
  Result := IsValidDateDay(AYear, ADayOfYear);
  if Result then AValue := EncodeDate(AYear, 1, 1) + ADayOfYear - 1;
end;

procedure DecodeDateMonthWeek(const AValue: TDateTime; out AYear, AMonth, AWeekOfMonth, ADayOfWeek: Word);
var d: Word;
begin
  { the Thursday says which month a week belongs to }
  ADayOfWeek := DayOfTheWeek(AValue);
  DecodeDate(IncDay(DateOf(AValue), 4 - Integer(ADayOfWeek)), AYear, AMonth, d);
  AWeekOfMonth := (d - 1) div 7 + 1;
end;

function TryEncodeDateMonthWeek(const AYear, AMonth, AWeekOfMonth, ADayOfWeek: Word; out AValue: TDateTime): Boolean;
var first: TDateTime;
begin
  Result := IsValidDateMonthWeek(AYear, AMonth, AWeekOfMonth, ADayOfWeek);
  if not Result then Exit;
  { from the first Thursday of the month }
  first := EncodeDate(AYear, AMonth, 1);
  AValue := first + (11 - DayOfTheWeek(first)) mod 7 + (AWeekOfMonth - 1) * 7 + Integer(ADayOfWeek) - 4;
end;

function EncodeDateMonthWeek(const AYear, AMonth, AWeekOfMonth, ADayOfWeek: Word): TDateTime;
begin
  if not TryEncodeDateMonthWeek(AYear, AMonth, AWeekOfMonth, ADayOfWeek, Result) then
    InvalidDateMonthWeekError(AYear, AMonth, AWeekOfMonth, ADayOfWeek);
end;

function TryEncodeTimeInterval(Hour, Min, Sec, MSec: Word; out Time: TDateTime): Boolean;
begin
  Result := (Min < 60) and (Sec < 60) and (MSec < 1000);
  if Result then Time := (Int64(Hour) * 3600000 + Int64(Min) * 60000 + Int64(Sec) * 1000 + MSec) / 86400000;
end;

function EncodeTimeInterval(Hour, Minute, Second, MilliSecond: Word): TDateTime;
begin
  if not TryEncodeTimeInterval(Hour, Minute, Second, MilliSecond, Result) then
    raise EConvertError.CreateFmt('%d:%d:%d.%d is not a valid time specification', [Hour, Minute, Second, MilliSecond]);
end;

function TryRecodeDateTime(const AValue: TDateTime; const AYear, AMonth, ADay, AHour, AMinute, ASecond, AMilliSecond: Word; out AResult: TDateTime): Boolean;
var y, m, d, h, n, s, z: Word;
begin
  DecodeDateTime(AValue, y, m, d, h, n, s, z);
  if AYear <> RecodeLeaveFieldAsIs then y := AYear;
  if AMonth <> RecodeLeaveFieldAsIs then m := AMonth;
  if ADay <> RecodeLeaveFieldAsIs then d := ADay;
  if AHour <> RecodeLeaveFieldAsIs then h := AHour;
  if AMinute <> RecodeLeaveFieldAsIs then n := AMinute;
  if ASecond <> RecodeLeaveFieldAsIs then s := ASecond;
  if AMilliSecond <> RecodeLeaveFieldAsIs then z := AMilliSecond;
  Result := TryEncodeDateTime(y, m, d, h, n, s, z, AResult);
end;

function TimeInRange(ATime, AStartTime, AEndTime: TDateTime; AInclusive: Boolean = True): Boolean;
begin
  if AInclusive then
    Result := (CompareTime(AStartTime, ATime) <= 0) and (CompareTime(ATime, AEndTime) <= 0)
  else
    Result := (CompareTime(AStartTime, ATime) < 0) and (CompareTime(ATime, AEndTime) < 0);
end;

function DateInRange(ADate, AStartDate, AEndDate: TDateTime; AInclusive: Boolean = True): Boolean;
begin
  if AInclusive then
    Result := (CompareDate(AStartDate, ADate) <= 0) and (CompareDate(ADate, AEndDate) <= 0)
  else
    Result := (CompareDate(AStartDate, ADate) < 0) and (CompareDate(ADate, AEndDate) < 0);
end;

function NthDayOfWeek(const AValue: TDateTime): Word;
begin
  Result := (DayOf(AValue) - 1) div 7 + 1;
end;

procedure DecodeDayOfWeekInMonth(const AValue: TDateTime; out AYear, AMonth, ANthDayOfWeek, ADayOfWeek: Word);
var d: Word;
begin
  DecodeDate(AValue, AYear, AMonth, d);
  ANthDayOfWeek := (d - 1) div 7 + 1;
  ADayOfWeek := DayOfTheWeek(AValue);
end;

function TryEncodeDayOfWeekInMonth(const AYear, AMonth, ANthDayOfWeek, ADayOfWeek: Word; out AValue: TDateTime): Boolean;
var d: Integer;
begin
  Result := IsValidDateMonthWeek(AYear, AMonth, ANthDayOfWeek, ADayOfWeek);
  if not Result then Exit;
  d := 1 + (7 + ADayOfWeek - DayOfTheWeek(EncodeDate(AYear, AMonth, 1))) mod 7 + (ANthDayOfWeek - 1) * 7;
  Result := d <= DaysInAMonth(AYear, AMonth);
  if Result then AValue := EncodeDate(AYear, AMonth, d);
end;

function EncodeDayOfWeekInMonth(const AYear, AMonth, ANthDayOfWeek, ADayOfWeek: Word): TDateTime;
begin
  if not TryEncodeDayOfWeekInMonth(AYear, AMonth, ANthDayOfWeek, ADayOfWeek, Result) then
    InvalidDayOfWeekInMonthError(AYear, AMonth, ANthDayOfWeek, ADayOfWeek);
end;

function TryJulianDateToDateTime(const AValue: Double; out ADateTime: TDateTime): Boolean;
var x: Double;
begin
  x := AValue - 2415018.5;   { the Julian date of day 0, 1899-12-30 }
  Result := (x >= -693593) and (x < 2958466);   { years 1 to 9999 }
  if Result then ADateTime := FromLinear(x);
end;

function JulianDateToDateTime(const AValue: Double): TDateTime;
begin
  if not TryJulianDateToDateTime(AValue, Result) then
    raise EConvertError.CreateFmt('%f Julian cannot be represented as a DateTime', [AValue]);
end;

function TryModifiedJulianDateToDateTime(const AValue: Double; out ADateTime: TDateTime): Boolean;
begin
  Result := TryJulianDateToDateTime(AValue + 2400000.5, ADateTime);
end;

function ModifiedJulianDateToDateTime(const AValue: Double): TDateTime;
begin
  Result := JulianDateToDateTime(AValue + 2400000.5);
end;

const MacToUnixSeconds = 2082844800;   { 1904-01-01 to 1970-01-01 }

function UnixTimeStampToMac(const AValue: Int64): Int64;
begin
  Result := AValue + MacToUnixSeconds;
end;

function MacTimeStampToUnix(const AValue: Int64): Int64;
begin
  Result := AValue - MacToUnixSeconds;
end;

function DateTimeToMac(const AValue: TDateTime): Int64;
begin
  Result := DateTimeToUnix(AValue) + MacToUnixSeconds;
end;

function MacToDateTime(const AValue: Int64): TDateTime;
begin
  Result := UnixToDateTime(AValue - MacToUnixSeconds);
end;

function DateTimeToDosDateTime(const AValue: TDateTime): LongInt;
var y, m, d, h, n, s, z: Word;
begin
  DecodeDateTime(AValue, y, m, d, h, n, s, z);
  if (y < 1980) or (y > 2107) then Exit(0);
  Result := LongInt((LongWord(y - 1980) shl 25) or (LongWord(m) shl 21) or (LongWord(d) shl 16) or
                    (LongWord(h) shl 11) or (LongWord(n) shl 5) or (s div 2));
end;

function DosDateTimeToDateTime(AValue: LongInt): TDateTime;
var v: LongWord;
begin
  v := LongWord(AValue);
  Result := EncodeDateTime((v shr 25) + 1980, (v shr 21) and 15, (v shr 16) and 31,
                           (v shr 11) and 31, (v shr 5) and 63, (v and 31) * 2, 0);
end;

function UniversalTimeToLocal(UT: TDateTime; TZOffset: Integer): TDateTime;
begin
  Result := IncMinute(UT, TZOffset);
end;

function UniversalTimeToLocal(UT: TDateTime): TDateTime;
begin
  Result := IncMinute(UT, -GetLocalTimeOffset);
end;

function LocalTimeToUniversal(LT: TDateTime; TZOffset: Integer): TDateTime;
begin
  Result := IncMinute(LT, -TZOffset);
end;

function LocalTimeToUniversal(LT: TDateTime): TDateTime;
begin
  Result := IncMinute(LT, GetLocalTimeOffset);
end;

{ --- ISO 8601 --- }

function Compose(d, t: TDateTime): TDateTime;
begin
  if d < 0 then Result := d - t else Result := d + t;   { see EncodeDateTime }
end;

{ `n` digits at s[p]; steps p past them }
function IsoNum(const s: string; var p: Integer; n: Integer; out v: Word): Boolean;
var i: Integer;
begin
  v := 0;
  Result := p + n - 1 <= Length(s);
  if not Result then Exit;
  for i := p to p + n - 1 do
  begin
    if (s[i] < '0') or (s[i] > '9') then Exit(False);
    v := v * 10 + Ord(s[i]) - 48;
  end;
  p := p + n;
end;

function IsoSep(const s: string; var p: Integer; c: Char): Boolean;
begin
  Result := (p <= Length(s)) and (s[p] = c);
  if Result then Inc(p);
end;

function TryISOStrToDate(const aString: string; out outDate: TDateTime): Boolean;
var p: Integer; y, m, d: Word; dash: Boolean;
begin
  p := 1;
  outDate := 0;
  Result := IsoNum(aString, p, 4, y);
  if not Result then Exit;
  dash := IsoSep(aString, p, '-');
  Result := IsoNum(aString, p, 2, m) and (IsoSep(aString, p, '-') = dash) and
            IsoNum(aString, p, 2, d) and (p > Length(aString)) and TryEncodeDate(y, m, d, outDate);
end;

{ hh, hhnn, hhnnss and the same with colons, then .zzz }
function TryISOStrToTime(const aString: string; out outTime: TDateTime): Boolean;
var p: Integer; h, n, s, z: Word; colon: Boolean;
begin
  p := 1;
  n := 0; s := 0; z := 0;
  outTime := 0;
  Result := IsoNum(aString, p, 2, h);
  if Result and (p <= Length(aString)) then
  begin
    colon := IsoSep(aString, p, ':');
    Result := IsoNum(aString, p, 2, n);
    if Result and (p <= Length(aString)) then
    begin
      Result := (IsoSep(aString, p, ':') = colon) and IsoNum(aString, p, 2, s);
      if Result and (p <= Length(aString)) then
        Result := IsoSep(aString, p, '.') and IsoNum(aString, p, 3, z) and (p > Length(aString));
    end;
  end;
  if Result then Result := TryEncodeTime(h, n, s, z, outTime);
end;

function TryISOTZStrToTZOffset(const TZ: string; out TZOffset: Integer): Boolean;
var p: Integer; h, m: Word; colon: Boolean;
begin
  TZOffset := 0;
  if (TZ = '') or (TZ = 'Z') then Exit(True);
  if (TZ[1] <> '+') and (TZ[1] <> '-') then Exit(False);
  p := 2;
  m := 0;
  Result := IsoNum(TZ, p, 2, h);
  if Result and (p <= Length(TZ)) then
  begin
    colon := IsoSep(TZ, p, ':');
    Result := IsoNum(TZ, p, 2, m) and (p > Length(TZ));
  end;
  if not Result then Exit;
  TZOffset := Integer(h) * 60 + m;
  if TZ[1] = '+' then TZOffset := -TZOffset;
end;

function IsoSplit(const s: string; out dt: TDateTime; out offs: Integer): Boolean;
var t, z: Integer; d, h: TDateTime;
begin
  dt := 0;
  offs := 0;
  t := Pos('T', s);
  if t = 0 then t := Pos(' ', s);
  if t = 0 then Exit(False);
  z := t + 1;
  while (z <= Length(s)) and (s[z] <> 'Z') and (s[z] <> '+') and (s[z] <> '-') do Inc(z);
  Result := TryISOStrToDate(Copy(s, 1, t - 1), d) and TryISOStrToTime(Copy(s, t + 1, z - t - 1), h) and
            TryISOTZStrToTZOffset(Copy(s, z, Length(s)), offs);
  if Result then dt := Compose(d, h);
end;

function TryISOStrToDateTime(const aString: string; out outDateTime: TDateTime): Boolean;
var offs: Integer;
begin
  Result := IsoSplit(aString, outDateTime, offs);
end;

function DateToISO8601(const ADate: TDateTime; AInputIsUTC: Boolean = True): string;
var offs: Integer; sign: string;
begin
  Result := FormatDateTime('yyyy-mm-dd"T"hh":"nn":"ss"."zzz', ADate);
  if AInputIsUTC then Exit(Result + 'Z');
  offs := -GetLocalTimeOffset;
  sign := '+';
  if offs < 0 then begin sign := '-'; offs := -offs; end;
  Result := Result + Format('%s%.2d:%.2d', [sign, offs div 60, offs mod 60]);
end;

function TryISO8601ToDate(const DateString: string; out ADateTime: TDateTime; ReturnUTC: Boolean = True): Boolean;
var offs: Integer;
begin
  Result := IsoSplit(DateString, ADateTime, offs);
  if not Result then Exit;
  ADateTime := IncMinute(ADateTime, offs);
  if not ReturnUTC then ADateTime := UniversalTimeToLocal(ADateTime);
end;

function ISO8601ToDate(const DateString: string; ReturnUTC: Boolean = True): TDateTime;
begin
  if not TryISO8601ToDate(DateString, Result, ReturnUTC) then
    raise EConvertError.CreateFmt('Invalid date/timestamp : "%s"', [DateString]);
end;

function ISO8601ToDateDef(const DateString: string; aDefault: TDateTime; ReturnUTC: Boolean = True): TDateTime;
begin
  if not TryISO8601ToDate(DateString, Result, ReturnUTC) then Result := aDefault;
end;

function ISO8601ToDateDef(const DateString: string; ReturnUTC: Boolean; aDefault: TDateTime): TDateTime;
begin
  if not TryISO8601ToDate(DateString, Result, ReturnUTC) then Result := aDefault;
end;

{ --- ScanDateTime --- }

function ScanDateTime(const Pattern, s: string; const fmt: TFormatSettings; startpos: Integer = 1): TDateTime;
var pat: string; i, sp, run, y, m, d, h, n, sec, z, j: Integer; c: Char; pm, am, afterH: Boolean;

  procedure Fail(const why: string);
  begin
    raise EConvertError.CreateFmt('%s at pattern position %d, string position %d.', [why, i, sp]);
  end;

  procedure MatchChar(want: Char);
  begin
    if (sp > Length(s)) or (s[sp] <> want) then
      if sp > Length(s) then Fail('Mismatch char "" <> "' + want + '"')
      else Fail('Mismatch char "' + s[sp] + '" <> "' + want + '"');
    Inc(sp);
  end;

  function Num(maxDigits: Integer): Integer;
  var k: Integer;
  begin
    k := 0;
    Num := 0;
    while (sp <= Length(s)) and (k < maxDigits) and (s[sp] >= '0') and (s[sp] <= '9') do
    begin
      Num := Num * 10 + Ord(s[sp]) - 48;
      Inc(sp);
      Inc(k);
    end;
    if k = 0 then Fail('Expected a number');
  end;

  function TakeText(const t: string): Boolean;
  begin
    TakeText := (t <> '') and SameText(Copy(s, sp, Length(t)), t);
    if TakeText then sp := sp + Length(t);
  end;

  function Pick(names: Integer): Integer;   { 1/2 short/long month, 3/4 short/long day }
  var k, last: Integer; t: string;
  begin
    if names <= 2 then last := 12 else last := 7;
    for k := 1 to last do
    begin
      case names of
        1: t := fmt.ShortMonthNames[k];
        2: t := fmt.LongMonthNames[k];
        3: t := fmt.ShortDayNames[k];
      else t := fmt.LongDayNames[k];
      end;
      if TakeText(t) then begin Pick := k; Exit; end;
    end;
    Pick := 0;
    Fail('Unknown name');
  end;

  { the codes that stand for a whole format of the settings }
  function Expand(const p: string): string;
  var k, q: Integer; quote: Char; ch: Char;
  begin
    Expand := '';
    k := 1;
    quote := #0;
    while k <= Length(p) do
    begin
      ch := p[k];
      if quote <> #0 then begin if ch = quote then quote := #0; end
      else if (ch = '"') or (ch = '''') then quote := ch;
      q := k;
      while (q < Length(p)) and (p[q + 1] = ch) do Inc(q);
      if (quote = #0) and ((ch = 'c') or (ch = 'C')) then
        Expand := Expand + fmt.ShortDateFormat + ' ' + fmt.LongTimeFormat
      else if (quote = #0) and ((ch = 't') or (ch = 'T')) then
      begin
        if q = k then Expand := Expand + fmt.ShortTimeFormat else Expand := Expand + fmt.LongTimeFormat;
      end
      else if (quote = #0) and ((ch = 'd') or (ch = 'D')) and (q - k >= 4) then
      begin
        if q - k = 4 then Expand := Expand + fmt.ShortDateFormat else Expand := Expand + fmt.LongDateFormat;
      end
      else begin
        if (ch = '"') or (ch = '''') then q := k;
        Expand := Expand + Copy(p, k, q - k + 1);
      end;
      k := q + 1;
    end;
  end;

begin
  pat := Expand(Pattern);
  y := 0; m := 0; d := 0; h := 0; n := 0; sec := 0; z := 0;
  pm := False; am := False; afterH := False;
  i := 1;
  sp := startpos;
  while i <= Length(pat) do
  begin
    c := LowerCase(pat[i]);
    run := 1;
    while (i + run <= Length(pat)) and (LowerCase(pat[i + run]) = c) do Inc(run);
    case c of
      'y': if run <= 2 then
           begin
             y := Num(2);
             j := YearOf(Now) - fmt.TwoDigitYearCenturyWindow;
             y := y + j div 100 * 100;
             if (fmt.TwoDigitYearCenturyWindow > 0) and (y < j) then y := y + 100;
           end
           else y := Num(4);
      'm': if afterH then n := Num(2)
           else if run <= 2 then m := Num(2)
           else if run = 3 then m := Pick(1)
           else m := Pick(2);
      'd': if run <= 2 then d := Num(2)
           else if run = 3 then Pick(3)
           else Pick(4);
      'h': h := Num(2);
      'n': n := Num(2);
      's': sec := Num(2);
      'z': z := Num(3);
      'a': begin
             if SameText(Copy(pat, i, 5), 'am/pm') then
             begin
               run := 5;
               if TakeText('pm') then pm := True
               else if TakeText('am') then am := True
               else Fail('Expected am or pm');
             end
             else if SameText(Copy(pat, i, 3), 'a/p') then
             begin
               run := 3;
               if TakeText('p') then pm := True
               else if TakeText('a') then am := True
               else Fail('Expected a or p');
             end
             else if SameText(Copy(pat, i, 4), 'ampm') then
             begin
               run := 4;
               if TakeText(fmt.TimePMString) then pm := True
               else if TakeText(fmt.TimeAMString) then am := True
               else Fail('Expected am or pm');
             end
             else begin run := 1; MatchChar(pat[i]); end;
           end;
      '/': begin run := 1; MatchChar(fmt.DateSeparator); end;
      ':': begin run := 1; MatchChar(fmt.TimeSeparator); end;
      '"', '''':
           begin
             run := 1;
             while (i + run <= Length(pat)) and (pat[i + run] <> pat[i]) do
             begin
               MatchChar(pat[i + run]);
               Inc(run);
             end;
             Inc(run);
           end;
      ' ', #9:   { a blank matches any run of blanks }
           while (sp <= Length(s)) and ((s[sp] = ' ') or (s[sp] = #9)) do Inc(sp);
    else
      run := 1;
      MatchChar(pat[i]);
    end;
    if c = 'h' then afterH := True
    else if (c >= 'a') and (c <= 'z') then afterH := False;
    i := i + run;
  end;
  if pm and (h < 12) then h := h + 12
  else if am and (h = 12) then h := 0;
  Result := 0;
  if (y > 0) and (m > 0) and (d > 0) then Result := EncodeDate(y, m, d);
  Result := Compose(Result, EncodeTime(h, n, sec, z));
end;

function ScanDateTime(const Pattern, s: string; startpos: Integer = 1): TDateTime;
begin
  Result := ScanDateTime(Pattern, s, DefaultFormatSettings, startpos);
end;

end.
