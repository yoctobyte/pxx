{ Everyday program. }
{$mode objfpc}{$H+}{$modeswitch advancedrecords}
uses SysUtils, Math;
type
  TBits = bitpacked record A: 0..7; B: 0..31; C: Boolean; end;
  THeader = packed record Magic: array[0..3] of Char; Ver: Word; case Kind: Byte of 0: (Len: LongWord); 1: (X, Y: Word); 2: (Raw: array[0..3] of Byte); end;
  PHeader = ^THeader;
  TStack = record private D: array[0..15] of Integer; N: Integer; public procedure Push(v: Integer); function Pop: Integer; property Count: Integer read N; class function Make: TStack; static; end;
procedure TStack.Push(v: Integer); begin if N > High(D) then raise ERangeError.Create('full'); D[N] := v; Inc(N); end;
function TStack.Pop: Integer; begin if N = 0 then raise ERangeError.Create('empty'); Dec(N); Result := D[N]; end;
class function TStack.Make: TStack; begin Result := Default(TStack); end;
function Rpn(const s: string): Integer;
var st: TStack; t: string; a, b: Integer;
begin
  st := TStack.Make;
  for t in s.Split([' '], TStringSplitOptions.ExcludeEmpty) do
    case t of
      '+': st.Push(st.Pop + st.Pop);
      '*': st.Push(st.Pop * st.Pop);
      '-', '/': begin b := st.Pop; a := st.Pop; if t = '-' then st.Push(a - b) else st.Push(a div b); end;
    else st.Push(StrToInt(t)); end;
  Result := st.Pop; if st.Count > 0 then raise Exception.CreateFmt('%d left', [st.Count]);
end;
const Tests: array[0..5] of string = ('1 2 +', '5 1 2 + 4 * + 3 -', '7 0 /', '+', '1 2', '10 x');
var h: THeader; p: PHeader; b: array[0..SizeOf(THeader) - 1] of Byte; i: Integer; s: string;
begin
  h.Magic := 'PXX1'; h.Ver := $0102; h.Kind := 1; h.X := $1234; h.Y := $ABCD; Move(h, b, SizeOf(h)); p := @b;
  WriteLn(p^.Magic, ' ', Hi(p^.Ver), '.', Lo(p^.Ver), ' ', IntToHex(p^.Len, 8), ' ', p^.Raw[3], ' ', SizeOf(THeader)); for i := Low(b) to High(b) do Write(IntToHex(b[i], 2)); WriteLn;
  if p^.Magic = 'PXX1' then WriteLn('magic ok'); s := p^.Magic; WriteLn(s + '!', CompareMem(p, @h, SizeOf(h)));
  for s in Tests do try WriteLn(s, ' => ', Rpn(s)); except on e: EDivByZero do WriteLn('div'); on e: Exception do WriteLn(e.ClassName, ': ', e.Message); end;
end.
