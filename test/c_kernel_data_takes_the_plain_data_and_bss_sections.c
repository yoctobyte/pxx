/* Built for a kernel (-mcmodel=kernel), each variable still gets a section
   of its own, but under the names a kernel linker script places: `.data`
   and `.bss`. A `.bss.<name>` one is an orphan there, which ld puts past the
   end of the memory the kernel reserves for itself. A variable given a
   section by name keeps that one. */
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
