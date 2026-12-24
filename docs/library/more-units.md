---
title: More units
order: 57
---

# More units

Short entries for units that have no page of their own yet. Each one says what
the unit is, gives an example, and lists the limits a user meets first. The
examples were run with pin v451 (sha256 `d9b7226769cc`) from a release archive
on x86-64 Linux on 2026-09-29. Where a unit stands in for a CPython module, the
same program was run under CPython 3 and the outputs compared.

Units for Pascal:

- [`bignum`](#bignum-arbitrary-precision-integers): integers of any size.
- [`zlib`](#zlib-deflate-and-inflate): deflate compression, for Pascal and Nil Python.
- [`hashing`, `sha256`, `sha512`](#hashing-sha256-and-sha512-checksums-and-digests): CRC32, Adler32, SHA-2, HMAC and HKDF.
- [`png` and `image`](#png-and-image-reading-and-writing-png-files): reading and writing PNG files.
- [`strutils`](#strutils-fpcs-string-helpers-in-part): a part of FPC's `StrUtils`.
- [`dateutils`](#dateutils-fpcs-date-helpers-in-part): a part of FPC's `DateUtils`.
- [`collections`](#collections-a-generic-list): a generic list.
- [`contnrs`](#contnrs-object-lists): FPC's object lists.
- [`regex`](#regex-regular-expressions-for-pascal): regular expressions.
- [`random`](#random-seeded-generators): seeded generators.
- [`base64`](#base64-encoding-bytes-as-text): Base64, for Pascal and Nil Python.
- [`httpjson`](#httpjson-json-over-http): JSON over HTTP.

Modules for Nil Python:

- [`configparser`](#configparser-ini-files): INI settings files.
- [`pathlib`](#pathlib-paths-as-objects): paths as objects.
- [`urllib.parse`](#urllibparse-splitting-a-url): splitting and quoting URLs.
- [`sqlite3`](#sqlite3-the-db-api-over-the-system-library): SQLite through Python's DB-API.
- [`tempfile`](#tempfile-temporary-files-and-directories): temporary files and directories.
- [`re`](#re-regular-expressions-for-nil-python): regular expressions.
- [`random`](#random-for-nil-python): random numbers.
- [`tomllib`](#tomllib-for-nil-python): reading TOML.
- [`unittest`](#unittest-for-nil-python): tests.
- [`zlib`, `gzip`](#zlib-and-gzip-for-nil-python): compressing data, and gzip files.
- [`shutil`, `zipfile`](#shutil-and-zipfile-for-nil-python): copying and removing trees, and ZIP archives.
- `linecache`, `filecmp`, `reprlib`: as in CPython; `linecache` reads the file it is given and does not search `sys.path`.
- `tarfile`: reading, writing and extracting, plain and gzip, in the ustar, GNU and pax formats. `extractall` applies the `data` filter unless told otherwise, as Python 3.14 does. No bz2, xz or zstd.
- `optparse`, `fileinput`, `mimetypes`, `pwd`, `grp`: as in CPython.
- `ipaddress`, `quopri`, `cmath`: as in CPython.
- `cmd`: as in CPython, but help comes from `help_x` methods only: a function has no `__doc__` yet. There is no completion with the tab key.
- `contextvars`: as in CPython within one thread; threads share one context.
- `collections.abc`, `numbers`: the abstract classes, as bases and for `isinstance`. An abstract method that is missing is not refused when an object is made; `keys()`, `items()` and `values()` of a `Mapping` are lists.
- `fnmatch`: shell patterns on names, as in CPython on POSIX (`str` only).
- [`decimal`, `difflib`](#decimal-and-difflib-for-nil-python): decimal arithmetic, comparing sequences and texts.
- [`fractions`, `graphlib`, `platform`, terminals](#fractions-graphlib-platform-and-the-terminal-modules-for-nil-python): exact fractions, ordering a graph, the system, the terminal.
- [`collections`](#collections-counter-and-deque): `Counter` and `deque`.
- [`html`](#html-escaping-text-for-html): escaping text for HTML.
- [`html.parser`](#htmlparser-reading-html): reading HTML.
- [`plistlib`, `netrc`](#plistlib-and-netrc-two-file-formats): property lists, `.netrc` files.
- [`markdown`](#markdown-readme-shaped-markdown-to-html): Markdown to HTML.
- [`subprocess`](#subprocess-running-other-programs): running other programs.

## `bignum`: arbitrary-precision integers

`TBigInt` is a signed integer of any size, with the operators `+ - * div mod`
and the comparisons. Integers and strings come in through `BigFromInt` and
`BigFromStr`, and results go out through `BigToStr`. `BigDivMod` and
`BigModPow` cover division with remainder and modular powers.

```pascal
program bn;
uses bignum;
var f, p, q, r: TBigInt; i: Integer;
begin
  f := BigFromInt(1);
  for i := 2 to 30 do f := f * BigFromInt(i);
  WriteLn(BigToStr(f));
  p := BigFromStr('-123456789012345678901234567890');
  BigDivMod(p, BigFromInt(97), q, r);
  WriteLn(BigToStr(q), ' ', BigToStr(r));
  WriteLn(BigToStr(BigModPow(BigFromInt(2), BigFromInt(1000), BigFromStr('1000000007'))));
  WriteLn(f > p, ' ', p < BigFromInt(0));
end.
```

```text
265252859812191058636308480000000
-1272750402189130710322005854 -52
688423210
TRUE TRUE
```

Python's integers give the same four lines. Division truncates toward zero and
the remainder takes the sign of the dividend, as `div` and `mod` do on `Int64`.

Limits:

- There is no implicit conversion: `f * 2` does not compile, write
  `f * BigFromInt(2)`.
- The algorithms are the schoolbook ones. 3000! (9,131 digits) took 0.12 s,
  which is fine for most uses but far slower than GMP on large numbers.
- Only base 10 goes in and out as text.

`examples/bignum` computes large factorials and powers with it.

## `zlib`: deflate and inflate

One unit serves both languages. From Pascal, `DeflateZlib` compresses a byte
array and `InflateZlib` decompresses one. `InflateGzip` reads the gzip wrapper.
From Nil Python, `import zlib` gives `compress`, `decompress`, `crc32` and
`adler32`. Its streams are ordinary zlib streams: CPython's `zlib` reads what it
writes, and it reads what CPython writes.

```pascal
program zp;
uses hashing, zlib;
var src, zipped, back: TByteArray; i: Integer; err: AnsiString;
begin
  SetLength(src, 4000);
  for i := 0 to 3999 do src[i] := Ord('a') + (i mod 7);
  DeflateZlib(src, zipped, 6);
  WriteLn(Length(src), ' -> ', Length(zipped));
  WriteLn(InflateZlib(zipped, back, err), ' ', Length(back) = Length(src));
end.
```

```text
4000 -> 35
TRUE TRUE
```

```python
import zlib

data = b"hello hello hello hello zlib" * 20
packed = zlib.compress(data)
print(len(data), len(packed) < len(data))
print(zlib.decompress(packed) == data)
print(zlib.crc32(data), zlib.adler32(data))
```

```text
560 True
True
587555724 1067635221
```

CPython prints the same checksums for the same data.

Limits:

- `TByteArray` here is `hashing`'s dynamic `array of Byte`. `sysutils`
  declares a different, fixed-size `TByteArray`, and the unit named last in
  `uses` wins. With `uses hashing, zlib, sysutils` the program above stops at
  `SetLength: not a dynamic array`. Put `sysutils` before `hashing`, or write
  `hashing.TByteArray`.
- The Python surface is the four functions above: there is no `compressobj`
  or `decompressobj` for streaming.

## `hashing`, `sha256` and `sha512`: checksums and digests

`hashing` has CRC32 (the polynomial PNG, zlib and gzip use) and Adler32, over a
`TByteArray`. `sha256` has SHA-256, HMAC-SHA256 and HKDF-SHA256, and `sha512`
has SHA-512. The SHA units take and return byte strings (`AnsiString`, one
byte per character). A digest comes back as raw bytes, and `Sha256Hex` turns
any byte string into lower-case hex, including a SHA-512 digest.

```pascal
program hs;
uses sysutils, hashing, sha256, sha512;
var b: TByteArray; prk: AnsiString; i: Integer;
begin
  WriteLn(Sha256Hex(Sha256('abc')));
  WriteLn(Sha256Hex(HmacSha256('key', 'The quick brown fox jumps over the lazy dog')));
  WriteLn(Sha256Hex(Sha512('abc')));
  prk := HkdfExtract(#$00#$01#$02#$03#$04#$05#$06#$07#$08#$09#$0a#$0b#$0c,
                     StringOfChar(#$0b, 22));
  WriteLn(Sha256Hex(HkdfExpand(prk, #$f0#$f1#$f2#$f3#$f4#$f5#$f6#$f7#$f8#$f9, 42)));
  SetLength(b, 5);
  for i := 0 to 4 do b[i] := Ord('hello'[i + 1]);
  WriteLn(CRC32Bytes(b), ' ', Adler32(b));
end.
```

```text
ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad
f7bc83f430538424b13298e6aa6fb143ef4d59a14946175997479dbc2d1a3cd8
ddaf35a193617abacc417349ae20413112e6fa4e89a97ea20a9eeee64b55d39a2192992a274fc1a836ba3c23a3feebbd454d4423643ce80e2a9ac94fa54ca49f
3cb25f25faacd57a90434f64d0362f2a2d2d0a90cf1a5a4c5db02d56ecc4c5bf34007208d5b887185865
907060870 103547413
```

CPython's `hashlib`, `hmac` and `zlib` give the same values. The HKDF line is
test case 1 of RFC 5869. Hashing 1 MB with `Sha256` took 0.13 s.

Limits:

- The SHA functions work on a whole string in memory. There is no streaming
  interface to feed data in pieces. CRC32 has one: `CRC32Init`,
  `CRC32Update` for each byte, `CRC32Final`.
- For Pascal there is no SHA-1, MD5, SHA-384 or SHA-224 unit. From Nil Python,
  `import hashlib` is a separate shim with its own list of algorithms.
- `StringOfChar`, used above, needs `uses sysutils` in PXX. FPC has it in
  `System`.

## `png` and `image`: reading and writing PNG files

`image` holds a bitmap: `TImage` has `Width`, `Height` and `Pixels`, an array
of 8-bit `TRGBA` values in row order. `png` reads a PNG file's bytes into a
`TImage` with `PngDecodeRGBA`, and writes one with `PngEncodeRGBA`. No
compression library is needed.

```pascal
program pe;
uses sysutils, hashing, image, png;
var img, back: TImage; x, y: Integer; bytes: TByteArray;
begin
  ImageInit(img, 64, 32);
  for y := 0 to 31 do
    for x := 0 to 63 do
      ImageSetPixel(img, x, y, MakeRGBA(x * 4, y * 8, 128, 255));
  PngEncodeRGBA(img, bytes);
  WriteLn(Length(bytes), ' bytes');
  WriteLn(PngDecodeRGBA(bytes, back), ' ', back.Width, 'x', back.Height, ' ',
          ImageGetPixel(back, 10, 3).R, ' ', ImageGetPixel(back, 10, 3).G);
end.
```

```text
2513 bytes
TRUE 64x32 40 24
```

The encoder writes 8-bit RGBA (colour type 6), which every PNG reader
accepts; the Python imaging library PIL read the file above back with every
pixel equal. The decoder reads every non-interlaced colour type: files written
by PIL as RGBA, RGB, grayscale, grayscale with alpha, palette, 1-bit and
16-bit grayscale all decoded to the same pixels PIL reports. Every result is
widened to 8-bit RGBA: a 16-bit sample keeps its high byte.
`PngLastColourType` and `PngLastBitDepth` report what the file was.

Limits:

- An interlaced (Adam7) file is refused, and `PngLastError` says
  `interlaced (adam7) png is not supported`.
- The encoder writes only 8-bit RGBA, with no palette or grayscale output, so
  a picture with few colours makes a larger file than it needs to.
- The encoder writes only the `IHDR`, `IDAT` and `IEND` chunks: no text,
  gamma or colour profile. When reading, a file with a text chunk decoded to
  the right pixels. Other extra chunks were not tried.
- Files are passed as a `TByteArray`, so the `uses` order rule under
  [`zlib`](#zlib-deflate-and-inflate) applies: `sysutils` before `hashing`.

## `strutils`: FPC's string helpers, in part

26 routines from FPC's `StrUtils`: `LeftStr`, `RightStr`, `MidStr`,
`DupeString`, `PosEx`, `ReverseString`, `AddChar`, `AddCharR`, the
`AnsiContains`/`AnsiStarts`/`AnsiEnds`/`AnsiReplace`/`AnsiIndex` routines in
their `Str` and `Text` forms, `WordCount`, `ExtractWord`, `WordPosition`,
`ExtractWordPos`, `ExtractDelimited`, `ExtractSubstr`, `IfThen` and
`SplitString`.

```pascal
program su;
{$mode objfpc}{$H+}
uses sysutils, strutils;
var p: Integer; parts: TStringArray; i: Integer;
const s = 'the quick brown fox';
begin
  WriteLn(LeftStr(s, 3), '|', RightStr(s, 3), '|', MidStr(s, 5, 5), '|', DupeString('ab', 3));
  WriteLn(PosEx('o', s, 14), ' ', ReverseString('abc'), ' ', AddChar('*', 'x', 4));
  WriteLn(AnsiContainsText(s, 'QUICK'), ' ', AnsiReplaceText('A-b-a', 'a', 'x'),
          ' ', AnsiIndexStr('fox', ['the', 'fox']));
  WriteLn(WordCount(s, [' ']), ' ', ExtractWord(3, s, [' ']), ' ',
          ExtractDelimited(3, 'a,b,,c', [',']), '|');
  p := 1;
  Write(ExtractSubstr('k=v;x', p, ['=', ';']), ' ');
  WriteLn(ExtractSubstr('k=v;x', p, ['=', ';']), ' ', p);
  parts := SplitString('a b  c', ' ');
  Write(Length(parts), ':');
  for i := 0 to High(parts) do Write(' [', parts[i], ']');
  WriteLn;
end.
```

```text
the|fox|quick|ababab
18 cba ***x
TRUE x-b-x 1
4 brown |
k v 5
4: [a] [b] [] [c]
```

FPC 3.2.2 prints the same, and a program calling all 26 routines printed the
same as FPC on every line.

Limits: FPC's `StrUtils` has many more routines. Among the common ones,
`ContainsStr`, `StartsStr`, `EndsStr`, `ReplaceStr`, `ReplaceText`, `RPos`,
`NPos`, `PosSet`, `DelSpace`, `PadLeft`, `StuffString`, `IntToRoman` and
`Soundex` are missing: a call to one does not compile.

## `dateutils`: FPC's date helpers, in part

Seven routines from FPC's `DateUtils`: `YearOf`, `MonthOf`, `DayOf`,
`HourOf`, `MinuteOf`, `SecondOf` and `EncodeDateTime`. `TDateTime` itself, `Now`,
`FormatDateTime`, `DayOfWeek` and `IsLeapYear` are in `sysutils`, as in FPC.

```pascal
program du;
{$mode objfpc}{$H+}
uses sysutils, dateutils;
var t: TDateTime;
begin
  t := EncodeDateTime(2026, 9, 29, 14, 5, 42, 250);
  WriteLn(YearOf(t), ' ', MonthOf(t), ' ', DayOf(t), ' ', HourOf(t), ' ', MinuteOf(t), ' ', SecondOf(t));
  WriteLn(FormatDateTime('yyyy-mm-dd hh:nn:ss', t));
  WriteLn(t:0:6);
end.
```

```text
2026 9 29 14 5 42
2026-09-29 14:05:42
46294.587295
```

FPC 3.2.2 prints the same.

Limits: the rest of `DateUtils` is missing. `IncDay`, `DaysBetween`,
`DateTimeToUnix`, `UnixToDateTime`, `DayOfTheWeek` and `MilliSecondOf` do not
compile, for example.

## `collections`: a generic list

`generic TList<T>`, a growable list with `Add`, `Get`, `Put`, `Count` and
`Clear`. This is PXX's own small unit, not FPC's `Generics.Collections`, so
there is no FPC program to compare against. The sums below are checked against
the same arithmetic in Python.

```pascal
program col;
{$define PXX_MANAGED_STRING}
uses collections;
type
  TIntList = specialize TList<Integer>;
  TStrList = specialize TList<AnsiString>;
var a: TIntList; s: TStrList; i, sum: Integer;
begin
  a := TIntList.Create;
  for i := 1 to 1000 do a.Add(i * i);
  sum := 0;
  for i := 0 to a.Count - 1 do sum := sum + a.Get(i);
  a.Put(0, -1);
  WriteLn(a.Count, ' ', sum, ' ', a.Get(0), ' ', a.Get(999));
  s := TStrList.Create;
  s.Add('alpha'); s.Add('beta');
  WriteLn(s.Count, ' ', s.Get(1));
  a.Clear;
  WriteLn(a.Count);
end.
```

```text
1000 333833500 -1 1000000
2 beta
0
```

Limits:

- A list of `AnsiString` needs `{$define PXX_MANAGED_STRING}` before
  `uses collections`, as above.
- There is no indexer (`a[i]`), no `for ... in`, no `Delete`, `Insert`,
  `IndexOf` or `Sort`. Programs written for FPC's `Generics.Collections`
  (`TList<T>`, `TDictionary<K,V>`) do not compile against this unit.

## `contnrs`: object lists

FPC's `TFPObjectList` and `TFPHashObjectList`: `Add`, `Delete`, `Remove`,
`Extract`, `IndexOf`, `Insert`, `Move`, `Exchange`, `Sort`, the default
`Items[]` property and `OwnsObjects`. The hash list adds `Add(name, object)`,
`Find`, `FindIndexOf` and `NameOfIndex`. Its lookup is a linear search, not a
hash table: the results are FPC's, only slower on long lists.

```pascal
program cnt;
{$mode objfpc}{$H+}
uses classes, contnrs;
type
  TItem = class
    N: Integer;
    constructor Create(AN: Integer);
  end;
constructor TItem.Create(AN: Integer); begin N := AN; end;
function ByN(a, b: Pointer): Integer; begin Result := TItem(a).N - TItem(b).N; end;
var l: TFPObjectList; h: TFPHashObjectList; i: Integer;
begin
  l := TFPObjectList.Create(False);
  l.Add(TItem.Create(3)); l.Add(TItem.Create(1)); l.Add(TItem.Create(2));
  l.Sort(@ByN);
  for i := 0 to l.Count - 1 do Write(TItem(l[i]).N, ' ');
  WriteLn(l.IndexOf(l[2]));
  for i := 0 to l.Count - 1 do TItem(l[i]).Free;
  l.Free;
  h := TFPHashObjectList.Create(False);
  h.Add('beta', TItem.Create(20)); h.Add('alpha', TItem.Create(10));
  WriteLn(TItem(h.Find('alpha')).N, ' ', h.Find('gamma') = nil, ' ',
          h.FindIndexOf('beta'), ' ', h.NameOfIndex(1));
  for i := 0 to h.Count - 1 do TItem(h[i]).Free;
  h.Free;
end.
```

```text
1 2 3 2
10 TRUE 0 alpha
```

FPC 3.2.2 prints the same.

**Warning, on v451: an owning list does not run your destructor.** With
`OwnsObjects` true (the default for `Create`), `Delete`, `Clear`, `Remove`
and `Free` call `Free` on each item through a `TObject`, and on v451 a `Free`
through `TObject` made inside a unit does not reach an overridden
`Destroy`. The list's items are never destroyed: a class that counts its
destructor calls counts 0 where FPC counts every item. Until this is fixed,
create the list with `Create(False)` and free each item through its own class
type, `TItem(l[i]).Free`, as the example does. That works in a program and in
a unit.

## `regex`: regular expressions for Pascal

The engine behind Nil Python's `re`, callable from Pascal. `ReCompile(pattern,
flags)` returns a `TRegex` record, whose `ok` and `error` fields say whether
the pattern was understood. `ReMatch`, `ReFullMatch`, `ReSearch` and
`ReSearchFrom` return a `TReMatch`, and `ReGroup(m, s, n)` gives group `n` of
subject `s`. `ReFindAll`, `ReReplace` and `ReQuickMatch` complete it. The
flags are `RE_IGNORECASE`, `RE_VERBOSE` and `RE_DOTALL`, Python's `re.I`,
`re.X` and `re.S`.

```pascal
program rx;
uses regex;
var r: TRegex; m: TReMatch;
begin
  r := ReCompile('(\w+)-(\d+)', 0);
  m := ReSearch(r, 'see item-42 here');
  WriteLn(m.matched, ' ', ReGroup(m, 'see item-42 here', 1), ' ', ReGroup(m, 'see item-42 here', 2));
  r := ReCompile('foo(?=bar)', 0);
  WriteLn(r.ok, ' ', r.error);
end.
```

```text
TRUE item 42
FALSE only (?:...) group extensions are supported
```

The syntax is Python's. On v451 lookahead and lookbehind, backreferences,
named groups and possessive quantifiers are not there, and `ok` is `False` for
a pattern that uses one. The flags there are only those three.

After v451 the engine has all of Python's syntax: those, conditionals
`(?(1)a|b)`, atomic groups `(?>...)`, inline flags, `\b` and `\B`, and the
flags `RE_MULTILINE`, `RE_ASCII` and `RE_BYTES` as well. A character is a UTF-8
code point (a byte with `RE_BYTES`); offsets stay byte offsets, counted from 1.
The program above then prints `TRUE item 42` and `TRUE`, `error` holds
Python's message and `errorPos` where in the pattern. `ReExec` takes a start,
an end and how to match. Case and classes beyond ASCII come from four hooks,
which Nil Python's `re` fills in; without them every code point from 128 up
counts as a letter.

## `random`: seeded generators

xoshiro256** seeded through SplitMix64, as a global generator (`XoshiroSeed`,
`XoshiroNext`, `Random64`, `RandomDouble`, `RandRange`, `RandomBytes`) and as a
state record you own (`TRandomState` with `RandomStateSeed`, `RandomStateNext`,
`RandomStateRange`, `RandomStateDouble`, `RandomStateBytes` and
`RandomStateSplit`). `OSEntropyBytes` and `OSEntropy64` read the
operating system's generator (`getrandom` on Linux), and `XoshiroRandomize`
reseeds from hardware entropy, then the operating system. The built-in `Random` and `RandSeed` keep
working alongside.

```pascal
program rnd;
uses random;
var st: TRandomState; i, lo, hi, v: Integer; d: Double;
begin
  XoshiroSeed(42);
  for i := 1 to 3 do WriteLn(XoshiroNext);
  RandomStateSeed(st, 42);
  WriteLn(RandomStateNext(st));
  lo := 1000; hi := -1000;
  for i := 1 to 100000 do
  begin
    v := RandomStateRange(st, 1, 6);
    if v < lo then lo := v;
    if v > hi then hi := v;
  end;
  d := RandomStateDouble(st);
  WriteLn(lo, ' ', hi, ' ', (d >= 0) and (d < 1));
end.
```

```text
1546998764402558742
6990951692964543102
12544586762248559009
1546998764402558742
1 6 TRUE
```

The first three numbers are those of the published xoshiro256** and SplitMix64
algorithms, written out in Python as the reference. The same program prints
the same lines on i386 and aarch64. `RandomStateRange(st, lo, hi)` includes
both ends. A seeded sequence is the same on every run and every target, and
none of these generators is fit for keys or tokens: use `OSEntropyBytes` for
those.

## `base64`: encoding bytes as text

One unit for both languages. From Pascal: `Base64Encode` and `Base64Decode`
over `hashing`'s `TByteArray`, and `Base64EncodeStr` and `Base64DecodeStr` over
strings. From Nil Python: `base64.b64encode` and `base64.b64decode`.

```pascal
program b64;
uses sysutils, hashing, base64;
var data: TByteArray;
begin
  WriteLn(Base64EncodeStr('user:pass'));
  WriteLn(Base64EncodeStr('a'), '|', Base64EncodeStr('ab'), '|', Base64EncodeStr('abc'));
  WriteLn(Base64DecodeStr('dXNlcjpw' + #10 + 'YXNz'));
  WriteLn(Base64Decode('dXNl*cjpwYXNz', data));
end.
```

```text
dXNlcjpwYXNz
YQ==|YWI=|YWJj
user:pass
FALSE
```

```python
import base64

e = base64.b64encode(b"\x00\xffhello")
print(e, base64.b64decode(e))
print(base64.b64decode("dXNlcjpw\nYXNz"))
```

```text
b'AP9oZWxsbw==' b'\x00\xffhello'
b'user:pass'
```

CPython prints the same, and gives the same encodings as the Pascal lines.
Line breaks in the input are skipped, as in CPython.

Where it differs from CPython, on v451:

- A character outside the alphabet makes `b64decode` return `b''`.
  CPython by default drops such characters and decodes the rest
  (`b64decode("dXNl*cjpwYXNz")` is `b'user:pass'`), and with
  `validate=True` raises. From Pascal, `Base64Decode` returns FALSE.
- Only the two functions: `urlsafe_b64encode`, `b32encode`, `b16encode` and
  `encodebytes` are not there.
- As with `zlib`, put `sysutils` before `hashing` in `uses`, or the fixed-size
  `sysutils.TByteArray` wins.

## `httpjson`: JSON over HTTP

`HttpGetJson(url, ok)` and `HttpPostJson(url, body, ok)` fetch a URL and parse
the reply with the [`json`](./json.md) unit, and `JsonParseSafe(text, ok)`
parses without raising. Each returns `nil` with `ok` FALSE when the request
fails or the reply is not JSON. Free a result with `FreeTree`.

The example ran against a local test server on port 8765. `GET /info` answers
`{"name": "pxx", "tags": ["a", "b"], "n": 3}`, `POST /post` echoes the body
and its `Content-Type`, and `GET /notjson` answers the plain text `hello`.

```pascal
program hj;
uses sysutils, json, httpjson;
const base = 'http://127.0.0.1:8765';
var v, body, r: TJSONValue; ok: Boolean;
begin
  v := HttpGetJson(base + '/info', ok);
  WriteLn(ok, ' ', v.GetValue('name').AsString, ' ', v.GetValue('tags').Count, ' ', v.GetValue('n').AsInteger);
  v.FreeTree;
  body := JSONParse('{"k": [1, 2]}');
  r := HttpPostJson(base + '/post', body, ok);
  WriteLn(ok, ' ', r.ToString(False));
  r.FreeTree; body.FreeTree;
  v := HttpGetJson(base + '/notjson', ok);
  WriteLn(ok, ' ', v = nil);
  v := HttpGetJson('http://127.0.0.1:1/nothing', ok);
  WriteLn(ok, ' ', v = nil);
  v := JsonParseSafe('{bad', ok);
  WriteLn(ok, ' ', v = nil);
end.
```

```text
TRUE pxx 2 3
TRUE {"echo":{"k":[1,2]},"ct":"application/json"}
FALSE TRUE
FALSE TRUE
FALSE TRUE
```

The POST sends `Content-Type: application/json`. Only plain `http://` URLs
were tried for this entry. `HttpGetJsonAsync` and `HttpPostJsonAsync` exist
too; they were not run for this page.

## `configparser`: INI files

All of Python's `configparser`: `ConfigParser`, `RawConfigParser`, sections as
mappings, `%(name)s` and `${section:name}` values, converters, and the same
exceptions with the same messages.

```python
import configparser

cfg = configparser.ConfigParser()
cfg["net"] = {"host": "example.org", "port": "8080"}
cfg["net"]["url"] = "http://%(host)s:%(port)s/"
with open("settings.ini", "w") as f:
    cfg.write(f)

back = configparser.ConfigParser()
back.read("settings.ini")
print(back.sections())
print(back.getint("net", "port"), back["net"]["url"])
print(back.get("net", "missing", fallback="none"))
try:
    back.get("net", "missing")
except configparser.NoOptionError as e:
    print(e)
```

```text
['net']
8080 http://example.org:8080/
none
No option 'missing' in section: 'net'
```

A Pascal program that says `uses configparser` gets a smaller unit of the same
name, without interpolation, where a missing option reads as `''`.

## `pathlib`: paths as objects

All of Python's `pathlib` for POSIX paths: `Path`, `PurePath`, and their
`PosixPath` and `PurePosixPath` names.

```python
from pathlib import Path

base = Path("out") / "logs"
base.mkdir(parents=True, exist_ok=True)
f = base / "day1.txt"
f.write_text("line one\n")
with f.open("a") as h:
    h.write("line two\n")
print(str(f), f.name, f.stem, f.suffix, str(f.parent))
print(f.exists(), f.is_file(), base.is_dir())
print(str(f.with_suffix(".csv")), str(f.with_name("x.txt")))
```

```text
out/logs/day1.txt day1.txt day1 .txt out/logs
True True True
out/logs/day1.csv out/logs/x.txt
```

CPython prints the same three lines.

Limits:

- There are no Windows paths.
- Text is read and written as UTF-8 by `open()`; it takes `errors="replace"`
  and ignores other values of `encoding`, `errors` and `newline`.
  `read_text()` and `write_text()` follow `encoding` and `errors`.
- `parents` is a tuple.
- `glob` with `**` lists a directory's entries in the order the disk gives them,
  which may differ from CPython's. Sort them if it matters.

## `urllib.parse`: splitting a URL

The whole module: `urlparse`, `urlsplit`, `urlunparse`, `urlunsplit`,
`urljoin`, `urldefrag`, `urlencode`, `parse_qs`, `parse_qsl`, `quote`,
`quote_plus`, `quote_from_bytes`, `unquote`, `unquote_plus` and
`unquote_to_bytes`. The results have `hostname`, `port`, `username`,
`password`, `geturl()` and `_replace()`; URLs may be `str` or `bytes`.

```python
from urllib.parse import urlparse, urlsplit, quote, unquote

u = urlparse("HTTP://user@example.org:8080/a/b;p=1?q=2&r=3#top")
print(u.scheme, u.netloc, u.path, u.params, u.query, u.fragment)
s = urlsplit("data:text/html;base64,AAA")
print(s.scheme, s.path)
print(quote("a b/c&d"), unquote("a%20b%2Fc"))
```

```text
http user@example.org:8080 /a/b p=1 q=2&r=3 top
data text/html;base64,AAA
a%20b/c%26d a b/c
```

CPython prints the same lines. Note the lower-cased scheme, and that a `data:`
URL keeps its `;base64` in the path.

## `sqlite3`: the DB-API over the system library

`import sqlite3` gives a part of Python's DB-API over the system's
`libsqlite3.so.0`: `connect`, and on the connection `execute`, `executemany`,
`executescript`, `commit`, `rollback`, `close` and `total_changes`. A cursor
iterates, unpacks, and answers `fetchone` and `fetchall`. Errors raise
`sqlite3.Error`. The program is linked dynamically against SQLite, so the host
needs the library installed. To call SQLite's C functions directly instead,
see [Nil Python: C libraries](../targets/nil-python.md#c-libraries).

```python
import sqlite3

db = sqlite3.connect("shop.db")
db.execute("CREATE TABLE IF NOT EXISTS item(name TEXT, qty INTEGER, price REAL)")
db.executemany("INSERT INTO item VALUES (?, ?, ?)",
               [("apple", 3, 0.5), ("fig", 2, 1.25), ("pear", 5, 0.4)])
db.commit()
for name, qty, price in db.execute("SELECT name, qty, price FROM item WHERE qty > ? ORDER BY name", (2,)):
    print(name, qty, price)
print(db.execute("SELECT COUNT(*), SUM(qty) FROM item").fetchone())
print(db.total_changes)
try:
    db.execute("SELECT nope FROM item")
except sqlite3.Error as e:
    print("error:", e)
db.close()
```

```text
apple 3 0.5
pear 5 0.4
[3, 10]
3
error: no such column: nope
```

Limits:

- A row is a list, so it prints as `[3, 10]` where CPython prints `(3, 10)`.
  Indexing and unpacking work the same.
- Not there: `row_factory`, `detect_types`, `with` on a connection, an explicit
  `cursor()`, `description`, `lastrowid`, `rowcount`, named (`:name`)
  parameters, and the exception subclasses such as `IntegrityError`. Catch
  `sqlite3.Error`.

## `tempfile`: temporary files and directories

`TemporaryDirectory`, `NamedTemporaryFile`, `TemporaryFile`,
`SpooledTemporaryFile`, `mkstemp`, `mkdtemp`, `mktemp`, `gettempdir` and
`gettempprefix`, with CPython's parameters. What a program leaves open is removed
when it ends.

```python
import tempfile
import os

d = tempfile.mkdtemp(prefix="run-", dir=".")
f = tempfile.NamedTemporaryFile(suffix=".csv", prefix="data-", dir=d, delete=False)
f.close()
print(os.path.isdir(d), oct(os.stat(d).st_mode & 0o777))
print(os.path.basename(f.name).startswith("data-"), f.name.endswith(".csv"), os.path.getsize(f.name))
```

```text
True 0o700
True True 0
```

CPython prints the same.

Text files follow `encoding` and `newline`, as `open()` does.

## `re`: regular expressions for Nil Python

`match`, `search`, `fullmatch`, `findall`, `sub`, `subn`, `split`, `escape`
and `compile`, with the flags `re.I`, `re.X` and `re.S`. A match object has
`group`, `start` and `end`. The engine is the [`regex`](#regex-regular-expressions-for-pascal)
unit.

```python
import re

m = re.match(r"(\w+)-(\d+)", "item-42 rest")
print(m.group(0), m.group(1), m.group(2), m.start(2))
print(re.findall(r"\d+", "a1 b22 c333"))
print(re.sub(r"(\w+)@(\w+)", r"\2 at \1", "joe@home, ann@work"))
p = re.compile(r"colou?r", re.I)
print(p.findall("Color colour COLOR"))
print(re.split(r"[,;]\s*", "a, b;c"), re.escape("a.b*c"))
print(re.subn(r"o", "0", "foo boo"))
```

```text
item-42 item 42 5
['1', '22', '333']
home at joe, work at ann
['Color', 'colour', 'COLOR']
['a', 'b', 'c'] a\.b\*c
('f00 b00', 4)
```

CPython prints the same.

Where it differs from CPython, on v451:

- Lookahead `(?=...)`, lookbehind `(?<=...)`, backreferences such as `\1`,
  named groups `(?P<name>...)` and possessive quantifiers such as `a++` are
  not supported; CPython matches them. **On v451 such a pattern matches
  nothing, silently:** `re.search` returns `None` and `re.compile` does not
  raise. To find out on v451, ask the compiled pattern:
  `re.compile(r"foo(?=bar)").ok()` is `False` and `.error()` is
  `only (?:...) group extensions are supported`. Fixed after v451
  (ce1337e318): `re.compile` and the other `re` functions raise `re.error`
  with that message.
- With two or more groups, `findall` returns lists where CPython returns
  tuples: `re.findall(r"(\w)=(\d)", "a=1 b=2")` prints
  `[['a', '1'], ['b', '2']]`, CPython `[('a', '1'), ('b', '2')]`.

After v451 `re` has all of CPython's syntax and functions: the above, `\b`,
conditionals and atomic groups, inline flags, `re.M`, `re.A` and `re.U`, bytes
patterns, a function as `repl`, `finditer`, `expand`, `groupdict`, `span`,
`lastgroup`, `pos` and `endpos`, tuples from `findall`, and `re.error` with
`msg`, `pos`, `lineno` and `colno`. `\N{...}`, `re.DEBUG` and matching by
locale are not there, and `re.Match` and `re.Pattern` cannot be named.

## `logging`, `traceback` and `types` for Nil Python

After v451. `logging` has loggers in a tree, `StreamHandler`, `FileHandler`,
`NullHandler` and your own handlers, formatters in the `%`, `{` and `$` styles,
filters, `LoggerAdapter`, `basicConfig`, `disable` and the module-level
functions. `logging.config` and `logging.handlers` are not there.

```python
import logging, sys

logging.basicConfig(stream=sys.stdout, level=logging.INFO, format="%(levelname)s:%(name)s:%(message)s")
log = logging.getLogger("app.db")
log.info("opened %s in %d ms", "x.db", 12)
log.debug("not shown")
```

```text
INFO:app.db:opened x.db in 12 ms
```

CPython prints the same.

A compiled program has no Python frames to look at. `%(filename)s`,
`%(funcName)s` and `%(lineno)d` are what CPython writes when it cannot find the
caller: `(unknown file)`, `(unknown function)` and 0. `traceback.format_exc()`,
`print_exc()` and `logger.exception()` give the exception, its notes and the
exceptions it came from, without the `Traceback` heading and the `File` lines.

`types` has `SimpleNamespace` only.

## `os`, `hashlib`, `base64`, `pprint` and small ones for Nil Python

After v451.

- `os` and `os.path` have most of what a program on Linux asks of them: files
  and folders (`walk`, `scandir`, `chmod`, `symlink`, `realpath`, `utime`),
  descriptors, `urandom`, and processes (`fork`, `exec*`, `waitpid`, `kill`,
  `popen`). A program that uses only the older, smaller set does not grow; one
  that uses more is about 330 KB larger. A name that is not there is a compile
  error.
- A function of `os.path` can be passed on: `sorted(files, key=os.path.getmtime)`.
- `hashlib` has MD5, SHA-1, SHA-2, SHA-3, SHAKE, BLAKE2b and BLAKE2s, and
  `pbkdf2_hmac`, `scrypt` and `file_digest` (by the name of the hash). It is
  written in Pascal and slower than CPython's.
- `base64` has the base 64, 32, 16 and 85 functions, not the Ascii85 ones.
- `hmac`, `secrets`, `pprint`, `stat` and `keyword`; `timeit` with a callable,
  not with source text.

```python
import hashlib, os

for folder, dirs, files in os.walk("src"):
    for name in sorted(files):
        path = os.path.join(folder, name)
        with open(path, "rb") as f:
            print(hashlib.sha256(f.read()).hexdigest()[:12], path)
```

## `signal` for Nil Python

The module is Python's, on Linux: `signal`, `getsignal`, `alarm`, `setitimer`,
`pause`, `raise_signal`, the masks (`pthread_sigmask`, `sigwait`,
`sigtimedwait`), and the constants as `signal.Signals`.

A handler runs on the main thread at the next safe point: a turn of a `for` or
`while` loop, or a call that waits (`time.sleep`, `input`, `signal.pause`,
sockets, `select`, `os.kill` on the program itself). A long call into a library
that does neither delays it, and so does a blocking read from a pipe.

A program that imports `signal`, or has an `except KeyboardInterrupt`, gets
Ctrl-C as `KeyboardInterrupt` at the same points. A second Ctrl-C before the
first was handled ends the program. The frame a handler receives is `None`.

## `pickle` for Nil Python

The module writes and reads protocols 0 to 5. For ordinary values the bytes are
the same as CPython's, and each side reads the other's files: numbers, text,
containers, instances with their `__getstate__`, `__setstate__`,
`__getnewargs__` and `__reduce__`, enumerations, exceptions, and the values of
`collections`, `datetime`, `decimal`, `fractions` and `pathlib`.

A class is found by its name in the program that reads. It need not be in the
module the pickle names, and when two modules have a class of one name, the one
declared last is taken. Every class of a program is written as `__main__`'s, so
CPython finds a class from an imported module only if `__main__` has it too.

A function can be written but not read back, since a program keeps no names of
functions. As in CPython, reading a pickle can run code of the program's
classes: read only what you trust.

## `zoneinfo` and `socketserver` for Nil Python

`zoneinfo` reads the zone files under `/usr/share/zoneinfo` and the other places
CPython looks. A system without them has no zones: the `tzdata` package is not
consulted.

`socketserver` has the TCP and UDP servers, the stream and datagram handlers and
`ForkingMixIn`. The threading mix-ins and the servers on Unix sockets are not
there. `shutdown` stops `serve_forever` at its next look, half a second at most,
and does not wait for it.

## `random` for Nil Python

The whole module: the functions, `Random` with a state of its own,
`SystemRandom`, and every distribution. The generator is CPython's (Mersenne
Twister), seeded the same way, so a seeded program draws the same numbers as
CPython 3.13.

```python
import random

random.seed(7)
print(random.randint(1, 100), random.randint(1, 100))
r = random.Random("a name")
x = [1, 2, 3, 4]
r.shuffle(x)
print(x, r.sample(range(100), 3), r.choices("abc", [1, 5, 2], k=4))
```

```text
42 20
[2, 3, 4, 1] [90, 81, 80] ['b', 'b', 'b', 'b']
```

CPython prints the same. A distribution that goes through `log` or `exp`
(`gauss`, `expovariate`, `gammavariate` and so on) can differ in the last digit.

## `shutil` and `zipfile` for Nil Python

- `shutil`: `copy`, `copy2`, `copyfile`, `copyfileobj`, `copymode`, `copystat`,
  `copytree`, `ignore_patterns`, `move`, `rmtree`, `chown`, `which`,
  `get_terminal_size`. There is no `make_archive`, `unpack_archive` or
  `disk_usage`.
- `zipfile`: `ZipFile`, `ZipInfo`, `is_zipfile`, `BadZipFile`, for stored and
  deflated members, ZIP64 included. The compressed bytes differ from CPython's.

```python
import zipfile

with zipfile.ZipFile("notes.zip", "w", zipfile.ZIP_DEFLATED) as z:
    z.writestr("hello.txt", "Hello")
with zipfile.ZipFile("notes.zip") as z:
    print(z.namelist(), z.read("hello.txt"))
```

`str.encode` and `bytes.decode` know UTF-8, UTF-16, UTF-32, ASCII, Latin-1 and
the common one-byte sets: `cp437`, `cp850`, `cp852`, `cp866`, `cp1250` to
`cp1254`, `iso8859-2`, `-5`, `-7`, `-9`, `-15`, `koi8-r` and `mac_roman`.

## `zlib` and `gzip` for Nil Python

- `zlib`: `compress`, `decompress`, `compressobj`, `decompressobj`, `crc32`,
  `adler32`, for zlib, gzip and bare deflate streams (`wbits`). The compressed
  bytes differ from CPython's; any zlib reads them. `compressobj` takes a `zdict`
  and copies nothing from it.
- `gzip`: `open`, `GzipFile`, `compress`, `decompress`, `BadGzipFile`, in binary
  and text mode.

```python
import gzip

with gzip.open("log.gz", "wt", encoding="utf-8") as f:
    f.write("first\nsecond\n")
with gzip.open("log.gz", "rt", encoding="utf-8") as f:
    for line in f:
        print(line, end="")
```

## `unittest` for Nil Python

`TestCase` with its assertions, fixtures, cleanups and subtests, `skip`,
`skipIf`, `skipUnless`, `expectedFailure`, suites, the loader, the text runner and
`main()` with `-v`, `-q`, `-f`, `-k` and test names. A compiled program has no
source lines, so a failure shows its message without the lines of the traceback.
There is no `unittest.mock`, no discovery of test files and no
`IsolatedAsyncioTestCase`.

```python
import unittest

class TestWords(unittest.TestCase):
    def test_split(self):
        self.assertEqual("a b".split(), ["a", "b"])

if __name__ == "__main__":
    unittest.main()
```

## `tomllib` for Nil Python

`loads`, `load` and `TOMLDecodeError`, for TOML 1.0.

```python
import tomllib

doc = tomllib.loads("[server]\nports = [80, 443]")
print(doc["server"]["ports"])
```

## `decimal` and `difflib` for Nil Python

- `decimal`: `Decimal` with every operator and method, `Context` with precision,
  rounding, traps and flags, `localcontext()`. Each thread has its own context.
- `difflib`: `SequenceMatcher`, `get_close_matches`, `unified_diff`,
  `context_diff`, `ndiff`, `restore`, `diff_bytes`. There is no `HtmlDiff`.

```python
from decimal import Decimal, localcontext
import difflib

with localcontext() as c:
    c.prec = 40
    print(Decimal(2).sqrt())
print(difflib.get_close_matches("appel", ["ape", "apple", "peach"]))
```

## `fractions`, `graphlib`, `platform` and the terminal modules for Nil Python

- `fractions`: `Fraction`, whole, with its formatting.
- `graphlib`: `TopologicalSorter` and `CycleError`.
- `platform`: what `uname` knows, and `freedesktop_os_release`.
  `platform.libc_ver()` is empty, since a program built here carries no C library.
- `termios`, `tty` and `fcntl`: terminal settings, `ioctl`, `flock`, `lockf`.
- `getpass`: `getpass` and `getuser`.

```python
from fractions import Fraction
from graphlib import TopologicalSorter
import platform

print(Fraction(3, 4) + Fraction("0.1"), Fraction(1.5), Fraction(22, 7).limit_denominator(5))
print(list(TopologicalSorter({"link": ["build"], "build": ["fetch"]}).static_order()))
print(platform.system())
```

```text
17/20 3/2 16/5
['fetch', 'build', 'link']
Linux
```

CPython prints the same.

## `collections`: `Counter` and `deque`

`Counter` (with `most_common`) and `deque`, imported by name.

```python
from collections import Counter, deque

c = Counter("abracadabra")
print(c.most_common(2))
d = deque([1, 2, 3])
d.appendleft(0)
d.append(4)
print(d.popleft(), d.pop(), len(d))
```

```text
[('a', 5), ('b', 2)]
0 4 3
```

CPython prints the same.

`OrderedDict`, `defaultdict`, `namedtuple`, `ChainMap`, `UserDict`, `UserList`
and `UserString` are there too, with `from collections import ...` and as
`collections.ChainMap`.

## `html`: escaping text for HTML

`html.escape(s, quote=True)` and `html.unescape(s)`.

```python
import html

s = "<a href=\"x\">Tom & 'Jerry'</a>"
print(html.escape(s))
print(html.escape(s, False))
print(html.unescape("&lt;b&gt; &amp; &quot;q&quot; &#39;s&#39; &#65;&#x42;"))
print(html.unescape("caf&eacute; &copy; &nbsp;x &bogus;"))
```

```text
&lt;a href=&quot;x&quot;&gt;Tom &amp; &#x27;Jerry&#x27;&lt;/a&gt;
&lt;a href="x"&gt;Tom &amp; 'Jerry'&lt;/a&gt;
<b> & "q" 's' AB
café ©  x &bogus;
```

CPython prints the same lines. `unescape` knows all names of the HTML
standard; `html.entities` has them as dictionaries (`html5`,
`name2codepoint`, `codepoint2name`).

## `html.parser`: reading HTML

`HTMLParser` calls a method of yours for every tag, text and comment. Feed it
the document in one or more pieces, then call `close()`.

```python
from html.parser import HTMLParser

class Links(HTMLParser):
    def handle_starttag(self, tag, attrs):
        if tag == "a":
            print(dict(attrs)["href"])

p = Links()
p.feed('<p>See <a href="/one">one</a> and <a href="/two?a&amp;b">two</a>.')
p.close()
```

```text
/one
/two?a&b
```

## `plistlib` and `netrc`: two file formats

`plistlib` reads and writes Apple property lists, as XML and as binary
(`load`, `loads`, `dump`, `dumps`, `UID`). `netrc.netrc(file)` reads a
`.netrc` file; `authenticators(host)` answers `(login, account, password)`.

## `markdown`: README-shaped Markdown to HTML

`markdown.markdown(text)` renders a subset: ATX headings (`#`), paragraphs,
fenced and indented code, flat unordered and ordered lists, blockquotes,
horizontal rules, and the inline forms for code, strong, emphasis, links and
bare URLs. The `extensions` argument is accepted. Of the extensions, `nl2br` works (a
line break becomes `<br />`) and the unit's source says `toc` adds heading
`id`s; the rest change nothing, and fenced code renders with or without
`fenced_code`.

````python
import markdown

text = """# Title

Some *emphasis*, **strong** and `code`, with [a link](https://example.org).

- one
- two

Para between.

1. first
2. second

> quoted

```
x = 1
```

---
"""
print(markdown.markdown(text, extensions=["fenced_code"]))
````

```text
<h1>Title</h1>
<p>Some <em>emphasis</em>, <strong>strong</strong> and <code>code</code>, with <a href="https://example.org">a link</a>.</p>
<ul>
<li>one</li>
<li>two</li>
</ul>
<p>Para between.</p>
<ol>
<li>first</li>
<li>second</li>
</ol>
<blockquote><p>quoted</p></blockquote>
<pre><code>x = 1
</code></pre>
<hr />
```

Python-Markdown 3.11 gives the same HTML, except that it puts the blockquote on
three lines (`<blockquote>`, `<p>quoted</p>`, `</blockquote>`); a browser
shows the two the same.

Where it differs from Python-Markdown:

- Tables, reference links (`[text][1]`) and setext headings (a line
  underlined with `===`) come out as literal text in a paragraph. A raw HTML
  block is escaped: `<div>raw</div>` shows as text, where Python-Markdown
  passes it through.
- A nested list is flattened: the inner item becomes a sibling of the outer
  one.
- A bulleted list followed directly by a numbered one, with no paragraph
  between, stays two lists. Python-Markdown merges them into one.

## `subprocess`: running other programs

`run`, `call`, `check_call`, `check_output`, `getoutput` and `Popen`, with
`capture_output`, `input`, `timeout`, `check`, `cwd`, `env` and `shell`.
`stdout`, `stderr` and `stdin` take `PIPE`, `DEVNULL`, an open file or a
descriptor, and `stderr` takes `STDOUT` too.

```python
import subprocess

r = subprocess.run(["/bin/sh", "-c", "exit 3"])
print("run:", r.returncode)
print("call:", subprocess.call(["/bin/true"]))
p = subprocess.Popen(["/bin/sh", "-c", "exit 5"])
print("wait:", p.wait())
p = subprocess.Popen(["/bin/sleep", "0.2"], stdout=subprocess.DEVNULL)
print("poll:", p.poll(), p.wait())
```

```text
run: 3
call: 0
wait: 5
poll: None 0
```

CPython prints the same.

Where it differs from CPython, on v451:

- **On v451, give the program's full path.** The first item is not looked up
  in `PATH`: `subprocess.run(["sh", "-c", "exit 3"])` returns 127 and
  `subprocess.call(["true"])` returns 127, where CPython finds `/bin/sh` and
  `/bin/true` and returns 3 and 0. Fixed after v451 (8356b05c2a): the program
  is looked up in `PATH`, and those two calls return 3 and 0.
- On v451 there is no way to read a child's output: `capture_output=`,
  `check_output`, `communicate` and `stdout=subprocess.PIPE` came after it.
- On v451 `stderr=subprocess.DEVNULL` is accepted but not honoured: the child's
  standard error still reaches the terminal.

## Next

- [Standard library](./index.md)
- [Nil Python](../targets/nil-python.md)
- [Known issues](../reference/known-issues.md)
