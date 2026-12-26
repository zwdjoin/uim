/* Exercise error observation with invalid descriptors and a null runtime. */
#include <uim/core_messaging.h>
#include <zephyr/net/socket.h>
#include <zephyr/sys/printk.h>
#include <errno.h>

int main(void)
{
    unsigned char frame[56] = {'U','I','M','1',0,1,0,56};
    unsigned char buf[64];
    uim_core_message_id_v1_t id;
    errno = 0;
    ssize_t sent = zsock_sendto(-1, frame, sizeof(frame), 0, NULL, 0);
    int send_error = errno;
    errno = 0;
    ssize_t received = zsock_recvfrom(-1, buf, sizeof(buf), 0, NULL, NULL);
    int receive_error = errno;
    uim_status_t status = uim_core_runtime_message_send(NULL, 1, 1, NULL, 0, &id);
    printk("C1B_FAULT_RESULT send=%d send_errno=%d recv=%d recv_errno=%d core=%d\n",
           (int)sent, send_error, (int)received, receive_error, status);
    return sent == -1 && send_error == EBADF && received == -1 &&
           receive_error == EBADF && status != UIM_OK ? 0 : 1;
}
