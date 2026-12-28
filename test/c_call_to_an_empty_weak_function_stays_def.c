/* The strong definitions that replace c_call_to_an_empty_weak_function_stays.c's
   weak defaults (built by gcc). */
extern int set_count;

void set_pmd(long *pmd, long v)
{
    *pmd = v;
    set_count++;
}

int check_pmd(long *pmd)
{
    return *pmd != 0 ? 7 : 3;
}
