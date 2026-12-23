/* A constant behind a _Bool cast is still a constant condition: at -O2 the call
   to a function nobody defines is gone from the object. */
extern int nope (void);
int in_conditional (void) { return (_Bool) 0 ? nope () : 0; }
int in_if (void) { if ((_Bool) 0) nope (); return 0; }
int in_and (void) { if ((_Bool) 0 && nope ()) return 9; return 0; }
int in_while (void) { while ((_Bool) 0) nope (); return 0; }
int in_or (void) { return (_Bool) 256 ? 1 : nope (); }
