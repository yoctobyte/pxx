// A destructor that runs while the stack unwinds for one exception may throw
// and catch another inside itself: only one that leaves the destructor
// terminates ([except.terminate]). pxx's runtime terminated on any throw
// during a cleanup, and fmt's iterator_buffer, which flushes in its
// destructor under try/catch (...), aborted core-test's throw_in_buffer_dtor.
// Run with an argument: the second throw escapes a noexcept(false)
// destructor, and that terminates, as with g++.
#include <cstdio>
#include <stdexcept>
#include <string>

static std::string trace;

struct Flusher {
  int n;
  ~Flusher () {
    try {
      if (n > 0) throw std::runtime_error ("flush failed");
    } catch (...) {
      trace += "[dtor caught]";
    }
  }
};

struct Nested {
  ~Nested () {
    // a second level: unwinding inside the destructor's own try runs a
    // destructor that also catches its own throw
    try {
      Flusher inner{1};
      throw 7;
    } catch (int v) {
      trace += "[nested " + std::to_string (v) + "]";
    }
  }
};

struct Escapes {
  ~Escapes () noexcept (false) {
    try {
      throw 1.5;
    } catch (int) {
      trace += "[wrong]";
    }
  }
};

int main (int argc, char **) {
  try {
    Flusher f{1};
    throw std::logic_error ("outer");
  } catch (const std::exception &e) {
    trace += std::string ("[outer ") + e.what () + "]";
  }
  try {
    Nested n;
    Flusher f{1};
    throw 3;
  } catch (int v) {
    trace += "[caught " + std::to_string (v) + "]";
  }
  std::printf ("%s\n", trace.c_str ());
  std::fflush (stdout);
  if (argc > 1) {
    try {
      Escapes e;
      throw 2;
    } catch (...) {
      std::puts ("not reached");
    }
  }
  return 0;
}
