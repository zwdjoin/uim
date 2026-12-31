/* PRE12.1-only probe. Written from the HAL's failed ACK-arm path and dumped
 * after the runtime stops; no printk, lock, or timer read occurs in the ISR. */
#include <zephyr/sys/printk.h>
#include <stdint.h>

#define PRE12_ACK_CAP 8
#define PRE12_ACK_FIELDS 19
volatile uint32_t c1b_pre12_ack_count;
volatile uint32_t c1b_pre12_ack_overflow;
volatile uint32_t c1b_pre12_ack_records[PRE12_ACK_CAP][PRE12_ACK_FIELDS];

void c1b_pre12_ack_dump(void)
{
    uint32_t n = c1b_pre12_ack_count;
    printk("PRE12_ACK_DIAG_BEGIN capacity=%u count=%u overflow=%u\n",
           PRE12_ACK_CAP, n, (unsigned int)c1b_pre12_ack_overflow);
    for (uint32_t i = 0; i < n && i < PRE12_ACK_CAP; ++i) {
        volatile uint32_t *r = c1b_pre12_ack_records[i];
        printk("PRE12_ACK_DIAG i=%u branch=%u delay=%u rx_end=%u ramp_cc1=%u timer_now=%u fem_cc0=%u radio_state=%u txready=%u trx_state=%u timer_cc0=%u timer_cc1=%u timer_cc2=%u timer_cc3=%u timer_shorts=%u ppi_chen=%u ppi_eep=%u ppi_tep=%u ppi_ch=%u\n",
               i, r[0], r[1], r[2], r[3], r[4], r[5], r[6], r[7], r[8],
               r[9], r[10], r[11], r[12], r[13], r[14], r[15], r[16], r[17]);
    }
    printk("PRE12_ACK_DIAG_END count=%u overflow=%u\n",
           n, (unsigned int)c1b_pre12_ack_overflow);
}
