{ regexpr: matches }
{$mode objfpc}{$H+}
uses regexpr, SysUtils, Classes;
var r: TRegExpr; l: TStringList;
begin
  r := TRegExpr.Create; r.Expression := '(\w+)@(\w+)\.com'; if r.Exec('mail bob@site.com and al@x.com') then repeat WriteLn(r.Match[0], r.MatchPos[1], r.MatchLen[2], r.SubExprMatchCount); until not r.ExecNext;
  WriteLn(ReplaceRegExpr('a+', 'caaandaab', 'X')); WriteLn(r.Replace('q bob@site.com', '$2 at $1', True)); l := TStringList.Create; SplitRegExpr('[,;]\s*', 'a, b;c', l); WriteLn(l.CommaText); WriteLn(ExecRegExpr('^\d{2,3}$', '123'), ExecRegExpr('^\d{2,3}$', '1234')); r.Expression := '(?i)HE(l+)o'; WriteLn(r.Exec('say hello'), r.Match[1]); r.ModifierI := False; r.Expression := '^(a|b)*?c'; WriteLn(r.Exec('ababc')); r.Expression := '(a'; try r.Exec('a'); except on e: ERegExpr do WriteLn(e.Message, e.ErrorCode); end;
end.
