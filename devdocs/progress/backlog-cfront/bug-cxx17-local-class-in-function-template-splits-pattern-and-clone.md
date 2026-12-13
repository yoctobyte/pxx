---
title: "C++17: a local class of a function template is two classes in its instance (pattern and clone)"
status: open
owner: claude-dupwt
area: cfront
created: 2026-12-13
summary: "In an instantiated function template body, struct Arguments : PR { std::string V; } declared locally: Parser<Arguments> keeps the pattern's class while &Arguments::V is a member pointer to the clone (decltype (&Arguments::V) is not std::string Arguments::*). Repro in ~/pxx-dupwt-helpers/wip/repro/bc3.cpp and bc4.cpp (g++ 111, pxx 1 and 100); pre-existing (frozen latest-e92622e814 the same). cmake cmCMakeHostSystemInformationCommand.cxx:586 QueryWindowsRegistry's cmArgumentParser<Arguments>.Bind ("VALUE"_s, &Arguments::ValueName): the Bind template's enable_if_t<is_base_of<cT, Result>> fails (cT the clone, Result the pattern), so it is no viable function (was ambiguous before member-template defaults were checked). CxiLocalClass is not reached for these types (traced)."
---
