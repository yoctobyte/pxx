{ TWork = Tue..Wed: Low(TWork) is Tue }
{$mode objfpc}
type TWeek = (Mon, Tue, Wed, Thu); TWork = Tue..Wed; TS = set of TWork; TA = array[TWork] of Integer; TB = 5..9; TC = 'b'..'f';
var w: TWork; a: TA; c: TC;
const K = High(TWork); L = Low(TA);
begin WriteLn(Low(TWork), High(TWork), Low(TA), High(TA), Low(a), High(a), Low(w), High(w)); WriteLn(K, L, Low(TWeek), High(TWeek)); WriteLn(Low(TC), High(c), Low(TB)); w := High(TWork); WriteLn(w, Succ(Low(TWork)), Pred(High(TWork))); end.
