/* Test-only bounded timing records. No logging during the measured interval. */
#include <zephyr/kernel.h>
#include <zephyr/sys/printk.h>
#include <stdint.h>

#define PERF_CAP 96
struct perf_event {
    uint64_t sequence;
    uint32_t start, end;
    int rc;
    bool receive;
};
static struct perf_event events[PERF_CAP];
static struct k_spinlock lock;
static unsigned int count, lost;
static uint32_t begin_cycle, end_cycle;
static k_thread_runtime_stats_t before, after;
static int before_rc, after_rc;

static void record(struct perf_event e)
{
    k_spinlock_key_t key = k_spin_lock(&lock);
    if (count < PERF_CAP) {
        events[count++] = e;
    } else {
        lost++;
    }
    k_spin_unlock(&lock, key);
}

void c1b_perf_begin(void)
{
    before_rc = k_thread_runtime_stats_all_get(&before);
    begin_cycle = k_cycle_get_32();
}
void c1b_perf_end(void)
{
    end_cycle = k_cycle_get_32();
    after_rc = k_thread_runtime_stats_all_get(&after);
}
void c1b_perf_send(uint64_t sequence, uint32_t start, uint32_t end, int rc)
{
    record((struct perf_event){sequence, start, end, rc, false});
}
void c1b_perf_receive(uint64_t sequence)
{
    uint32_t t = k_cycle_get_32();
    record((struct perf_event){sequence, t, t, 0, true});
}
void c1b_perf_dump(void)
{
    printk("C1B_PERF_META cap=%u count=%u lost=%u hz=%u begin=%u end=%u stats_rc=%d,%d "
           "active_before=%llu active_after=%llu idle_before=%llu idle_after=%llu\n",
           PERF_CAP, count, lost, (unsigned int)sys_clock_hw_cycles_per_sec(),
           begin_cycle, end_cycle, before_rc, after_rc,
           (unsigned long long)before.total_cycles, (unsigned long long)after.total_cycles,
           (unsigned long long)before.idle_cycles, (unsigned long long)after.idle_cycles);
    for (unsigned int i = 0; i < count; i++) {
        struct perf_event *e = &events[i];
        printk("C1B_PERF_EVENT i=%u kind=%s seq=%llu start=%u end=%u rc=%d\n",
               i, e->receive ? "receive" : "send", (unsigned long long)e->sequence,
               e->start, e->end, e->rc);
    }
}
