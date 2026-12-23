/* the second object of c_atfork_once_per_process_a.c */
#include <pthread.h>
static pthread_mutex_t m = PTHREAD_MUTEX_INITIALIZER;
int other_unit (void) { pthread_mutex_lock (&m); pthread_mutex_unlock (&m); return 7; }
