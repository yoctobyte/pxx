{ Everyday program. }
{$mode objfpc}{$H+}
uses SysUtils, Classes, StrUtils;
type
  TLexKind = (lkEof, lkIdent, lkNum, lkStr, lkSym);
  TLexKinds = set of TLexKind;
  TToken = record Kind: TLexKind; Text: string; Line, Col: Integer; end;
  TLexer = class
  private FS: string; FP, FLine, FBol: Integer; FTok: TToken; function Peek(o: Integer = 0): Char; inline; procedure Skip;
  public constructor Create(const s: string); procedure Next; function Accept(k: TLexKind; const t: string = ''): Boolean; procedure Expect(k: TLexKinds; const what: string); property Tok: TToken read FTok; end;
  ELex = class(Exception);
const KindNames: array[TLexKind] of string = ('eof', 'ident', 'num', 'str', 'sym');
constructor TLexer.Create(const s: string); begin FS := s; FP := 1; FLine := 1; FBol := 0; Next; end;
function TLexer.Peek(o: Integer): Char; begin if FP + o <= Length(FS) then Result := FS[FP + o] else Result := #0; end;
procedure TLexer.Skip; begin
  while True do case Peek of ' ', #9: Inc(FP); #10: begin Inc(FP); Inc(FLine); FBol := FP - 1; end; '/': if Peek(1) = '/' then while not (Peek in [#0, #10]) do Inc(FP) else Exit; else Exit; end; end;
procedure TLexer.Next; var b: Integer; begin
  Skip; b := FP; FTok.Line := FLine; FTok.Col := FP - FBol;
  case Peek of
    #0: FTok.Kind := lkEof;
    'a'..'z', 'A'..'Z', '_': begin FTok.Kind := lkIdent; while Peek in ['a'..'z', 'A'..'Z', '_', '0'..'9'] do Inc(FP); end;
    '0'..'9': begin FTok.Kind := lkNum; repeat Inc(FP) until not (Peek in ['0'..'9', '.']); end;
    '"': begin FTok.Kind := lkStr; FTok.Text := ''; Inc(FP); while Peek <> '"' do begin if Peek = #0 then raise ELex.CreateFmt('open string at %d:%d', [FTok.Line, FTok.Col]); if Peek = '\' then Inc(FP); FTok.Text += Peek; Inc(FP); end; Inc(FP); Exit; end;
  else FTok.Kind := lkSym; Inc(FP); if (FS[b] in [':', '<', '>']) and (Peek = '=') then Inc(FP); end;
  FTok.Text := Copy(FS, b, FP - b); end;
function TLexer.Accept(k: TLexKind; const t: string): Boolean; begin Result := (FTok.Kind = k) and ((t = '') or AnsiSameText(t, FTok.Text)); if Result then Next; end;
procedure TLexer.Expect(k: TLexKinds; const what: string); var i: TLexKind; s: string; begin if FTok.Kind in k then Exit; s := ''; for i in k do s := s + IfThen(s <> '', '|') + KindNames[i]; raise ELex.Create(Format('%d:%d: %s: want %s got %s', [FTok.Line, FTok.Col, what, s, KindNames[FTok.Kind]])); end;
var L: TLexer; src: string;
begin
  for src in TStringArray.Create('x := y1 + 3.25 // c'#10'  "a\"b" <= END', 'if "open', 'set 5'#10#10' ;') do
  begin
    L := nil;
    try
      try
        L := TLexer.Create(src);
        while not L.Accept(lkEof) do begin with L.Tok do Write(KindNames[Kind], ':', Text, '@', Line, ':', Col, ' '); if L.Accept(lkIdent, 'SET') then L.Expect([lkIdent, lkStr], 'after set') else if L.Tok.Text = 'END' then begin Write('END '); L.Next; end else L.Next; end; WriteLn;
      except on e: ELex do WriteLn('E ', e.Message); end;
    finally L.Free; end;
  end;
end.
