#include <zephyr/kernel.h>
#include <zephyr/net/socket.h>
#include <zephyr/net/ethernet.h>
#include <zephyr/net/net_if.h>
#include <zephyr/net/ieee802154_mgmt.h>
#include <zephyr/sys/printk.h>
#include <errno.h>
#include <string.h>

#if defined(CONFIG_UIM_WP3A_ROLE_A) && defined(CONFIG_UIM_WP3A_ROLE_B)
#error Select exactly one probe role
#elif !defined(CONFIG_UIM_WP3A_ROLE_A) && !defined(CONFIG_UIM_WP3A_ROLE_B)
#error Select exactly one probe role
#endif

#define PAN_ID 0xCAFE
#define NODE_A 0x0001
#define NODE_B 0x0002
#define FRAME_LEN 16

static int open_raw_socket(void)
{
	struct sockaddr_ll local = { 0 };
	int fd = socket(AF_PACKET, SOCK_RAW, htons(ETH_P_ALL));

	if (fd < 0) {
		printk("FAIL socket errno=%d\n", errno);
		return -1;
	}
	local.sll_family = AF_PACKET;
	local.sll_ifindex = net_if_get_by_iface(net_if_get_default());
	if (local.sll_ifindex <= 0 || bind(fd, (struct sockaddr *)&local, sizeof(local)) < 0) {
		printk("FAIL bind ifindex=%d errno=%d\n", local.sll_ifindex, errno);
		close(fd);
		return -1;
	}
	return fd;
}

static void make_frame(uint8_t *f, uint8_t sequence, uint16_t dst, uint16_t src,
		       const char *payload)
{
	/* IEEE 802.15.4-2006 data, PAN compression, short addresses. */
	const uint16_t fcf =
#ifdef CONFIG_UIM_WP3A_ACK_REQUEST
		0x8861;
#else
		0x8841;
#endif
	const uint16_t dst_pan = PAN_ID;
	size_t n = strlen(payload);

	f[0] = fcf & 0xff; f[1] = fcf >> 8; f[2] = sequence;
	f[3] = dst_pan & 0xff; f[4] = dst_pan >> 8;
	f[5] = dst & 0xff; f[6] = dst >> 8;
	f[7] = src & 0xff; f[8] = src >> 8;
	memcpy(f + 9, payload, n);
	memset(f + 9 + n, 0, FRAME_LEN - 9 - n);
}

#ifdef CONFIG_UIM_WP3A_ROLE_A
static void response_receiver(void *p1, void *p2, void *p3)
{
	uint8_t rx[64];
	struct zsock_timeval timeout = { .tv_sec = 3, .tv_usec = 0 };
	int fd = open_raw_socket();
	int len;

	ARG_UNUSED(p1); ARG_UNUSED(p2); ARG_UNUSED(p3);
	if (fd < 0) { return; }
	setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &timeout, sizeof(timeout));
	printk("A_RX_READY\n");
	len = recv(fd, rx, sizeof(rx), 0);
	if (len >= 16 && rx[2] == 8 && memcmp(rx + 9, "UIM-RSP", 7) == 0) {
		printk("A_RX_FCF=0x%04x ACK_REQ=%u\n", (uint16_t)(rx[0] | (rx[1] << 8)), !!(rx[0] & 0x20));
		printk("A_RX_OK seq=%u payload=UIM-RSP len=%d\n", rx[2], len);
	} else {
		printk("A_RX_FAIL len=%d errno=%d\n", len, errno);
	}
	close(fd);
}

K_THREAD_STACK_DEFINE(response_stack, 2048);
static struct k_thread response_thread;
#endif

int main(void)
{
	int fd;
	struct sockaddr_ll peer = { 0 };
	uint8_t frame[FRAME_LEN];
#ifndef CONFIG_UIM_WP3A_ROLE_A
	uint8_t rx[64];
#endif
	struct zsock_timeval timeout = { .tv_sec = 2, .tv_usec = 0 };
	int len;
	struct net_if *iface = net_if_get_default();
	uint16_t pan = PAN_ID;
	uint16_t channel = 26;
#ifdef CONFIG_UIM_WP3A_ROLE_A
	uint16_t address = NODE_A;
#else
	uint16_t address = NODE_B;
#endif

	printk("WP3A MAC probe start role=%s\n",
#ifdef CONFIG_UIM_WP3A_ROLE_A
	       "A"
#else
	       "B"
#endif
	);
	printk("NET_READY\n");
	printk("CONFIG_PAN %d\n", net_mgmt(NET_REQUEST_IEEE802154_SET_PAN_ID, iface, &pan, sizeof(pan)));
	printk("CONFIG_CHANNEL %d\n", net_mgmt(NET_REQUEST_IEEE802154_SET_CHANNEL, iface, &channel, sizeof(channel)));
	printk("CONFIG_ADDRESS %d\n", net_mgmt(NET_REQUEST_IEEE802154_SET_SHORT_ADDR, iface, &address, sizeof(address)));
	printk("CONFIG_ACK %d\n", net_mgmt(NET_REQUEST_IEEE802154_SET_ACK, iface, NULL, 0));
	printk("INTERFACE_UP %d\n", net_if_up(iface));
	fd = open_raw_socket();
	if (fd < 0) { return 1; }
	printk("SOCKET_READY fd=%d\n", fd);
	printk("TIMEOUT_SET %d\n", setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &timeout, sizeof(timeout)));
	peer.sll_family = AF_PACKET;
	peer.sll_ifindex = net_if_get_by_iface(net_if_get_default());
	peer.sll_protocol = htons(ETH_P_ALL);

#ifdef CONFIG_UIM_WP3A_ROLE_A
	/* Give the peer time to bind before transmitting the single unicast frame. */
	k_thread_create(&response_thread, response_stack, K_THREAD_STACK_SIZEOF(response_stack),
			response_receiver, NULL, NULL, NULL, K_PRIO_PREEMPT(5), 0, K_NO_WAIT);
	k_msleep(1000);
	printk("A_SENDING\n");
	make_frame(frame, 7, NODE_B, NODE_A, "UIM-REQ");
	printk("A_TX_FCF=0x%04x ACK_REQ=%u\n", (uint16_t)(frame[0] | (frame[1] << 8)), !!(frame[0] & 0x20));
	len = sendto(fd, frame, sizeof(frame), 0, (struct sockaddr *)&peer, sizeof(peer));
	printk("A_TX len=%d errno=%d\n", len, errno);
	if (len != sizeof(frame)) { close(fd); return 2; }
	printk("A_TX_SUBMITTED seq=7\n");
	printk("WP3A_REQUEST_SUBMITTED\n");
#else
	len = recv(fd, rx, sizeof(rx), 0);
	if (len < 13 || rx[2] != 7 || memcmp(rx + 9, "UIM-REQ", 7) != 0) {
		printk("FAIL B_RX len=%d errno=%d\n", len, errno); close(fd); return 4;
	}
	printk("B_RX_FCF=0x%04x ACK_REQ=%u\n", (uint16_t)(rx[0] | (rx[1] << 8)), !!(rx[0] & 0x20));
	printk("B_RX_OK seq=%u payload=UIM-REQ len=%d\n", rx[2], len);
	printk("B_RX_DONE\n");
	k_msleep(100);
	make_frame(frame, 8, NODE_A, NODE_B, "UIM-RSP");
	printk("B_TX_FCF=0x%04x ACK_REQ=%u\n", (uint16_t)(frame[0] | (frame[1] << 8)), !!(frame[0] & 0x20));
	printk("B_TX_START seq=8 payload=UIM-RSP\n");
	len = sendto(fd, frame, sizeof(frame), 0, (struct sockaddr *)&peer, sizeof(peer));
	printk("B_TX len=%d errno=%d\n", len, errno);
#endif
	close(fd);
	return 0;
}
