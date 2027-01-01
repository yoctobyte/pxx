# An object whose constructor raises is never freed

- **Type:** bug (memory), Pascal and Nil Python
- **Opened:** 2027-01-01

    constructor T.Create(n: Integer);
    begin a := StringOfChar('x', 300 + n); raise ValueError.Create('no'); end;
    ...
    for i := 1 to 30000 do try o := T.Create(i) except end;

loses the instance with what its fields hold, about 550 bytes a round here (x86-64).
FPC and Delphi call the destructor and free the instance when an exception leaves a
constructor, then go on raising.

In Nil Python the same for a class whose __init__ raises, which is how a class
refuses a wrong argument: about 590 bytes each for a small class. CPython releases it
when the last reference goes (the traceback's frame).

Seen through subprocess.Popen(["/no/such"]), 0.4 KB a call.
