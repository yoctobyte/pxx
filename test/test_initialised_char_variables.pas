{ var c: Char = "x", global and local }
{$mode objfpc}{$H+}
type TC = Char; TW = WideChar; PC = ^Char;
var A: Char = 'x'; B: TC = #65; C: AnsiChar = 'q'; W: WideChar = 'w'; W2: TW = #$41; S: string = 's'; S2: string = 'ab'; SS: string[4] = 'z'; D: Char = Chr(66); E: Char = ''''; P: PChar = 'p'; F: Char = ' '; Ar: array[0..1] of Char = ('a', 'b'); V: AnsiString = #65; U: UnicodeString = 'u'; R: record c: Char; n: Integer; end = (c: 'r'; n: 3);
const K: Char = 'k'; K2: WideChar = 'l'; KC = 'c'; var G: Char = KC; H: Byte = Ord('h'); T: set of Char = ['a']; I: Char = Char(74);
procedure L; var a: Char = 'x'; b: WideChar = 'y'; c: string = 'z'; d: Char = KC; e: Char = #10; begin WriteLn(a, b, c, d, Ord(e)); a := 'n'; end;
threadvar Q: Char;
begin WriteLn(A, B, C, W, W2, S, S2, SS, D, E, P, F, Ar[1], V, U, R.c, K, K2, G, H, 'a' in T, I); A := 'y'; WriteLn(A, Length(S), Length(SS)); L; L; Q := 'q'; WriteLn(Q); end.
