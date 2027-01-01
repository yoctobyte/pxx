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

# A way to do it (read, not tried, 2027-01-01)

Nil Python: both construction arms of ir.inc (AN_METACLASS_NEW and the
PXXObjAlloc arm of AN_CALL) keep the new instance in a hidden local
(mcInstSym, SymIsCtorResultTemp) that nothing releases. A second hidden local
per construction, set to the instance before the constructor call and to nil
after it, released only by the unwind landing pad (SymSkipScopeExitRelease
knows InUnwindCleanupPad), frees it on every target without back-end work.
To look at first:
- a function that has no managed local gets a landing pad by this;
- the main body has no pad;
- the finalizer then runs on half-built instances: __del__ (CPython does that
  too) and the Pascal classes of pylib and lib/rtl whose Create may raise;
- code size on the ESP32.

Pascal: FPC calls Destroy on the instance, so a destructor must expect nil
fields; the same place, with a call of Destroy in place of the release.

Left until after the release: it touches every construction for a leak on an
error path.
