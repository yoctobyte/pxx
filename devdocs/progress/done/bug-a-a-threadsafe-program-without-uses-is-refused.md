---
summary: "--threadsafe refused every Pascal program without uses or threadvar: threadvar PalSelf: the per-thread variable area is full (0 bytes)"
type: bug
prio: 80
track: P
---

Regression of 79d8e13321, reported by pxx-nilpy. palsync, which --threadsafe
brings, declares a threadvar since critical sections are recursive; the area is
sized 0 for a source that mentions neither word. Such a program now gets 1024
bytes. Rows: signal_threads, signal_num_threads_race, exception_threads_race,
threadsafe_exception_two_threads.
