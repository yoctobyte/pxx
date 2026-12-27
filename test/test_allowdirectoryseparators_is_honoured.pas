{ ExtractFilePath and its kin; ComposeDateTime }
{$mode objfpc}{$H+}
uses SysUtils;
var o: set of Char;
begin o := AllowDirectorySeparators; WriteLn('\' in o); WriteLn(ExtractFilePath('a\b/c\d')); AllowDirectorySeparators := ['/']; WriteLn(ExtractFilePath('a\b/c\d'), ' ', ExtractFileName('a\b/c\d')); AllowDirectorySeparators := o; WriteLn(ExtractFileName('a\b/c\d'), ' ', ExtractFileDir('x\y'), ' ', ExtractFileExt('a.b\c'), ChangeFileExt('a.b\c', '.x'), ' ', ExtractFileDrive('c:\x'), IncludeTrailingPathDelimiter('a\'));
WriteLn(FormatDateTime('yyyy-mm-dd hh:nn:ss', ComposeDateTime(EncodeDate(2020, 1, 2), EncodeTime(3, 4, 5, 0)))); WriteLn(ComposeDateTime(-2, 0.25):0:3); end.
