/* Single application sender, one outstanding dispatch, test firmware only. */
#include <zephyr/net/net_pkt.h>
BUILD_ASSERT(CONFIG_NET_TC_TX_COUNT == 1);
static K_SEM_DEFINE(tx_done, 0, 1);
static atomic_ptr_t pending_tx, sender;
extern bool __real_net_tc_submit_to_tx_queue(uint8_t, struct net_pkt *);
bool __wrap_net_tc_submit_to_tx_queue(uint8_t tc, struct net_pkt *pkt)
{
    bool track = !k_is_in_isr() && atomic_ptr_get(&sender) == k_current_get();
    if (track && !atomic_ptr_cas(&pending_tx, NULL, pkt)) return false;
    bool ok = __real_net_tc_submit_to_tx_queue(tc, pkt);
    if (track && !ok) atomic_ptr_clear(&pending_tx);
    return ok;
}
extern void __real_net_process_tx_packet(struct net_pkt *);
void __wrap_net_process_tx_packet(struct net_pkt *pkt)
{
    bool track = atomic_ptr_get(&pending_tx) == pkt;
    __real_net_process_tx_packet(pkt);
    if (track) k_sem_give(&tx_done);
}
