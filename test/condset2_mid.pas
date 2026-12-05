{ Fixture for test_p_a_conditional_set_constant_terms_one_unit_further:
  the set the program asks about is HERE, its terms one unit further, in
  condset2_base -- FPC's cpuinfo.supported_optimizerswitches over globtype. }
unit condset2_mid;
interface
uses condset2_base;
const
  Supported = Level1 + Level2 - [sw_b] + [sw_e];
implementation
end.
