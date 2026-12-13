/*
 * runtime.base: the C headers every program includes.
 * Part of the runtime: the compiler copies into a program the C of here that it uses.
 */

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* The line of the .lar a check of the runtime reports when it fails (a panic says it). */
#define LINE(n) (n)

/* A panic in a guarded call (panicked, std.lang) goes back to its guard instead of ending the program.
 * With threads its state is per thread (_Thread_local), which tcc does not have: with tcc a panic ends the
 * program, guarded or not. */
#if defined(LAR_THREADS) && defined(__TINYC__)
#define LAR_GUARDS_ON 0
#define LAR_TLS
#elif defined(LAR_THREADS)
#define LAR_GUARDS_ON 1
#define LAR_TLS _Thread_local
#else
#define LAR_GUARDS_ON 1
#define LAR_TLS
#endif
