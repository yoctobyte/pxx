---
slug: bug-c-two-c-objects-for-esp-idf-both-define-app-main
track: C
prio: 55
type: bug
status: done
created: 2026-12-30
summary: "Two pxx C objects, or one plus a gcc app_main, could not be linked into an ESP-IDF project."
---

# ESP-IDF: every pxx C object defined a strong app_main

A C object for ESP-IDF without `main` or `app_main` still carries an entry stub named
`app_main` that returns at once. It was a strong symbol, so a project with two pxx C objects,
or with a pxx object of routines beside its own `app_main`, did not link ("multiple
definition of app_main"). The empty stub is weak now; an object with a real `main` or
`app_main` is unchanged.

Checked by building one IDF app from two objects and booting it in Espressif's QEMU.
