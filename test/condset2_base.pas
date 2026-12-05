{ Fixture for test_p_a_conditional_set_constant_terms_one_unit_further.
  TWO enums before the one the sets use, and the first has an explicit value:
  the conditional enum walk must skip an enum that does not name the member
  (it used to stop at the first enum in a unit), and must not decline over an
  explicit value in an enum the member is not in. }
unit condset2_base;
interface
type
  TOther = (ot_x, ot_y := 5, ot_z);
  TKind = (k_one, k_two);   { an unrelated plain enum between them }
  TSw = (sw_a, sw_b, sw_c, sw_d, sw_e);
const
  Level1 = [sw_a, sw_b];
  Level2 = [sw_c];
implementation
end.
