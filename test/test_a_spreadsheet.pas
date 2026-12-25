{ Everyday program: formulas, dependencies, cycles. }
{$mode objfpc}{$H+}
uses SysUtils, Classes, Math;
type
  TCellKind = (ckEmpty, ckNumber, ckText, ckFormula, ckError);
  TCell = class Raw: string; Kind: TCellKind; Value: Double; Busy: Boolean; end;
  TSheet = class
  strict private type TRow = array of TCell;
  strict private FRows: array of TRow; FW, FH: Integer; FExpr: PChar;
    function GetCell(c, r: Integer): TCell; function GetText(const ref: string): string; procedure SetText(const ref, v: string);
    function Sum: Double; function Prod: Double; function Atom: Double; class procedure Split(const ref: string; out c, r: Integer); static;
    function EvalCell(c, r: Integer): Double;
  public const MaxCols = 26;
    constructor Create(w, h: Integer); destructor Destroy; override; procedure Dump(s: TStrings);
    property Cells[c, r: Integer]: TCell read GetCell; property Text[const ref: string]: string read GetText write SetText; default; property Width: Integer read FW; property Height: Integer read FH;
  end;
  ECycle = class(Exception) end; EExpr = class(Exception) Pos: Integer; constructor CreateAt(const m: string; p: Integer); end;
constructor EExpr.CreateAt(const m: string; p: Integer); begin inherited CreateFmt('%s@%d', [m, p]); Pos := p; end;
constructor TSheet.Create(w, h: Integer); var r, c: Integer; begin if not InRange(w, 1, MaxCols) then raise ERangeError.Create('width'); FW := w; FH := h; SetLength(FRows, h); for r := 0 to h - 1 do begin SetLength(FRows[r], w); for c := Low(FRows[r]) to High(FRows[r]) do FRows[r][c] := TCell.Create; end; end;
destructor TSheet.Destroy; var row: TRow; c: TCell; begin for row in FRows do for c in row do c.Free; inherited Destroy; end;
class procedure TSheet.Split(const ref: string; out c, r: Integer); begin c := Ord(UpCase(ref[1])) - Ord('A'); if not TryStrToInt(Copy(ref, 2, MaxInt), r) then raise EExpr.CreateAt('ref ' + ref, 2); Dec(r); end;
function TSheet.GetCell(c, r: Integer): TCell; begin if (c < 0) or (r < 0) or (c >= FW) or (r >= FH) then raise ERangeError.CreateFmt('no cell %s%d', [Chr(Ord('A') + c), r + 1]); Result := FRows[r, c]; end;
procedure TSheet.SetText(const ref, v: string); var c, r, code: Integer; begin Split(ref, c, r); with Cells[c, r] do begin Raw := v; Value := 0; if v = '' then Kind := ckEmpty else if v[1] = '=' then Kind := ckFormula else begin Val(v, Value, code); if code = 0 then Kind := ckNumber else Kind := ckText; end; end; end;
function TSheet.Atom: Double; var s: string; c, r, c2, r2, i, j: Integer; begin while FExpr^ = ' ' do Inc(FExpr); case FExpr^ of '(': begin Inc(FExpr); Result := Sum; if FExpr^ <> ')' then raise EExpr.CreateAt('")"', 0); Inc(FExpr); end; '-': begin Inc(FExpr); Result := -Atom; end; '0'..'9': begin s := ''; while FExpr^ in ['0'..'9', '.'] do begin s := s + FExpr^; Inc(FExpr); end; Result := StrToFloat(s); end; 'A'..'Z': begin s := ''; while FExpr^ in ['A'..'Z', '0'..'9'] do begin s += FExpr^; Inc(FExpr); end; if FExpr^ = '(' then begin Inc(FExpr); i := Pos(':', string(FExpr)); j := Pos(')', string(FExpr)); if (i = 0) or (j < i) then raise EExpr.CreateAt('range', i); Split(Copy(string(FExpr), 1, i - 1), c, r); Split(Copy(string(FExpr), i + 1, j - i - 1), c2, r2); Inc(FExpr, j); case s of 'SUM': begin Result := 0; for i := r to r2 do for j := c to c2 do Result += EvalCell(j, i); end; 'MAX': begin Result := NegInfinity; for i := r to r2 do for j := c to c2 do Result := Max(Result, EvalCell(j, i)); end; else raise EExpr.CreateAt('func ' + s, 0); end; end else begin Split(s, c, r); Result := EvalCell(c, r); end; end; else raise EExpr.CreateAt('char ' + FExpr^, 1); end; end;
function TSheet.Prod: Double; var d: Double; begin Result := Atom; while FExpr^ in ['*', '/'] do begin Inc(FExpr); if FExpr[-1] = '*' then Result *= Atom else begin d := Atom; if IsZero(d) then raise EDivByZero.Create('div0'); Result /= d; end; end; end;
function TSheet.Sum: Double; begin Result := Prod; while FExpr^ in ['+', '-'] do case FExpr^ of '+': begin Inc(FExpr); Result := Result + Prod; end; '-': begin Inc(FExpr); Result := Result - Prod; end; end; end;
function TSheet.EvalCell(c, r: Integer): Double; var cell: TCell; save: PChar; begin cell := Cells[c, r]; if cell.Kind <> ckFormula then Exit(cell.Value); if cell.Busy then raise ECycle.Create('cycle'); cell.Busy := True; save := FExpr; try FExpr := PChar(cell.Raw) + 1; Result := Sum; if FExpr^ <> #0 then raise EExpr.CreateAt('rest', StrLen(FExpr)); finally FExpr := save; cell.Busy := False; end; end;
function TSheet.GetText(const ref: string): string; var c, r: Integer; begin Split(ref, c, r); case Cells[c, r].Kind of ckText: Result := Cells[c, r].Raw; ckEmpty: Result := ''; else try Result := FormatFloat('0.##', EvalCell(c, r)); except on E: EExpr do Result := '#' + E.Message + IntToStr(E.Pos); on E: Exception do Result := '#' + E.Message; end; end; end;
procedure TSheet.Dump(s: TStrings); var c, r: Integer; line: string; begin for r := 1 to Height do begin line := ''; for c := 0 to Width - 1 do line := line + Format('%-9s|', [Self[Chr(Ord('A') + c) + IntToStr(r)]]); s.Add(TrimRight(line)); end; end;
var sh: TSheet; l: TStringList; k: TCellKind; cnt: array[TCellKind] of Integer; c, r: Integer; begin sh := TSheet.Create(4, 3); l := TStringList.Create; sh['A1'] := '12'; sh['B1'] := '3.5'; sh['C1'] := '=A1*B1-(2+A1)/4'; sh['A2'] := 'text'; sh['B2'] := '=SUM(A1:C1)'; sh['C2'] := '=MAX(A1:B2)*-2'; sh['D1'] := '=D2'; sh['D2'] := '=D1+1'; sh['A3'] := '=1/(A1-12)'; sh['B3'] := '=2+%'; sh['C3'] := '=Z9'; sh['D3'] := '=1 2'; sh.Dump(l); Write(l.Text); FillChar(cnt, SizeOf(cnt), 0); for r := 0 to sh.Height - 1 do for c := 0 to sh.Width - 1 do Inc(cnt[sh.Cells[c, r].Kind]); for k in TCellKind do if cnt[k] > 0 then Write(Ord(k), ':', cnt[k], ' '); WriteLn; try sh['A9'] := '1'; except on E: ERangeError do WriteLn(E.Message); end; try TSheet.Create(99, 1); except on E: Exception do WriteLn(E.ClassName, ' ', E.Message); end; l.Free; sh.Free; end.
