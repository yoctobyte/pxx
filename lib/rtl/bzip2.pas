{ SPDX-License-Identifier: 0BSD }
unit bzip2;
{ The bzip2 format, both ways, a piece at a time.

  A block of up to 900 KB goes through: runs of 4 to 255 equal bytes shortened,
  the Burrows-Wheeler transform, move to front, runs of zeros in two symbols,
  and up to six Huffman tables, one chosen for every fifty symbols. }

{$mode objfpc}{$H+}

interface

type
  PBzInt = ^LongInt;
  TBzBytes = array of Byte;
  TBzInts = array of LongInt;

  TBzEncoder = class
  private
    FLevel, FBlockMax: Integer;
    FBlock: TBzBytes;            { the block, its runs shortened }
    FN: Integer;
    FRunCh, FRunLen: Integer;    { the run at the end that is not in FBlock yet }
    FCrc, FAll: LongWord;
    FAcc: LongWord;              { bits not written yet, the highest first }
    FAccN: Integer;
    FUsed: array[0..255] of Boolean;
    FStarted: Boolean;
    FPtr, FRank: TBzInts;
    procedure PutByte(b: Integer);
    procedure Bits(n: Integer; v: LongWord);
    procedure FlushRun;
    procedure SortBlock;
    procedure SortRange(lo, hi, h: Integer);
    procedure WriteBlock;
  public
    Output: TBzBytes;            { what is ready: OutLen bytes, the caller's to take }
    OutLen: Integer;
    constructor Create(level: Integer);
    procedure Add(p: Pointer; count: Integer);
    procedure Finish;
  end;

  TBzTable = record
    minLen, maxLen: Integer;
    limit, base: array[0..21] of LongInt;
    perm: array[0..257] of Word;
    fast: array[0..1023] of Word;     { by the next ten bits: length * 512 + symbol }
  end;

  TBzDecoder = class
  private
    FIn: TBzBytes;
    FInLen, FPos: Integer;       { the bytes given and where the next bit is taken }
    FAcc: LongWord;
    FAccN: Integer;
    FShort: Boolean;             { a read ran past the input }
    FState, FLevel: Integer;
    FTT: array of LongWord;
    FCrc, FWant, FAll: LongWord;
    FOrig, FCount: Integer;
    FTabs: array[0..5] of TBzTable;
    FSel: array[0..18001] of Byte;
    FNSel, FSelAt, FLeft, FEnd: Integer;
    FMtf: array[0..255] of Byte;
    FRun, FRunBit: Integer;
    FFreq: array[0..255] of LongInt;
    FTPos: LongWord;             { writing the block out }
    FDone, FSame, FLast, FRep: Integer;
    FRand: Boolean;
    FRandAt, FRandLeft: Integer;
    function Get(n: Integer): LongWord;
    procedure Mark(out p, n: Integer; out a: LongWord);
    procedure Back(p, n: Integer; a: LongWord);
    function Tables: Boolean;
    function Symbols: Boolean;
    procedure Prepare;
    procedure Bad;
  public
    Output: TBzBytes;
    OutLen: Integer;
    Eof: Boolean;
    Error: Boolean;              { the data is not bzip2, or damaged }
    constructor Create;
    procedure Feed(p: Pointer; count: Integer);
    { decode into Output until it holds maxOut bytes (no bound when negative) or
      the input is used up; True when there may be more without new input }
    function Run(maxOut: Integer): Boolean;
    { the bytes behind the end of the stream }
    function RestAt: Integer;
    function RestLen: Integer;
    function RestByte(i: Integer): Byte;
  end;

implementation

var
  CrcTab: array[0..255] of LongWord;
  CrcReady: Boolean;

const
  { the block magic and the end magic, 24 bits each half }
  BLOCK_HI = $314159; BLOCK_LO = $265359;
  END_HI = $177245; END_LO = $385090;
  GROUP = 50;

{ the lengths after which a "randomised" block, made by versions before 1.0,
  has a bit flipped }
  RNums: array[0..511] of Word = (
    619,720,127,481,931,816,813,233,566,247,985,724,205,454,863,491,741,242,949,214,733,859,335,708,621,574,73,654,730,472,
    419,436,278,496,867,210,399,680,480,51,878,465,811,169,869,675,611,697,867,561,862,687,507,283,482,129,807,591,733,623,
    150,238,59,379,684,877,625,169,643,105,170,607,520,932,727,476,693,425,174,647,73,122,335,530,442,853,695,249,445,515,
    909,545,703,919,874,474,882,500,594,612,641,801,220,162,819,984,589,513,495,799,161,604,958,533,221,400,386,867,600,782,
    382,596,414,171,516,375,682,485,911,276,98,553,163,354,666,933,424,341,533,870,227,730,475,186,263,647,537,686,600,224,
    469,68,770,919,190,373,294,822,808,206,184,943,795,384,383,461,404,758,839,887,715,67,618,276,204,918,873,777,604,560,
    951,160,578,722,79,804,96,409,713,940,652,934,970,447,318,353,859,672,112,785,645,863,803,350,139,93,354,99,820,908,
    609,772,154,274,580,184,79,626,630,742,653,282,762,623,680,81,927,626,789,125,411,521,938,300,821,78,343,175,128,250,
    170,774,972,275,999,639,495,78,352,126,857,956,358,619,580,124,737,594,701,612,669,112,134,694,363,992,809,743,168,974,
    944,375,748,52,600,747,642,182,862,81,344,805,988,739,511,655,814,334,249,515,897,955,664,981,649,113,974,459,893,228,
    433,837,553,268,926,240,102,654,459,51,686,754,806,760,493,403,415,394,687,700,946,670,656,610,738,392,760,799,887,653,
    978,321,576,617,626,502,894,679,243,440,680,879,194,572,640,724,926,56,204,700,707,151,457,449,797,195,791,558,945,679,
    297,59,87,824,713,663,412,693,342,606,134,108,571,364,631,212,174,643,304,329,343,97,430,751,497,314,983,374,822,928,
    140,206,73,263,980,736,876,478,430,305,170,514,364,692,829,82,855,953,676,246,369,970,294,750,807,827,150,790,288,923,
    804,378,215,828,592,281,565,555,710,82,896,831,547,261,524,462,293,465,502,56,661,821,976,991,658,869,905,758,745,193,
    768,550,608,933,378,286,215,979,792,961,61,688,793,644,986,403,106,366,905,644,372,567,466,434,645,210,389,550,919,135,
    780,773,635,389,707,100,626,958,165,504,920,176,193,713,857,265,203,50,668,108,645,990,626,197,510,357,358,850,858,364,
    936,638);

procedure MakeCrc;
var i, k: Integer; c: LongWord;
begin
  for i := 0 to 255 do
  begin
    c := LongWord(i) shl 24;
    for k := 1 to 8 do
      if (c and $80000000) <> 0 then c := (c shl 1) xor $04C11DB7 else c := c shl 1;
    CrcTab[i] := c;
  end;
  CrcReady := True;
end;

{ ---- writing ---- }

constructor TBzEncoder.Create(level: Integer);
begin
  if not CrcReady then MakeCrc;
  FLevel := level;
  FBlockMax := level * 100000 - 19;
  SetLength(FBlock, level * 100000 + 8);
  FRunCh := -1;
  FCrc := $FFFFFFFF;
end;

procedure TBzEncoder.PutByte(b: Integer);
begin
  if OutLen >= Length(Output) then SetLength(Output, Length(Output) * 2 + 4096);
  Output[OutLen] := b;
  Inc(OutLen);
end;

procedure TBzEncoder.Bits(n: Integer; v: LongWord);
begin
  { at most 24 at a time: seven may be waiting }
  FAcc := FAcc or (v shl (32 - FAccN - n));
  FAccN := FAccN + n;
  while FAccN >= 8 do
  begin
    PutByte(FAcc shr 24);
    FAcc := FAcc shl 8;
    FAccN := FAccN - 8;
  end;
end;

procedure TBzEncoder.FlushRun;
var i, c: Integer;
begin
  if FRunCh < 0 then Exit;
  c := FRunCh;
  for i := 1 to FRunLen do FCrc := (FCrc shl 8) xor CrcTab[(FCrc shr 24) xor LongWord(c)];
  FUsed[c] := True;
  i := FRunLen;
  if i > 4 then i := 4;
  while i > 0 do begin FBlock[FN] := c; Inc(FN); Dec(i); end;
  if FRunLen >= 4 then
  begin
    FBlock[FN] := FRunLen - 4;
    Inc(FN);
    FUsed[FRunLen - 4] := True;
  end;
  FRunCh := -1;
  FRunLen := 0;
end;

procedure TBzEncoder.Add(p: Pointer; count: Integer);
var i, c: Integer; q: PByte;
begin
  q := PByte(p);
  for i := 0 to count - 1 do
  begin
    if FN >= FBlockMax then WriteBlock;     { the run goes into the next one }
    c := q[i];
    if (c = FRunCh) and (FRunLen < 255) then Inc(FRunLen)
    else
    begin
      if FRunLen = 1 then
      begin
        FCrc := (FCrc shl 8) xor CrcTab[(FCrc shr 24) xor LongWord(FRunCh)];
        FUsed[FRunCh] := True;
        FBlock[FN] := FRunCh;
        Inc(FN);
      end
      else FlushRun;
      FRunCh := c;
      FRunLen := 1;
    end;
  end;
end;

{ Order the rotations at lo..hi of FPtr by the ranks h further on. A group of
  equals gets the place of its last as its rank; one alone is done, which a
  negative number in FPtr says. }
procedure TBzEncoder.SortRange(lo, hi, h: Integer);
var P, R: PBzInt; i, j, k, m, t, x, a, b, n: Integer;
begin
  P := PBzInt(@FPtr[0]);
  R := PBzInt(@FRank[0]);
  n := FN;
  while lo <= hi do
  begin
    if hi - lo < 7 then
    begin
      { the smallest ones to the front, again and again }
      while lo <= hi do
      begin
        a := lo;
        x := P[lo] + h; if x >= n then x := x - n; x := R[x];
        for i := lo + 1 to hi do
        begin
          k := P[i] + h; if k >= n then k := k - n; k := R[k];
          if k < x then
          begin
            x := k;
            t := P[i]; P[i] := P[lo]; P[lo] := t;
            a := lo;
          end
          else if k = x then
          begin
            Inc(a);
            t := P[i]; P[i] := P[a]; P[a] := t;
          end;
        end;
        for m := lo to a do R[P[m]] := a;
        if a = lo then P[lo] := -1;
        lo := a + 1;
      end;
      Exit;
    end;
    { three parts around the middle one of three }
    a := P[lo] + h; if a >= n then a := a - n; a := R[a];
    b := P[(lo + hi) div 2] + h; if b >= n then b := b - n; b := R[b];
    x := P[hi] + h; if x >= n then x := x - n; x := R[x];
    if a > b then begin t := a; a := b; b := t; end;
    if b > x then b := x;
    if a > b then b := a;
    i := lo; j := lo; k := hi;
    while j <= k do
    begin
      x := P[j] + h; if x >= n then x := x - n; x := R[x];
      if x < b then
      begin
        t := P[i]; P[i] := P[j]; P[j] := t;
        Inc(i); Inc(j);
      end
      else if x > b then
      begin
        t := P[j]; P[j] := P[k]; P[k] := t;
        Dec(k);
      end
      else Inc(j);
    end;
    if i > lo then SortRange(lo, i - 1, h);
    for m := i to k do R[P[m]] := k;
    if i = k then P[i] := -1;
    lo := k + 1;
  end;
end;

{ FPtr: the rotations of the block in order. By their first two bytes, then by
  twice as many each round, only the groups that are still equal
  (Larsson and Sadakane). }
procedure TBzEncoder.SortBlock;
var cnt: TBzInts; i, j, h, n, c, s, e, run: Integer; open: Boolean;
begin
  n := FN;
  if Length(FPtr) < n then
  begin
    SetLength(FPtr, Length(FBlock));
    SetLength(FRank, Length(FBlock));
  end;
  SetLength(cnt, 65537);
  for i := 0 to 65536 do cnt[i] := 0;
  for i := 0 to n - 1 do
  begin
    j := i + 1; if j = n then j := 0;
    c := FBlock[i] * 256 + FBlock[j];
    Inc(cnt[c + 1]);
  end;
  for i := 1 to 65536 do cnt[i] := cnt[i] + cnt[i - 1];
  { cnt[c]: where those with c start }
  for i := 0 to n - 1 do
  begin
    j := i + 1; if j = n then j := 0;
    FRank[i] := cnt[FBlock[i] * 256 + FBlock[j] + 1] - 1;
  end;
  for i := n - 1 downto 0 do
  begin
    { from the end of its group down: the next group's start, counted down }
    j := i + 1; if j = n then j := 0;
    c := FBlock[i] * 256 + FBlock[j] + 1;
    Dec(cnt[c]);
    FPtr[cnt[c]] := i;
  end;
  i := 0;
  while i < n do
  begin
    e := FRank[FPtr[i]];
    if e = i then FPtr[i] := -1;
    i := e + 1;
  end;
  h := 2;
  open := True;
  while open do
  begin
    open := False;
    i := 0;
    run := -1;                          { where a row of done ones begins }
    while i < n do
      if FPtr[i] < 0 then
      begin
        s := -FPtr[i];
        if run < 0 then run := i else FPtr[run] := FPtr[run] - s;
        i := i + s;
      end
      else
      begin
        run := -1;
        e := FRank[FPtr[i]];
        if h >= n then
          FPtr[e] := i                  { the block repeats itself }
        else
        begin
          SortRange(i, e, h);
          open := True;
        end;
        i := e + 1;
      end;
    if h < n then h := h * 2;
    if h > n then h := n;
  end;
  { any order will do among those: the last one first, as others have it }
  for i := n - 1 downto 0 do
  begin
    e := FRank[i];
    if FPtr[e] >= 0 then begin FRank[i] := FPtr[e]; Inc(FPtr[e]); end;
  end;
  for i := 0 to n - 1 do FPtr[FRank[i]] := i;
end;

type
  TBzLens = array[0..257] of Byte;
  TBzFreq = array[0..257] of LongInt;

{ Huffman code lengths for the frequencies, none over 17: when one is, the
  frequencies are evened out and it is done again. }
procedure CodeLengths(var len: TBzLens; const freq: TBzFreq; count: Integer);
var heap: array[0..260] of Integer; w: array[0..520] of LongInt; up: array[0..520] of Integer;
    i, j, k, nodes, nh, n1, n2, d: Integer; again: Boolean;

  procedure Rise(z: Integer);
  var t: Integer;
  begin
    t := heap[z];
    while w[t] < w[heap[z shr 1]] do
    begin
      heap[z] := heap[z shr 1];
      z := z shr 1;
    end;
    heap[z] := t;
  end;

  procedure Sink;
  var z, y, t: Integer;
  begin
    z := 1;
    t := heap[1];
    while True do
    begin
      y := z * 2;
      if y > nh then Break;
      if (y < nh) and (w[heap[y + 1]] < w[heap[y]]) then Inc(y);
      if w[t] < w[heap[y]] then Break;
      heap[z] := heap[y];
      z := y;
    end;
    heap[z] := t;
  end;

begin
  { a weight is the frequency, and in the low eight bits the depth below it }
  for i := 0 to count - 1 do
    if freq[i] = 0 then w[i + 1] := 256 else w[i + 1] := freq[i] * 256;
  repeat
    nodes := count;
    nh := 0;
    heap[0] := 0; w[0] := 0; up[0] := -2;
    for i := 1 to count do
    begin
      up[i] := -1;
      Inc(nh);
      heap[nh] := i;
      Rise(nh);
    end;
    while nh > 1 do
    begin
      n1 := heap[1]; heap[1] := heap[nh]; Dec(nh); Sink;
      n2 := heap[1]; heap[1] := heap[nh]; Dec(nh); Sink;
      Inc(nodes);
      up[n1] := nodes;
      up[n2] := nodes;
      d := w[n1] and 255;
      if (w[n2] and 255) > d then d := w[n2] and 255;
      w[nodes] := ((w[n1] and not 255) + (w[n2] and not 255)) or (d + 1);
      up[nodes] := -1;
      Inc(nh);
      heap[nh] := nodes;
      Rise(nh);
    end;
    again := False;
    for i := 1 to count do
    begin
      j := 0;
      k := i;
      while up[k] >= 0 do begin k := up[k]; Inc(j); end;
      len[i - 1] := j;
      if j > 17 then again := True;
    end;
    if again then
      for i := 1 to count do w[i] := (1 + (w[i] shr 8) div 2) shl 8;
  until not again;
end;

procedure TBzEncoder.WriteBlock;
var mtf: array of Word; freq: TBzFreq; order, seq: array[0..255] of Byte;
    nMtf, nUsed, eob, alpha, groups, i, j, k, t, c, prev, zeros, origin, part, first, last, left, want, got,
    best, bestCost, cost, nSel, a, b: Integer;
    lens: array[0..5] of TBzLens; codes: array[0..257] of LongInt; tf: array[0..5] of TBzFreq;
    all: array[0..5, 0..257] of LongInt; sel: array of Byte; crc: LongWord; pass: Integer;

  procedure Sym(v: Integer);
  begin
    mtf[nMtf] := v;
    Inc(nMtf);
    Inc(freq[v]);
  end;

  procedure Zeros2;
  begin
    { the number of zeros in digits 1 and 2, the lowest first }
    while zeros > 0 do
    begin
      if (zeros and 1) = 1 then begin Sym(0); zeros := (zeros - 1) div 2; end
      else begin Sym(1); zeros := (zeros - 2) div 2; end;
    end;
  end;

begin
  if not FStarted then
  begin
    Bits(24, $425A68);                  { BZh }
    Bits(8, 48 + FLevel);
    FStarted := True;
  end;
  if FN = 0 then Exit;
  crc := not FCrc;
  FAll := ((FAll shl 1) or (FAll shr 31)) xor crc;
  SortBlock;

  nUsed := 0;
  for i := 0 to 255 do
    if FUsed[i] then begin seq[i] := nUsed; order[nUsed] := nUsed; Inc(nUsed); end;
  eob := nUsed + 1;
  alpha := nUsed + 2;
  for i := 0 to 257 do freq[i] := 0;
  SetLength(mtf, FN + 1);
  nMtf := 0;
  zeros := 0;
  origin := 0;
  for i := 0 to FN - 1 do
  begin
    j := FPtr[i];
    if j = 0 then begin origin := i; j := FN; end;
    c := seq[FBlock[j - 1]];
    if order[0] = c then Inc(zeros)
    else
    begin
      if zeros > 0 then Zeros2;
      prev := order[0];
      k := 0;
      while prev <> c do
      begin
        Inc(k);
        t := order[k]; order[k] := prev; prev := t;
      end;
      order[0] := c;
      Sym(k + 1);
    end;
  end;
  if zeros > 0 then Zeros2;
  Sym(eob);

  if nMtf < 200 then groups := 2
  else if nMtf < 600 then groups := 3
  else if nMtf < 1200 then groups := 4
  else if nMtf < 2400 then groups := 5
  else groups := 6;
  { to begin with each table is good at a share of the symbols of its own }
  part := groups;
  left := nMtf;
  first := 0;
  while part > 0 do
  begin
    want := left div part;
    last := first - 1;
    got := 0;
    while (got < want) and (last < alpha - 1) do begin Inc(last); got := got + freq[last]; end;
    if (last > first) and (part <> groups) and (part <> 1) and ((groups - part) mod 2 = 1) then
    begin
      got := got - freq[last];
      Dec(last);
    end;
    for i := 0 to alpha - 1 do
      if (i >= first) and (i <= last) then lens[part - 1][i] := 0 else lens[part - 1][i] := 15;
    Dec(part);
    first := last + 1;
    left := left - got;
  end;
  SetLength(sel, nMtf div GROUP + 2);
  for pass := 1 to 4 do
  begin
    for t := 0 to groups - 1 do
      for i := 0 to alpha - 1 do tf[t][i] := 0;
    nSel := 0;
    a := 0;
    while a < nMtf do
    begin
      b := a + GROUP - 1;
      if b >= nMtf then b := nMtf - 1;
      best := 0;
      bestCost := 999999999;
      for t := 0 to groups - 1 do
      begin
        cost := 0;
        for i := a to b do cost := cost + lens[t][mtf[i]];
        if cost < bestCost then begin bestCost := cost; best := t; end;
      end;
      sel[nSel] := best;
      Inc(nSel);
      for i := a to b do Inc(tf[best][mtf[i]]);
      a := b + 1;
    end;
    for t := 0 to groups - 1 do CodeLengths(lens[t], tf[t], alpha);
  end;

  Bits(24, BLOCK_HI); Bits(24, BLOCK_LO);
  Bits(16, crc shr 16); Bits(16, crc and $FFFF);
  Bits(1, 0);
  Bits(24, origin);
  for i := 0 to 15 do
  begin
    k := 0;
    for j := 0 to 15 do if FUsed[i * 16 + j] then k := 1;
    Bits(1, k);
  end;
  for i := 0 to 15 do
  begin
    k := 0;
    for j := 0 to 15 do if FUsed[i * 16 + j] then k := 1;
    if k = 1 then
      for j := 0 to 15 do Bits(1, Ord(FUsed[i * 16 + j]));
  end;
  Bits(3, groups);
  Bits(15, nSel);
  for i := 0 to groups - 1 do order[i] := i;
  for i := 0 to nSel - 1 do
  begin
    c := sel[i];
    j := 0;
    while order[j] <> c do Inc(j);
    for k := j downto 1 do order[k] := order[k - 1];
    order[0] := c;
    for k := 1 to j do Bits(1, 1);
    Bits(1, 0);
  end;
  for t := 0 to groups - 1 do
  begin
    c := lens[t][0];
    Bits(5, c);
    for i := 0 to alpha - 1 do
    begin
      while c < lens[t][i] do begin Bits(2, 2); Inc(c); end;
      while c > lens[t][i] do begin Bits(2, 3); Dec(c); end;
      Bits(1, 0);
    end;
    k := 0;
    for j := 1 to 20 do
    begin
      for i := 0 to alpha - 1 do
        if lens[t][i] = j then begin all[t, i] := k; Inc(k); end;
      k := k * 2;
    end;
  end;
  j := 0;
  a := 0;
  while a < nMtf do
  begin
    b := a + GROUP - 1;
    if b >= nMtf then b := nMtf - 1;
    t := sel[j];
    Inc(j);
    for i := a to b do Bits(lens[t][mtf[i]], all[t, mtf[i]]);
    a := b + 1;
  end;

  FN := 0;
  FCrc := $FFFFFFFF;
  for i := 0 to 255 do FUsed[i] := False;
end;

procedure TBzEncoder.Finish;
begin
  FlushRun;
  WriteBlock;
  Bits(24, END_HI); Bits(24, END_LO);
  Bits(16, FAll shr 16); Bits(16, FAll and $FFFF);
  if FAccN > 0 then Bits(8 - FAccN, 0);
end;

{ ---- taking it apart ---- }

constructor TBzDecoder.Create;
begin
  if not CrcReady then MakeCrc;
end;

procedure TBzDecoder.Bad;
begin
  Error := True;
end;

procedure TBzDecoder.Feed(p: Pointer; count: Integer);
var i, n: Integer; q: PByte;
begin
  { what is used up goes first }
  if FPos > 0 then
  begin
    n := FInLen - FPos;
    for i := 0 to n - 1 do FIn[i] := FIn[FPos + i];
    FInLen := n;
    FPos := 0;
  end;
  if FInLen + count > Length(FIn) then SetLength(FIn, FInLen + count);
  q := PByte(p);
  for i := 0 to count - 1 do FIn[FInLen + i] := q[i];
  FInLen := FInLen + count;
end;

function TBzDecoder.RestAt: Integer;
begin
  Result := FPos - FAccN div 8;
end;

function TBzDecoder.RestLen: Integer;
begin
  Result := FInLen - FPos + FAccN div 8;
end;

function TBzDecoder.RestByte(i: Integer): Byte;
begin
  i := i - FAccN div 8;
  if i < 0 then
    { the first ones may be among the bits taken in already }
    Result := (FAcc shl (FAccN mod 8) shr (24 - 8 * (i + FAccN div 8))) and 255
  else
    Result := FIn[FPos + i];
end;

procedure TBzDecoder.Mark(out p, n: Integer; out a: LongWord);
begin
  p := FPos; n := FAccN; a := FAcc;
end;

procedure TBzDecoder.Back(p, n: Integer; a: LongWord);
begin
  FPos := p; FAccN := n; FAcc := a;
  FShort := False;
end;

{ the next n bits, 1 to 24; FShort when they are not there yet }
function TBzDecoder.Get(n: Integer): LongWord;
begin
  while (FAccN < n) and (FPos < FInLen) do
  begin
    FAcc := FAcc or (LongWord(FIn[FPos]) shl (24 - FAccN));
    Inc(FPos);
    FAccN := FAccN + 8;
  end;
  if FAccN < n then
  begin
    FShort := True;
    Result := 0;
    Exit;
  end;
  Result := FAcc shr (32 - n);
  FAcc := FAcc shl n;
  FAccN := FAccN - n;
end;

{ What stands in front of a block's symbols. False when it is not all there. }
function TBzDecoder.Tables: Boolean;
var used: array[0..15] of Boolean; i, j, k, t, n, groups, c, len, code: Integer; pos: array[0..5] of Byte;
    lens: array[0..257] of Byte; e: Integer; v: Byte;
begin
  Result := False;
  FRand := Get(1) = 1;
  FOrig := Get(24);
  for i := 0 to 15 do used[i] := Get(1) = 1;
  n := 0;
  for i := 0 to 15 do
    if used[i] then
      for j := 0 to 15 do
        if Get(1) = 1 then begin FMtf[n] := i * 16 + j; Inc(n); end;
  if FShort then Exit;
  if n = 0 then begin Bad; Exit; end;
  FEnd := n + 1;
  groups := Get(3);
  FNSel := Get(15);
  if FShort then Exit;
  if (groups < 2) or (groups > 6) or (FNSel < 1) then begin Bad; Exit; end;
  for i := 0 to groups - 1 do pos[i] := i;
  for i := 0 to FNSel - 1 do
  begin
    j := 0;
    while Get(1) = 1 do
    begin
      Inc(j);
      if j >= groups then begin Bad; Exit; end;
    end;
    if FShort then Exit;
    v := pos[j];
    while j > 0 do begin pos[j] := pos[j - 1]; Dec(j); end;
    pos[0] := v;
    { some writers give more than can be of use }
    if i <= High(FSel) then FSel[i] := v;
  end;
  if FNSel > High(FSel) + 1 then FNSel := High(FSel) + 1;
  for t := 0 to groups - 1 do
  begin
    c := Get(5);
    for i := 0 to n + 1 do
    begin
      while True do
      begin
        if FShort then Exit;
        if (c < 1) or (c > 20) then begin Bad; Exit; end;
        if Get(1) = 0 then Break;
        if Get(1) = 0 then Inc(c) else Dec(c);
      end;
      if FShort then Exit;
      lens[i] := c;
    end;
    with FTabs[t] do
    begin
      minLen := 32; maxLen := 0;
      for i := 0 to n + 1 do
      begin
        if lens[i] < minLen then minLen := lens[i];
        if lens[i] > maxLen then maxLen := lens[i];
      end;
      for i := 0 to 1023 do fast[i] := 0;
      for i := 0 to 257 do perm[i] := 0;
      for i := 0 to 21 do begin limit[i] := -1; base[i] := 0; end;
      code := 0;
      k := 0;
      for len := 1 to 20 do
      begin
        base[len] := code - k;
        for i := 0 to n + 1 do
          if lens[i] = len then
          begin
            perm[k] := i;
            if (len <= 10) and (code < (1 shl len)) then
              for e := code shl (10 - len) to ((code + 1) shl (10 - len)) - 1 do fast[e] := len * 512 + i;
            Inc(k);
            Inc(code);
          end;
        limit[len] := code - 1;
        code := code * 2;
      end;
    end;
  end;
  Result := True;
end;

{ The symbols up to the end of the block; False when the input ran out. }
function TBzDecoder.Symbols: Boolean;
var len, code, sym, j, e, c: Integer; tab: ^TBzTable; pp, nn, cap: Integer; aa: LongWord;
begin
  Result := False;
  cap := FLevel * 100000;
  if FSelAt < FNSel then tab := @FTabs[FSel[FSelAt]] else tab := @FTabs[0];
  while True do
  begin
    if FLeft = 0 then
    begin
      Inc(FSelAt);
      if FSelAt >= FNSel then begin Bad; Exit; end;
      tab := @FTabs[FSel[FSelAt]];
      FLeft := GROUP;
    end;
    while (FAccN <= 24) and (FPos < FInLen) do
    begin
      FAcc := FAcc or (LongWord(FIn[FPos]) shl (24 - FAccN));
      Inc(FPos);
      FAccN := FAccN + 8;
    end;
    e := tab^.fast[FAcc shr 22];
    if e <> 0 then begin len := e shr 9; sym := e and 511; end
    else
    begin
      len := tab^.minLen;
      code := FAcc shr (32 - len);
      while (len <= tab^.maxLen) and (code > tab^.limit[len]) do
      begin
        Inc(len);
        code := FAcc shr (32 - len);
      end;
      if len > tab^.maxLen then
      begin
        if FAccN < 20 then Exit;
        Bad;
        Exit;
      end;
      j := code - tab^.base[len];
      if (j < 0) or (j > 257) then
      begin
        if FAccN < 20 then Exit;
        Bad;
        Exit;
      end;
      sym := tab^.perm[j];
    end;
    if len > FAccN then Exit;            { made up of bits that are not there yet }
    FAcc := FAcc shl len;
    FAccN := FAccN - len;
    Dec(FLeft);
    if sym <= 1 then
    begin
      if FRunBit > 20 then begin Bad; Exit; end;
      FRun := FRun + (sym + 1) shl FRunBit;
      Inc(FRunBit);
      Continue;
    end;
    if FRun > 0 then
    begin
      if FCount + FRun > cap then begin Bad; Exit; end;
      c := FMtf[0];
      FFreq[c] := FFreq[c] + FRun;
      for j := FCount to FCount + FRun - 1 do FTT[j] := c;
      FCount := FCount + FRun;
      FRun := 0;
    end;
    FRunBit := 0;
    if sym = FEnd then begin Result := True; Exit; end;
    if FCount >= cap then begin Bad; Exit; end;
    j := sym - 1;
    c := FMtf[j];
    while j > 0 do begin FMtf[j] := FMtf[j - 1]; Dec(j); end;
    FMtf[0] := c;
    Inc(FFreq[c]);
    FTT[FCount] := c;
    Inc(FCount);
  end;
end;

{ From the last column of the sorted rotations to a chain through the text }
procedure TBzDecoder.Prepare;
var i, s, c: Integer;
begin
  if (FOrig < 0) or (FOrig >= FCount) then begin Bad; Exit; end;
  s := 0;
  for i := 0 to 255 do begin c := FFreq[i]; FFreq[i] := s; s := s + c; end;
  for i := 0 to FCount - 1 do
  begin
    c := FTT[i] and 255;
    FTT[FFreq[c]] := FTT[FFreq[c]] or (LongWord(i) shl 8);
    Inc(FFreq[c]);
  end;
  FTPos := FTT[FOrig] shr 8;
  FCrc := $FFFFFFFF;
  FDone := 0; FSame := 0; FLast := -1; FRep := 0;
  FRandAt := 0; FRandLeft := 0;
end;

function TBzDecoder.Run(maxOut: Integer): Boolean;
var pp, nn, i, c, cap: Integer; aa, a, b, crc, tp: LongWord;
begin
  Result := False;
  while not (Error or Eof) do
  begin
    Mark(pp, nn, aa);
    case FState of
      0:
        begin
          a := Get(24); b := Get(8);
          { what is wrong shows before all four are there }
          if FShort then begin Back(pp, nn, aa); Exit; end;
          if (a <> $425A68) or (b < 49) or (b > 57) then begin Bad; Exit; end;
          FLevel := b - 48;
          SetLength(FTT, FLevel * 100000);
          FState := 1;
        end;
      1:
        begin
          a := Get(24); b := Get(24);
          FWant := Get(16) shl 16;
          FWant := FWant or Get(16);
          if FShort then begin Back(pp, nn, aa); Exit; end;
          if (a = BLOCK_HI) and (b = BLOCK_LO) then FState := 2
          else if (a = END_HI) and (b = END_LO) then
          begin
            if FWant <> FAll then begin Bad; Exit; end;
            Eof := True;
          end
          else begin Bad; Exit; end;
        end;
      2:
        begin
          if not Tables then
          begin
            if not Error then Back(pp, nn, aa);
            Exit;
          end;
          for i := 0 to 255 do FFreq[i] := 0;
          FCount := 0; FRun := 0; FRunBit := 0;
          FSelAt := 0; FLeft := GROUP;
          FState := 3;
        end;
      3:
        begin
          if not Symbols then Exit;
          Prepare;
          FState := 4;
        end;
      4:
        begin
          crc := FCrc;
          tp := FTPos;
          while True do
          begin
            if OutLen + 256 > Length(Output) then SetLength(Output, Length(Output) * 2 + 8192);
            cap := Length(Output);
            if (maxOut >= 0) and (cap > maxOut) then cap := maxOut;
            while (FRep > 0) and (OutLen < cap) do
            begin
              Output[OutLen] := FLast;
              Inc(OutLen);
              crc := (crc shl 8) xor CrcTab[(crc shr 24) xor LongWord(FLast)];
              Dec(FRep);
            end;
            if FRep > 0 then
            begin
              if cap = maxOut then Break;
              Continue;
            end;
            if FDone >= FCount then Break;
            if OutLen >= cap then
            begin
              if cap = maxOut then Break;
              Continue;
            end;
            tp := FTT[tp];
            c := tp and 255;
            tp := tp shr 8;
            Inc(FDone);
            if FRand then
            begin
              if FRandLeft = 0 then
              begin
                FRandLeft := RNums[FRandAt];
                FRandAt := (FRandAt + 1) and 511;
              end;
              Dec(FRandLeft);
              if FRandLeft = 1 then c := c xor 1;
            end;
            if FSame = 4 then
            begin
              FRep := c;
              FSame := 0;
              Continue;
            end;
            if c = FLast then Inc(FSame) else begin FLast := c; FSame := 1; end;
            Output[OutLen] := c;
            Inc(OutLen);
            crc := (crc shl 8) xor CrcTab[(crc shr 24) xor LongWord(c)];
          end;
          FCrc := crc;
          FTPos := tp;
          if (FRep > 0) or (FDone < FCount) then begin Result := True; Exit; end;
          if (not crc) <> FWant then begin Bad; Exit; end;
          FAll := ((FAll shl 1) or (FAll shr 31)) xor FWant;
          FState := 1;
        end;
    end;
  end;
end;

end.
