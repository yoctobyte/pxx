---
track: N
prio: 40
type: feature
blocked-by: []
summary: "tkinter classes the facade does not have: Listbox, ttk.Treeview, ttk.Combobox, Radiobutton, Scale, Spinbox, LabelFrame, Message, ttk.Progressbar, IntVar, DoubleVar, simpledialog. Naming one is a compile error."
status: done
---

# tkinter: the widget classes that are missing

- **Type:** feature (NilPy stdlib surface) -- **Track N**.
- **Split out of** [[feature-nilpy-tkinter-surface-vs-a-real-application]] on
  2026-12-23, whose target (songformatter) uses none of these.

lib/pcl/tkinter.pas has Frame, PanedWindow, Notebook, Menu, Text, PhotoImage,
Canvas, Scrollbar, Label, Entry, Button, Separator, Checkbutton, Toplevel, Tk,
Style, StringVar, BooleanVar. Most wanted of the rest, by how often programs
use them: Listbox, IntVar/DoubleVar, Radiobutton, ttk.Combobox, ttk.Treeview,
Scale, Spinbox, LabelFrame, ttk.Progressbar, simpledialog.askstring.

Also open: `register()` for `validatecommand`, whose callback has to give its
answer back to Tcl (TkiCbDispatch returns none), and `Font.configure` on a live
font, which needs named fonts.

Every text goes through TkQuote, every command through this unit's TkEval (it
raises TclError). Gate: examples/tk, compared with a live CPython as
canvas_text_entry_methods is.

## 2026-12-23: done

Listbox, ttk.Treeview, ttk.Combobox, Radiobutton, Scale, Spinbox, LabelFrame,
ttk.Progressbar, IntVar, DoubleVar, simpledialog.askstring/askinteger/askfloat,
and `widget["option"]` to read and set any option. Compared with CPython by
examples/tk/lists_trees_and_choices.

Also fixed: a `command=` handler got an argument (CPython passes none) and a
variable trace got one instead of three; `canvas.delete(*ids)` raised.

What is left went to [[feature-nilpy-tkinter-small-gaps]].

## Log
- 2026-12-23 — resolved; this names the commit that carried the resolve, which is not always the one that carried the change — commit PENDING-COMMIT.
