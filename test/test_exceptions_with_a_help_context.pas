{ CreateHelp and its three forms. }
{$mode objfpc}{$H+}
uses SysUtils;
resourcestring SBad = 'bad %d';
begin
  try raise Exception.CreateHelp('h', 5); except on e: Exception do WriteLn(e.Message, ' ', e.HelpContext); end;
  try raise EConvertError.CreateFmtHelp('n=%d', [3], 6); except on e: Exception do WriteLn(e.ClassName, ' ', e.Message, ' ', e.HelpContext); end;
  try raise Exception.CreateResHelp(@SBad, 7); except on e: Exception do WriteLn(e.Message, ' ', e.HelpContext); end;
  try raise Exception.CreateResFmtHelp(@SBad, [9], 8); except on e: Exception do WriteLn(e.Message, ' ', e.HelpContext); end;
end.
