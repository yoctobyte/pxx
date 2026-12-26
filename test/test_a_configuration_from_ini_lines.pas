{ Everyday program. }
{$mode delphi}{$H+}
uses SysUtils, Classes, IniFiles, StrUtils;
type
  TOption = (oVerbose, oForce, oDry); TOptions = set of TOption;
  TConfig = class private FIni: TMemIniFile; FOpts: TOptions; function GetS(const sec, key: string): string; procedure SetS(const sec, key, v: string); public constructor Create(const lines: array of string); destructor Destroy; override; property Value[const sec, key: string]: string read GetS write SetS; default; property Opts: TOptions read FOpts write FOpts; procedure Apply(const args: array of string); function Dump: string; end;
constructor TConfig.Create(const lines: array of string); var l: TStringList; s: string; begin FIni := TMemIniFile.Create(''); l := TStringList.Create; try for s in lines do l.Add(s); FIni.SetStrings(l); finally l.Free; end; end;
destructor TConfig.Destroy; begin FIni.Free; inherited; end;
function TConfig.GetS(const sec, key: string): string; begin Result := FIni.ReadString(sec, key, '<none>'); end; procedure TConfig.SetS(const sec, key, v: string); begin FIni.WriteString(sec, key, v); end;
procedure TConfig.Apply(const args: array of string); const Names: array[TOption] of string = ('verbose', 'force', 'dry-run'); var a, k: string; o: TOption; p: Integer; hit: Boolean; begin
  for a in args do begin if not StartsText('--', a) then begin WriteLn('file ', a); Continue; end; k := Copy(a, 3, MaxInt); p := Pos('=', k); if p > 0 then begin Self[ExtractWord(1, k, ['.', '=']), ExtractWord(2, k, ['.', '='])] := Copy(k, p + 1, Length(k)); Continue; end;
    hit := False; for o := Low(o) to High(o) do if AnsiSameText(Names[o], k) then begin Include(FOpts, o); hit := True; Break; end; if not hit then WriteLn('unknown ', k.QuotedString); end; end;
function TConfig.Dump: string; var ss, ks: TStringList; s, k: string; begin Result := ''; ss := TStringList.Create; ks := TStringList.Create; try FIni.ReadSections(ss); for s in ss do begin FIni.ReadSection(s, ks); for k in ks do Result := Result + s + '.' + k + '=' + FIni.ReadString(s, k, '') + ';'; end; finally ks.Free; ss.Free; end; end;
var c: TConfig;
begin
  c := TConfig.Create(['[net]', 'host = example', 'port=80', '; note', '[ui]', 'dark=1']); c.Apply(['--force', 'a.txt', '--net.port=8080', '--DRY-RUN', '--what', '--ui.font=mono 9']);
  WriteLn(c.Dump); WriteLn(c['net', 'host'], c['net', 'nope'], ' ', oForce in c.Opts, oVerbose in c.Opts, ' ', c.Opts = [oForce, oDry], ' ', c.Opts - [oDry] = [oForce]); with c.FIni do WriteLn(ReadInteger('net', 'port', 1) + 1, ReadBool('ui', 'dark', False), SectionExists('zz'), ValueExists('ui', 'font')); c.Free;
end.
