// The oracle for test/c_cxxrt_throw_more.c: libstdc++'s own error reports
// for streams, system calls, futures and regular expressions, raised through
// std::__throw_* exactly as the library raises them, caught by their own
// type, then as their base, then as std::exception.
#include <cstdio>
#include <cerrno>
#include <future>
#include <ios>
#include <regex>
#include <system_error>
#include <bits/functexcept.h>

int main()
{
  std::printf("sizes %zu %zu %zu %zu\n", sizeof(std::ios_base::failure), sizeof(std::system_error),
              sizeof(std::future_error), sizeof(std::regex_error));
  try { std::__throw_ios_failure("stream gone"); }
  catch (std::ios_base::failure &e) {
    std::printf("ios1: %s | %d %s\n", e.what(), e.code().value(), e.code().category().name());
  }
  try { std::__throw_ios_failure("stream gone", EBADF); }
  catch (std::system_error &e) {
    std::printf("ios2: %s | %d %s\n", e.what(), e.code().value(), e.code().category().name());
  }
  try { std::__throw_system_error(EAGAIN); }
  catch (std::system_error &e) {
    std::printf("sys: %s | %d %s\n", e.what(), e.code().value(), e.code().category().name());
  }
  for (int k = 1; k <= 4; k++) {
    try { std::__throw_future_error(k); }
    catch (std::logic_error &e) {
      std::printf("fut%d: %s\n", k, e.what());
    }
  }
  try { std::__throw_future_error(4); }
  catch (std::future_error &e) {
    std::printf("futcode: %d %s\n", e.code().value(), e.code().category().name());
  }
  try { std::__throw_regex_error(std::regex_constants::error_brack); }
  catch (std::regex_error &e) {
    std::printf("re: %s | %d\n", e.what(), (int)e.code());
  }
  try { std::__throw_regex_error(std::regex_constants::error_paren); }
  catch (std::exception &e) { std::printf("re2: %s\n", e.what()); }
  return 0;
}
