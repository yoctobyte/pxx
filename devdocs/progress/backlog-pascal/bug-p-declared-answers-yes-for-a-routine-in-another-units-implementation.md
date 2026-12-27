---
summary: "{$if declared(X)} is true for a routine another unit has only in its implementation part; fpc says no"
type: bug
prio: 25
track: P
---

    unit uu;
    interface
    function Pub: Integer;
    implementation
    function Priv: Integer; begin Priv := 2; end;
    function Pub: Integer; begin Pub := Priv; end;
    end.

    program c; uses uu;
    begin {$if declared(Priv)} writeln(1); {$else} writeln(0); {$endif} end.

prints 1; fpc 3.2.2 prints 0. Reported by the test coordinator on seven with a
compiler of 1ff69086b3 and with the pin. It made the guard in
lib/rtl/pymarshal.pas wrong for the pin, whose pylib has PyUserObjNoArgDunder in
its implementation part only (worked around in 903b474177).
