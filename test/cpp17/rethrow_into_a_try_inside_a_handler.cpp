// One exception handled by several handlers at once: a function called
// from a catch block rethrows it into a try of its own (a Lippincott
// function, `try { throw; } catch ...`). pxx linked the handlers through the
// exception record, so the second catch made the record its own successor
// and the next throw looped forever (nlohmann json's allocator test, through
// rethrows inside std::map's copy). Also handlers nested deeper than the
// runtime's first 32 slots, and rethrows out of nested handlers.
#include <cstdio>
#include <exception>
#include <stdexcept>

static const char *classify() {
  try { throw; }
  catch (const std::runtime_error &e) { return e.what(); }
  catch (int) { return "int"; }
  catch (...) { return "other"; }
}

static int steps = 0;
static void copy(int d) {
  if (d == 3) throw std::runtime_error("x");
  try { copy(d + 1); } catch (...) { steps++; throw; }
}

// each level catches, then throws a new exception from inside its handler
static int deep(int d) {
  if (d == 0) throw 0;
  try { return deep(d - 1); }
  catch (int v) {
    if (v != d - 1) return -1000;
    if (d == 40) return v + 1;
    throw v + 1;
  }
}

// each level handles, and inside the handler a deeper level runs its own
static int nest(int d) {
  if (d == 0) { try { throw; } catch (int v) { return v; } }
  try { throw d; }
  catch (int v) { return v + nest(d - 1); }
}

int main() {
  for (int round = 0; round < 3; round++) {
    try { copy(0); }
    catch (...) { std::printf("round %d steps %d %s\n", round, steps, classify()); }
  }
  try { throw 5; } catch (...) { std::printf("%s\n", classify()); }
  try { throw 2.0; } catch (...) { std::printf("%s\n", classify()); }
  std::printf("deep %d\n", deep(40));
  std::printf("nest %d\n", nest(40));
  try { throw 6; } catch (int v) { std::printf("after %d\n", v); }
  std::printf("current %s\n", std::current_exception() ? "set" : "null");
  return 0;
}
