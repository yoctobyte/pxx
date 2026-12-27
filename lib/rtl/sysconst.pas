{ SPDX-License-Identifier: Zlib }
unit SysConst;
{ The message texts of the runtime errors, under the names of FPC's SysConst.
  The names programs use; the ones about variant arrays, custom variants and
  thread or string managers are not here. SysUtils does not read them. }

{$mode objfpc}{$H+}

interface

resourcestring
  SAbortError = 'Operation aborted';
  SAbstractError = 'Abstract method called';
  SAccessDenied = 'Access denied';
  SAccessViolation = 'Access violation';
  SArgumentMissing = 'Missing argument in format "%s"';
  SAssertError = '%s (%s, line %d)';
  SAssertionFailed = 'Assertion failed';
  SBusError = 'Bus error or misaligned data access';
  SCannotCreateEmptyDir = 'Cannot create empty directory';
  SControlC = 'Control-C hit';
  SDiskFull = 'Disk Full';
  SDivByZero = 'Division by zero';
  SEndOfFile = 'Read past end of file';
  SExternalException = 'External exception %x';
  SFileNotAssigned = 'File not assigned';
  SFileNotFound = 'File not found';
  SFileNotOpen = 'File not open';
  SFileNotOpenForInput = 'File not open for input';
  SFileNotOpenForOutput = 'File not open for output';
  SInvalidFileName = 'Invalid filename';
  SIntOverflow = 'Arithmetic overflow';
  SIntfCastError = 'Interface not supported';
  SInvalidArgIndex = 'Invalid argument index in format "%s"';
  SInvalidBoolean = '"%s" is not a valid boolean.';
  SInvalidCast = 'Invalid type cast';
  SInvalidCurrency = 'Invalid currency: "%s"';
  SInvalidDateTime = '"%s" is not a valid date/time value.';
  SInvalidDrive = 'Invalid drive specified';
  SInvalidFileHandle = 'Invalid file handle';
  SInvalidFloat = '"%s" is an invalid float';
  SInvalidFormat = 'Invalid format specifier : "%s"';
  SInvalidGUID = '"%s" is not a valid GUID value';
  SInvalidInput = 'Invalid input';
  SInvalidInteger = '"%s" is an invalid integer';
  SInvalidOp = 'Invalid floating point operation';
  SInvalidPointer = 'Invalid pointer operation';
  SInvalidVarCast = 'Invalid variant type cast';
  SInvalidVarOp = 'Invalid variant operation';
  SListCapacityError = 'List capacity (%d) exceeded.';
  SListIndexError = 'List index (%d) out of bounds';
  SNoError = 'No error.';
  SOSError = 'System error, (OS Code %d):' + LineEnding + '%s';
  SOutOfMemory = 'Out of memory';
  SOverflow = 'Floating point overflow';
  SParamIsNegative = 'Parameter "%s" cannot be negative.';
  SPrivilege = 'Privileged instruction';
  SRangeError = 'Range check error';
  SStackOverflow = 'Stack overflow';
  SThreadError = 'Thread error';
  STooManyOpenFiles = 'Too many open files';
  SUnderflow = 'Floating point underflow';
  SUnkOSError = 'An operating system call failed.';
  SUnknown = 'Unknown run-time error code: ';
  SUnknownErrorCode = 'Unknown error code: %d';
  SUnKnownRunTimeError = 'Unknown Run-Time error : %3.3d';
  SZeroDivide = 'Floating point division by zero';

  SShortMonthNameJan = 'Jan'; SShortMonthNameFeb = 'Feb'; SShortMonthNameMar = 'Mar';
  SShortMonthNameApr = 'Apr'; SShortMonthNameMay = 'May'; SShortMonthNameJun = 'Jun';
  SShortMonthNameJul = 'Jul'; SShortMonthNameAug = 'Aug'; SShortMonthNameSep = 'Sep';
  SShortMonthNameOct = 'Oct'; SShortMonthNameNov = 'Nov'; SShortMonthNameDec = 'Dec';
  SLongMonthNameJan = 'January'; SLongMonthNameFeb = 'February'; SLongMonthNameMar = 'March';
  SLongMonthNameApr = 'April'; SLongMonthNameMay = 'May'; SLongMonthNameJun = 'June';
  SLongMonthNameJul = 'July'; SLongMonthNameAug = 'August'; SLongMonthNameSep = 'September';
  SLongMonthNameOct = 'October'; SLongMonthNameNov = 'November'; SLongMonthNameDec = 'December';
  SShortDayNameMon = 'Mon'; SShortDayNameTue = 'Tue'; SShortDayNameWed = 'Wed';
  SShortDayNameThu = 'Thu'; SShortDayNameFri = 'Fri'; SShortDayNameSat = 'Sat';
  SShortDayNameSun = 'Sun';
  SLongDayNameMon = 'Monday'; SLongDayNameTue = 'Tuesday'; SLongDayNameWed = 'Wednesday';
  SLongDayNameThu = 'Thursday'; SLongDayNameFri = 'Friday'; SLongDayNameSat = 'Saturday';
  SLongDayNameSun = 'Sunday';

implementation

end.
