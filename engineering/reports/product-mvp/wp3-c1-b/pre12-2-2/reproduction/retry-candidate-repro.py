#!/usr/bin/env python3
"""Compile the unmodified Zephyr send function against controlled test doubles."""
import os,sys,subprocess,tempfile
from pathlib import Path
z=Path(sys.argv[1])
source=(z/'subsys/net/l2/ieee802154/ieee802154.c').read_text()
start=source.index('int ieee802154_radio_send(')
end=source.index('\nstatic inline void swap_and_set_pkt_ll_addr',start)
function=source[start:end]
prefix=r"""
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <errno.h>
#include <assert.h>
struct net_if { int x; };
struct net_pkt { int x; };
struct net_buf { int x; };
#define NET_DBG(...) ((void)0)
#define NET_WARN(...) ((void)0)
#define __ASSERT_NO_MSG(x) assert(x)
#define CONFIG_NET_L2_IEEE802154_RADIO_TX_RETRIES 3
#define CONFIG_NET_L2_IEEE802154_RADIO_CSMA_CA 1
#define IS_ENABLED(x) (x)
#define IEEE802154_HW_RETRANSMISSION 1
#define IEEE802154_HW_TX_RX_ACK 2
#define IEEE802154_HW_CSMA 4
#define IEEE802154_TX_MODE_CSMA_CA 1
#define IEEE802154_TX_MODE_DIRECT 0
static int calls, tx_result, wait_result, caps, succeed_on;
static bool require_ack = true;
static int ieee802154_radio_get_hw_capabilities(struct net_if *i) { (void)i; return caps; }
static int ieee802154_wait_for_clear_channel(struct net_if *i) { (void)i; return 0; }
static bool ieee802154_prepare_for_ack(struct net_if *i, struct net_pkt *p, struct net_buf *b) { (void)i;(void)p;(void)b;return require_ack; }
static int ieee802154_radio_tx(struct net_if *i,int mode,struct net_pkt *p,struct net_buf *b) { (void)i;(void)mode;(void)p;(void)b; ++calls; return succeed_on && calls >= succeed_on ? 0 : tx_result; }
static int ieee802154_wait_for_ack(struct net_if *i,bool ack) { (void)i;(void)ack; return wait_result; }
"""
suffix=r"""
int main(void) {
 struct net_if i={0};struct net_pkt p={0};struct net_buf b={0};
 caps=IEEE802154_HW_TX_RX_ACK|IEEE802154_HW_CSMA;
 tx_result=-ENOMSG;wait_result=0;calls=0;
 int rc=ieee802154_radio_send(&i,&p,&b);
 printf("driver_ack_failure rc=%d tx_calls=%d\n",rc,calls);
 assert(rc==-ENOMSG && calls==1);
 caps=0;tx_result=0;wait_result=-ETIME;calls=0;
 rc=ieee802154_radio_send(&i,&p,&b);
 printf("software_ack_timeout rc=%d tx_calls=%d\n",rc,calls);
 assert(rc==-EIO && calls==4);
 tx_result=-ENOMSG; wait_result=0; succeed_on=2; calls=0; caps=IEEE802154_HW_TX_RX_ACK|IEEE802154_HW_CSMA;
 rc=candidate_send(&i,&p,&b);
 printf("candidate_recovery rc=%d tx_calls=%d\n",rc,calls);
 assert(rc==0 && calls==2);
 succeed_on=0; calls=0;
 rc=candidate_send(&i,&p,&b);
 printf("candidate_exhaustion rc=%d tx_calls=%d\n",rc,calls);
 assert(rc==-EIO && calls==4);
 require_ack=false; calls=0;
 rc=candidate_send(&i,&p,&b);
 printf("candidate_no_ack_requested rc=%d tx_calls=%d\n",rc,calls);
 assert(rc==-ENOMSG && calls==1);
 return 0;
}
"""
# Test a proposed change in memory only. No Zephyr source file is modified.
needle = """if (ret) {
			/* Transmission failure. */
			return ret;
		}"""
replacement = """if (ret == -ENOMSG && ack_required &&
		    (ieee802154_radio_get_hw_capabilities(iface) & IEEE802154_HW_TX_RX_ACK)) {
			remaining_attempts--;
			continue;
		}
		if (ret) {
			return ret;
		}"""
assert function.count(needle) == 1
candidate=function.replace('ieee802154_radio_send(', 'candidate_send(', 1).replace(needle,replacement,1)
with tempfile.TemporaryDirectory(prefix="uim-retry-test-") as tmp:
 out=Path(tmp)
 c=out/'retry-path-repro.c';exe=out/'retry-path-repro'
 c.write_text(prefix+'\n'+function+'\n'+candidate+'\n'+suffix)
 subprocess.run([os.environ.get('CC','cc'),'-std=c11','-Wall','-Wextra',str(c),'-o',str(exe)],check=True)
 subprocess.run([str(exe)],check=True)
