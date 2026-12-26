/* Sample stack watermarks once after the traffic window. Test images only. */
#include <zephyr/kernel.h>
#include <zephyr/sys/printk.h>
#include <string.h>
#define MAX_THREADS 24
struct sample { uintptr_t id; size_t size, unused; int rc; char name[24]; };
static struct sample samples[MAX_THREADS];
static unsigned int count, dropped;
static void sample_thread(const struct k_thread *thread, void *unused)
{
    ARG_UNUSED(unused);
    if (count == MAX_THREADS) { ++dropped; return; }
    struct sample *s = &samples[count++];
    s->id = (uintptr_t)thread;
    s->size = thread->stack_info.size;
    s->rc = k_thread_stack_space_get((k_tid_t)thread, &s->unused);
    const char *name = k_thread_name_get((k_tid_t)thread);
    if (name) strncpy(s->name, name, sizeof(s->name)-1);
}
void c1b_resources_sample(void) { k_thread_foreach(sample_thread, NULL); }
void c1b_resources_dump(void)
{
    printk("C1B_STACK_BEGIN capacity=%u count=%u dropped=%u\n", MAX_THREADS, count, dropped);
    for (unsigned int i = 0; i < count; ++i) {
        struct sample *s = &samples[i];
        printk("C1B_STACK id=%lu name=%s size=%zu unused=%zu rc=%d\n",
               (unsigned long)s->id, s->name, s->size, s->unused, s->rc);
    }
    printk("C1B_STACK_END count=%u dropped=%u\n", count, dropped);
}
