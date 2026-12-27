---
slug: bug-cxx17-a-map-member-over-an-incomplete-class-keeps-template-id-member-types
track: C
prio: 60
type: bug
status: done
created: 2026-12-27
owner: unassigned
summary: "std::map<K, std::map<K2, FS>> inside FS: instances made mid-instantiation keep std::map<K2, FS> as a template-id in pair::second and mapped_type & returns; 10 llvm units (SampleProf.h)"
---

# A map of maps over the class being defined keeps template-id member types

Found by the 2026-12-27 llvm census (lib/{IR,Analysis,Transforms,CodeGen},
819/839 compile). 10 of the 20 failures are this, all through llvm
SampleProf.h `FunctionSamples` (`std::map<LineLocation, FunctionSamplesMap>
CallsiteSamples`, FunctionSamplesMap = `std::map<FunctionId, FunctionSamples>`):

- aligned_buffer.h:60 "the alignment of `_M_storage` is not a constant":
  AddDiscriminators, ProfileSummaryInfo, MIRFSDiscriminator,
  MIRSampleProfile, PGOCtxProfFlattening, SampleProfileProbe.
- "no viable function for a call to `map`": SampleProfile,
  SampleProfileMatcher, SampleContextTracker, SampleProfileLoaderBaseUtil.

Models (scripts/wip/mapofmaps/ in ~/.claude/projects/-home-neo-pxx):

    struct FS;
    using FSMap = std::map<int, FS>;
    struct FS { int total = 0; std::map<int, FSMap> callsites; };
    // m3: just `FS a; a.callsites.size()` -> aligned_buffer.h:60
    // m5: for (auto &c : callsites) for (auto &f : c.second) ... -> `map` no viable
    // m6: a.callsites[1][2] -> subscript of a non-array
    // sz3: struct FS { int t; std::map<int, FS> kids; }; then
    //      sizeof(std::map<int, FS>) in main -> aligned_buffer.h:60 too

Diagnosed (debug prints): std::pair<const int, std::map<int, FS>> is
instantiated (inside FS, via the outer map) while std::map<int, FS> is itself
being instantiated; the pair's field `second` keeps type 9933 = ctkSpecial
map<int, FS>, and CxsPrepClass marks the pair prepared, so it is never
resolved again. CxtClassOf(9933) gives the right instance later. The layout's
CxtResolveHook for template-id members leaves it a template-id too. So the
pair has no size (its _Rb_tree_node's __aligned_membuf no alignment), its
copy finds no constructor (`const std::map<...>` argument), and operator []'s
`mapped_type &` is no class.

Tried, not landed:
- A ctkSpecial arm in CxbSizeAlign (size the template-id as CxtClassOf's
  instance; wip/sizealign-template-id-arm.patch): m3 and the six aligned_buffer
  units compile, but sz3 then gives sizeof(map) 48 / alignof 4 / sizeof(FS)
  16 where g++ says 48 / 8 / 56: a SILENT wrong layout. Gating the arm on
  CxtCloningN = 0 did not change that. Not landable.
- CxsPrepClass retry (wip/prep-retry-template-id-members.patch): a prepared
  class whose field / function return type is still a non-dependent
  template-id is retried on its next prep, rewriting those types through
  CxtClassOf: m5 moves on (copy fixed), the subscript (m6) stays, so the
  operator [] return reaches the call another way (a typedef, or the member
  instance's own type).

The right fix is likely at instantiation: when an instance (map<int, FS>)
finishes, the types other instances stored for it while it was in progress
should resolve, or CxsResolveT should resolve a non-dependent ctkSpecial to
CxtClassOf's instance when that instance exists (find why it does not here).

## Fixed 2026-12-27 (claude-cxx)

The root: CxsResolveT memoized a non-dependent template-id as itself when CxtInstantiateClass gave no instance (std::map<int, FS> still being instantiated). Not memoized now, so the next resolution finds the instance. All models match g++ (sz3 48 8 56), and the ten census units compile clean. The two workarounds above are not needed (patches kept in wip/ for reference only).
