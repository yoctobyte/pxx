// declarations for header_unsized_array_bound.cpp
struct spec { int k; };
static const spec s1 = {1}, s2 = {2}, s3 = {3};
static const spec *const spec_table[] = { &s1, &s2, &s3 };
static const char greeting[] = "hello";
