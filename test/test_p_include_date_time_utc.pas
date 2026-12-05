{ {$I %DATE%} and {$I %TIME%} expand to the build date and time in UTC, as
  fpc's YYYY/MM/DD and HH:MM:SS (fpc's are local time; UTC is the owner's
  choice). SOURCE_DATE_EPOCH wins when set; the rows pin it, so the output
  is stable. feature-p-date-and-time-include-macros-in-utc }
program DateTimeUtc;
const
  BuildDate = {$I %DATE%};
  BuildTime = {$I %TIME%};
begin
  WriteLn(BuildDate, ' ', BuildTime);
  WriteLn(Length(BuildDate), ' ', Length(BuildTime));
end.
