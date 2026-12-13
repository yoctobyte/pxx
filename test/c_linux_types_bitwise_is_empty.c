/* <linux/types.h> defines sparse's __bitwise (and __bitwise__) empty, as
   Linux does without __CHECKER__: <sound/asound.h>'s
   `typedef int __bitwise snd_pcm_state_t;` named the typedef __bitwise and
   the struct member's type was unknown. Returns 42. */
#include <linux/types.h>
typedef int __bitwise st_t;
typedef unsigned int __bitwise__ st2_t;
struct s { st_t state; st2_t other; };
int main(void) { struct s v = { 40, 2 }; return v.state + (int)v.other; }
