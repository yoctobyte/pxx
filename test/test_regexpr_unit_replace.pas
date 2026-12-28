{ regexpr: replace and split }
{$H+}
uses regexpr; begin WriteLn(ReplaceRegExpr('(word)', 'word', '\U$1r $1 abc', True)); WriteLn(ReplaceRegExpr('(word)', 'word', '\U$1\tr $1', True)); WriteLn(ReplaceRegExpr('(word)', 'word', '\u$1r $1', True)); WriteLn(ReplaceRegExpr('(word)', 'word', '\uabc \U\u$1', True)); WriteLn(ReplaceRegExpr('(WORD)', 'WORD', '\l$1 \LAB$1\\AB', True));WriteLn(ReplaceRegExpr('(WORD)', 'WORD', '\LAB\$$1 ${1}x', True)); end.
