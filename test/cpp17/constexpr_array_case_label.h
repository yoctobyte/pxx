// declarations for constexpr_array_case_label.cpp
struct acc { enum mode { none, rd, wr }; static constexpr char chars[3] = { 45, 114, 119 }; static mode from (char c); };
