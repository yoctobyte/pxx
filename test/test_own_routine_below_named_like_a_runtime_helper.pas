program test_own_routine_below_named_like_a_runtime_helper;
{$mode objfpc}{$H+}

function Early: string; begin Early := FloatToStr(1.5); writeln(StrLen('abc')); end;
function FloatToStr(d: Double): string; begin FloatToStr := '<own>'; end;
function StrLen(p: PChar): Integer; begin StrLen := 77; end;
begin writeln(Early); end.
