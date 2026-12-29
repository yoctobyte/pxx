/* Built for a kernel (-mcmodel=kernel), each zero-initialised variable
   still gets a section of its own, but under the name a kernel linker script
   places: `.bss`. A `.bss.<name>` one is an orphan there, which ld puts past
   the end of the memory the kernel reserves for itself. */
struct ring { long head; long tail; void *slots[6]; };

struct ring idle_ring;
static struct ring busy_ring;
int spin_count = 3;
static long wait_ticks = 40;
int tuned_level __attribute__((section(".data..read_mostly"))) = 9;

long ring_sum(int which)
{
	struct ring *r = which ? &busy_ring : &idle_ring;
	r->tail += spin_count;
	wait_ticks += r->tail;
	return r->head + r->tail + wait_ticks + tuned_level;
}
