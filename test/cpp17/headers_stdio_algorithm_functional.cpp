// <stdio.h>, <algorithm> and <functional> together: specializations of
// function templates made while parsing (declval<...> in a decltype) must
// not hide their template from lookup after the name index rehashes, or
// functional:411 `declval<_Args>()...` parses as a comparison
#include <stdio.h>
#include <algorithm>
#include <functional>
int main() { printf("ok\n"); return 0; }
