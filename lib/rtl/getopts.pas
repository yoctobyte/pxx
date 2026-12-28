{ SPDX-License-Identifier: Zlib }
unit getopts;
{ Command line options read one by one, as C's getopt and getopt_long do;
  FPC's unit. feature-p-getopts-unit }
{$mode objfpc}{$H+}
interface

const
  No_Argument = 0;
  Required_Argument = 1;
  Optional_Argument = 2;
  EndOfOptions = #255;

type
  POption = ^TOption;
  TOption = record
    Name: string;
    Has_arg: Integer;
    Flag: PChar;
    Value: Char;
    procedure SetOption(const aName: string; AHas_Arg: Integer = 0; AFlag: PChar = nil; AValue: Char = #0);
  end;
  Orderings = (require_order, permute, return_in_order);

const
  OptSpecifier: set of Char = ['-'];

var
  OptArg: string;
  OptInd: LongInt = 1;
  OptErr: Boolean = True;
  OptOpt: Char = '?';

function GetOpt(ShortOpts: string): Char;
{ LongOpts: records up to one without a name; LongInd gets the index, from 1 }
function GetLongOpts(ShortOpts: string; LongOpts: POption; var LongInd: LongInt): Char;

implementation

var
  Order: Orderings = permute;
  Args: array of string;    { 1 .. Count, reordered: options before the rest }
  Count: Integer = -1;
  FirstRest, LastRest: Integer;   { the plain arguments passed over: First .. Last - 1 }
  Next: string;             { what is left of a cluster `-abc` }

procedure TOption.SetOption(const aName: string; AHas_Arg: Integer; AFlag: PChar; AValue: Char);
begin
  Name := aName;
  Has_arg := AHas_Arg;
  Flag := AFlag;
  Value := AValue;
end;

procedure Complain(const s: string);
begin
  if OptErr then WriteLn(StdErr, ParamStr(0), ': ', s);
end;

function IsOption(const s: string): Boolean;
begin
  IsOption := (Length(s) > 1) and (s[1] in OptSpecifier);
end;

procedure Exchange;
{ moves the options at LastRest .. OptInd - 1 before the arguments passed over }
var i, n: Integer; t: array of string;
begin
  n := LastRest - FirstRest;
  if (n > 0) and (OptInd > LastRest) then
  begin
    SetLength(t, n);
    for i := 0 to n - 1 do t[i] := Args[FirstRest + i];
    for i := LastRest to OptInd - 1 do Args[i - n] := Args[i];
    for i := 0 to n - 1 do Args[OptInd - n + i] := t[i];
  end;
  FirstRest := FirstRest + (OptInd - LastRest);
  LastRest := OptInd;
end;

procedure Start(const ShortOpts: string);
var i: Integer;
begin
  Count := ParamCount;
  SetLength(Args, Count + 1);
  for i := 0 to Count do Args[i] := ParamStr(i);
  if OptInd < 1 then OptInd := 1;
  FirstRest := OptInd;
  LastRest := OptInd;
  Next := '';
  Order := permute;
  if Copy(ShortOpts, 1, 1) = '-' then Order := return_in_order
  else if Copy(ShortOpts, 1, 1) = '+' then Order := require_order;
end;

function LongOption(LongOpts: POption; var LongInd: LongInt; const Dashes: string): Char;
var name, val, s: string; i, eq, found, hits: Integer; hasVal: Boolean; p, hit: POption;
begin
  s := Args[OptInd];
  Inc(OptInd);
  Delete(s, 1, Length(Dashes));
  eq := Pos('=', s);
  hasVal := eq > 0;
  if hasVal then
  begin
    name := Copy(s, 1, eq - 1);
    val := Copy(s, eq + 1, Length(s));
  end
  else name := s;
  found := 0;
  hits := 0;
  hit := nil;
  i := 1;
  p := LongOpts;
  while p^.Name <> '' do
  begin
    if p^.Name = name then
    begin
      found := i; hits := 1; hit := p;
      Break;
    end;
    if (name <> '') and (Copy(p^.Name, 1, Length(name)) = name) then
    begin
      Inc(hits);
      if hits = 1 then begin found := i; hit := p; end;
    end;
    Inc(i);
    Inc(p);
  end;
  Next := '';
  OptOpt := '?';
  if hits <> 1 then
  begin
    if hits = 0 then Complain('unrecognized option `' + Dashes + name + '''')
    else Complain('option `' + Dashes + name + ''' is ambiguous');
    Exit('?');
  end;
  if hasVal then
  begin
    if hit^.Has_arg = No_Argument then
    begin
      Complain('option `' + Dashes + hit^.Name + ''' doesn''t allow an argument');
      Exit('?');
    end;
    OptArg := val;
  end
  else if hit^.Has_arg = Required_Argument then
  begin
    if OptInd > Count then
    begin
      Complain('option `' + Dashes + hit^.Name + ''' requires an argument');
      Exit('?');
    end;
    OptArg := Args[OptInd];
    Inc(OptInd);
  end;
  LongInd := found;
  if hit^.Flag <> nil then
  begin
    hit^.Flag^ := hit^.Value;
    Exit(#0);
  end;
  LongOption := hit^.Value;
end;

function NextOption(const Opts: string; LongOpts: POption; var LongInd: LongInt): Char;
var c: Char; at: Integer; s: string;
begin
  OptArg := '';
  if Count < 0 then Start(Opts);
  if Next = '' then
  begin
    if Order = permute then
    begin
      if (FirstRest <> LastRest) and (LastRest <> OptInd) then Exchange
      else if LastRest <> OptInd then FirstRest := OptInd;
      while (OptInd <= Count) and not IsOption(Args[OptInd]) do Inc(OptInd);
      LastRest := OptInd;
    end;
    if (OptInd <= Count) and (Args[OptInd] = '--') then
    begin
      Inc(OptInd);
      if (FirstRest <> LastRest) and (LastRest <> OptInd) then Exchange
      else if FirstRest = LastRest then FirstRest := OptInd;
      LastRest := Count + 1;
      OptInd := Count + 1;
    end;
    if OptInd > Count then
    begin
      if FirstRest <> LastRest then OptInd := FirstRest;
      Exit(EndOfOptions);
    end;
    s := Args[OptInd];
    if not IsOption(s) then
    begin
      if Order = require_order then Exit(EndOfOptions);
      OptArg := s;
      Inc(OptInd);
      Exit(#0);
    end;
    if (LongOpts <> nil) and (Length(s) > 2) and (s[2] = '-') then
      Exit(LongOption(LongOpts, LongInd, Copy(s, 1, 2)));
    Next := Copy(s, 2, Length(s));
  end;
  c := Next[1];
  Delete(Next, 1, 1);
  if Next = '' then Inc(OptInd);
  at := Pos(c, Opts);
  if (at = 0) or (c = ':') then
  begin
    Complain('illegal option -- ' + c);
    OptOpt := c;
    Exit('?');
  end;
  NextOption := c;
  if Copy(Opts, at + 1, 1) <> ':' then Exit;
  if Next <> '' then
  begin
    OptArg := Next;
    Inc(OptInd);
  end
  else if Copy(Opts, at + 2, 1) = ':' then
  begin
    { an optional argument may stand apart here, as in FPC; C wants it attached }
    if (OptInd <= Count) and not IsOption(Args[OptInd]) then
    begin
      OptArg := Args[OptInd];
      Inc(OptInd);
    end;
  end
  else
  begin
    if OptInd > Count then
    begin
      Complain('option requires an argument -- ' + c);
      OptOpt := c;
      if Copy(Opts, 1, 1) = ':' then NextOption := ':' else NextOption := '?';
    end
    else
    begin
      OptArg := Args[OptInd];
      Inc(OptInd);
    end;
  end;
  Next := '';
end;

function GetOpt(ShortOpts: string): Char;
var i: LongInt;
begin
  i := 0;
  GetOpt := NextOption(ShortOpts, nil, i);
end;

function GetLongOpts(ShortOpts: string; LongOpts: POption; var LongInd: LongInt): Char;
begin
  GetLongOpts := NextOption(ShortOpts, LongOpts, LongInd);
end;

end.
