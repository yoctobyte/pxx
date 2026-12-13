# bug: an enumerator named through an object was emitted as a struct field

cmake: `this->componentPackageMethod == this->ONE_PACKAGE`
(cmCPackIFWGenerator.cxx), `result.Operation = result.EQ`
(cmPkgConfigResolver.cxx), and cmCTestGIT.cxx. Sema bound the member to the
enumerator (CxsMember), but the emitter's cnkMember wrote `(obj).EQ`. The C
stage then said "no member named 'EQ' in this struct/union". The member
access now emits the enumerator's value (CxgConstValue, else CtDIVal).

Test: cpp17/enumerator_through_member_access_is_its_value.
