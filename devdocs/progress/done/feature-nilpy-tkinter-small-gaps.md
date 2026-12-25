---
track: N
prio: 25
type: feature
blocked-by: []
summary: "tkinter leftovers: register()/validatecommand (the callback must answer Tcl), Font.configure on a live font (named fonts), after(ms, f, *args), OptionMenu, Message, ttk.Sizegrip, configure(values=...) by keyword."
status: done
---

# tkinter: small gaps

- **Type:** feature (NilPy stdlib surface) -- **Track N**.
- **Split out of** [[feature-nilpy-tkinter-missing-widget-classes]], 2026-12-23.

- `register()` and `validatecommand`: TkiCbDispatch gives Tcl no result.
- `Font.configure` on a font in use: needs a named Tk font per Font object.
- `after(ms, f, *args)`: the arguments; `after(ms, lambda: f(x))` works.
- `combo.configure(values=...)`: configure() declares the common options only;
  `combo["values"] = ...` works.
- OptionMenu, Message, ttk.Sizegrip: no class.

## Log
- 2026-12-25 — resolved; this names the commit that carried the resolve, which is not always the one that carried the change — commit PENDING-COMMIT.
