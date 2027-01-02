---
summary: "Pascal: `c.Count` with c a `class of T` variable and Count a class property or class variable was refused"
type: feature
prio: 35
track: P
status: done
---
# Class properties and class variables through a class reference

`c.Count`, `h.c.V`, `h.a[i].I[2]`, read and assigned, mean the class's own. Also a method or constructor through an
element of an array field of class references (`h.a[i].Create`) was refused. A receiver with a call in it
(`GetClass.Count`) is still refused. Test: `test_class_members_through_a_class_reference`.
