# bug: X<T>::Values::One not declared for a scoped enum in a class template

cmake's `using CommandArgument = cmCommandLineArgument<bool(...)>;` then
`CommandArgument::Values::Zero`: "`Zero` was not declared" (cpack.cxx,
cmakemain.cxx).

Two causes:

- CxsInstanceScope mapped a pattern's nested class scope to the
  instance's, but walked class scopes only, so a qualifier naming the
  pattern's enum scope fell back to the instance's class scope, where a
  scoped enumerator is not.
- An instance's scoped enum shared the pattern's enumerator scope, so its
  enumerators had the pattern's enum type and did not convert to a
  parameter of the instance's `Values`. CxtCloneMembers now gives the
  clone its own cskEnum scope and clones the enumerators into it, typed as
  the instance's enum (as the unscoped ones already were).

Test: cpp17/scoped_enum_of_class_template_instance.
