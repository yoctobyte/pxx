{ fpTemplate }
{$mode objfpc}{$H+}
uses Classes, SysUtils, fpTemplate;
type TH = class
  procedure G(Sender: TObject; const ParamName: string; out AValue: string);
  procedure R(Sender: TObject; const TagString: string; TagParams: TStringList; out ReplaceText: string);
end;
procedure TH.G(Sender: TObject; const ParamName: string; out AValue: string); begin AValue := '<' + ParamName + '>'; if ParamName = 'none' then AValue := ''; end;
procedure TH.R(Sender: TObject; const TagString: string; TagParams: TStringList; out ReplaceText: string);
begin ReplaceText := '<' + TagString + '|' + TagParams.CommaText + '|' + TagParams.Values['p1'] + '>'; end;
var h: TH; t: TTemplateParser; f: TFPTemplate; a, b: TStringList; m, n: TStringStream;
procedure P(const s: string); begin try WriteLn('[', s, '] -> [', t.ParseString(s), ']'); except on e: Exception do WriteLn('[', s, '] ', e.ClassName, ' ', e.Message); end; end;
begin
  h := TH.Create; t := TTemplateParser.Create;
  WriteLn(t.StartDelimiter, t.EndDelimiter, t.ParamStartDelimiter, t.ParamEndDelimiter, t.ParamValueSeparator, t.Recursive, t.AllowTagParams, MaxParseDepth);
  t.Values['name'] := 'World'; t.Values['x'] := '{name}!'; t.Values['loop'] := '{loop}'; WriteLn(t.ValueCount, t.NamesByIndex[0], t.ValuesByIndex[1], t.Values['NAME'], '|', t.Values['no'], '|');
  P('Hello {name}'); P('{x}'); P('{none}{a b}'); P('{name'); P('name}'); P(''); P('{}'); P('{{name}}'); P('a{name}b{name}c'); P('{ name }'); P('{NAME}');
  t.OnGetParam := @h.G; P('{none}{other}{name}');
  t.Recursive := True; P('{x}'); P('{loop}');
  t.Recursive := False; t.StartDelimiter := '<#'; t.EndDelimiter := '>'; P('a <#name> {x} <#x> <# <#name'); 
  t.OnReplaceTag := @h.R; t.AllowTagParams := True; P('<#tag>'); P('<#tag [-p1=v1-] [-p2=v 2-]>x'); P('<#tag[-p1-]>'); P('<#  tag  >'); P('<#tag [-p1=a<#in>b-]>'); P('<#tag [-p1=a>b-]>q'); P('<#name>');
  t.ParamStartDelimiter := ' '; t.ParamValueSeparator := '="'; t.ParamEndDelimiter := '"'; P('<#tag p1="one" p2="two 2">.'); P('<#tag p1="one"  p2="a=b">.'); P('<#tag p1=one>');
  t.Clear; WriteLn(t.ValueCount);
  t.AllowTagParams := False; t.OnGetParam := nil; P('<#gone>k');
  t.Values['v'] := '1'; a := TStringList.Create; b := TStringList.Create; a.Add('l1 <#v>'); a.Add('l2'); t.ParseStrings(a, b); Write(b.Text);
  m := TStringStream.Create('s <#v> t'); n := TStringStream.Create(''); WriteLn(t.ParseStream(m, n), n.DataString); 
  a.SaveToFile('test_fptemplate_tmp.txt'); t.ParseFiles('test_fptemplate_tmp.txt', 'test_fptemplate_tmp2.txt'); b.LoadFromFile('test_fptemplate_tmp2.txt'); Write(b.Text);
  t.Free;
  f := TFPTemplate.Create; WriteLn('[', f.StartDelimiter, '][', f.ParamValueSeparator, ']', f.HasContent); f.Template := 'T {q}'; f.OnGetParam := @h.G; WriteLn(f.HasContent, f.GetContent);
  f.Template := ''; f.FileName := 'test_fptemplate_tmp.txt'; f.StartDelimiter := '<#'; f.EndDelimiter := '>'; WriteLn(f.HasContent, f.GetContent);
  f.FileName := 'none.txt'; try WriteLn(f.GetContent); except on e: Exception do WriteLn(e.ClassName); end; f.Free;
  DeleteFile('test_fptemplate_tmp.txt'); DeleteFile('test_fptemplate_tmp2.txt');
end.
