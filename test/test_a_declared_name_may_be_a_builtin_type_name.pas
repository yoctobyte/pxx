program test_a_declared_name_may_be_a_builtin_type_name;
{$mode objfpc}
{ parameters, variables, fields, constants and routines named like the builtin
  type names that the lexer has keywords for; the types stay usable in the rest
  of the same source }
type
  TRec = record
    Single: Single;
    Integer, Other: LongInt;
    case LongInt of
      0: (Byte: array[0..9] of Char);
      1: (Real: Double);
  end;
  TObj = class
  private
    FDouble: Double;
  public
    Char: AnsiChar;
    function Integer(a: LongInt): LongInt;
    property Double: Double read FDouble write FDouble;
  end;
  generic TBox<T> = class
    V: T;
  end;
  TByteBox = specialize TBox<Byte>;
  TFlags = set of Byte;
  TFn = function(Single, Double: Extended): Extended;

function TObj.Integer(a: LongInt): LongInt;
begin Result := a * 2; end;

function Pick(v: Double; single: Boolean): Integer;
begin
  if single then Result := 1 else Result := Trunc(v);
end;

function Add(Single, Double: Extended): Extended;
begin Result := Single + Double; end;

procedure Local;
const Byte = 300;
var Integer: AnsiString; i: LongInt;
begin
  Integer := 'text';
  Integer := Integer + '!';
  i := Byte + Length(Integer);
  writeln(Integer, ' ', i);
end;

procedure Loop;
var Char: LongInt; sum: LongInt;
begin
  sum := 0;
  for Char := 1 to 4 do sum := sum + Char;
  writeln(sum);
end;

function LongWord(a, b: LongInt): LongInt;
begin Result := a - b; end;

var
  r: TRec; o: TObj; bx: TByteBox; fl: TFlags; fn: TFn;
  s: Single; d: Double; b: Byte; c: Char; i: Integer; ok: Boolean; e: Extended;
  cnt: array[Boolean] of Integer;
  m: array['a'..'c'] of Byte;
  p: ^Byte;
  { index types the lexer has no keyword for }
  ix: array[Word] of Byte; sm: array[ShortInt] of Byte; ac: array[AnsiChar] of Byte;
begin
  writeln(Pick(7.5, True), ' ', Pick(7.5, False));
  writeln(Add(1.5, 2):0:2);
  Local; Loop;
  writeln(LongWord(9, 4));
  s := 1.25; d := s * 2; b := Byte(300); c := Char(66); i := Integer(b) + 1;
  ok := Boolean(1); e := Extended(d);
  writeln(s:0:2, ' ', d:0:2, ' ', b, ' ', c, ' ', i, ' ', ok, ' ', e:0:1);
  writeln(SizeOf(Byte), SizeOf(Char), SizeOf(Integer), SizeOf(Boolean), SizeOf(Single), SizeOf(Double));
  writeln(High(Byte), ' ', Low(Integer), ' ', Ord(High(Char)), ' ', High(Boolean));
  cnt[False] := 3; cnt[True] := 4; writeln(cnt[ok] + cnt[not ok]);
  m['b'] := 9; p := @m['b']; writeln(p^);
  r.Single := 0.5; r.Integer := 5; r.Byte[2] := 'x';
  with r do writeln(Single:0:1, ' ', Integer, ' ', Byte[2]);
  o := TObj.Create; o.Char := 'q'; o.Double := 2.5;
  writeln(o.Integer(4), ' ', o.Char, ' ', o.Double:0:1); o.Free;
  bx := TByteBox.Create; bx.V := 255; Inc(bx.V); writeln(bx.V); bx.Free;
  fl := [1, 200]; writeln(200 in fl, ' ', SizeOf(fl));
  sm[-128] := 1; sm[127] := 2; ac['z'] := 3; ix[65535] := 4;
  writeln(SizeOf(ix), ' ', Low(sm), ' ', High(sm), ' ', High(ix), ' ', sm[-128] + sm[127] + ac['z'] + ix[65535]);
  fn := @Add; writeln(fn(2, 3):0:1);
end.
