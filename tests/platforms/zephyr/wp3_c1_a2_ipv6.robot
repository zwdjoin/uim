*** Settings ***
Resource          ${RENODE_ROOT}/tests/renode-keywords.robot
Suite Setup       Renode Suite Setup
Suite Teardown    Renode Suite Teardown
Test Timeout      5 minutes

*** Variables ***
${ELF}    ${UIM_ZEPHYR_ELF}

*** Test Cases ***
Core Runtime Lifecycle Fault Injection And IPv6 UDP
    Execute Command    mach create "uim"
    Execute Command    machine LoadPlatformDescription @${RENODE_ROOT}/platforms/cpus/nrf52840.repl
    Execute Command    sysbus LoadELF @${ELF}
    Create Terminal Tester    sysbus.uart0
    Start Emulation
    Wait For Line On Uart    UIM_ZEPHYR_FAULT_TEST_BEGIN
    Wait For Line On Uart    UIM_ZEPHYR_FAULT memory_exhaustion
    Wait For Line On Uart    UIM_ZEPHYR_FAULT close_busy_recovery
    Wait For Line On Uart    UIM_ZEPHYR_LIFECYCLE_OK run=1
    Wait For Line On Uart    UIM_ZEPHYR_TRANSPORT_DISPATCH_OK run=2 budget=3 owner_only=1
    Wait For Line On Uart    UIM_ZEPHYR_LIFECYCLE_OK run=2
    Wait For Line On Uart    UIM_ZEPHYR_LIFECYCLE_OK run=3
    Wait For Line On Uart    UIM_ZEPHYR_LIFECYCLE_OK run=4
    Wait For Line On Uart    UIM_ZEPHYR_UDP_SEND_FAILURE_OK runs=30
    Wait For Line On Uart    UIM_ZEPHYR_UDP_RX_CLOSE_OK runs=30
    Wait For Line On Uart    UIM_ZEPHYR_UDP_RX_TIMEOUT_RETRY_OK runs=30 timeouts=30    timeout=90
    Wait For Line On Uart    UIM_ZEPHYR_UDP_GENERATION_ISOLATION_OK
    Wait For Line On Uart    UIM_RESOURCE_THREAD role=owner
    Wait For Line On Uart    UIM_RESOURCE_THREAD role=other
    Wait For Line On Uart    UIM_RESOURCE_THREAD role=udp_rx
    Wait For Line On Uart    UIM_RESOURCE_THREAD role=other
    Wait For Line On Uart    UIM_RESOURCE_THREAD role=other
    Wait For Line On Uart    UIM_RESOURCE_THREAD role=other
    Wait For Line On Uart    UIM_RESOURCE_THREAD role=other
    Wait For Line On Uart    UIM_RESOURCE_RX_ROLE_MAP name=uim_udp_rx matches=1 status=PASS
    Wait For Line On Uart    UIM_RESOURCE_CORE_POOL
    Wait For Line On Uart    UIM_RESOURCE_CAPTURE_DONE
    Wait For Line On Uart    UIM_ZEPHYR_UDP_BIDIRECTIONAL_OK    timeout=20
    Wait For Line On Uart    UIM_ZEPHYR_UDP_QUEUE_BOUND_OK
    Wait For Line On Uart    UIM_IPV6_ENDPOINT_REJECT_OK
    Wait For Line On Uart    UIM_RESOURCE_THREAD_SUMMARY
    Wait For Line On Uart    UIM_RESOURCE_THREAD_MATCH_STATUS PASS
    Wait For Line On Uart    UIM_IPV6_CORE_UDP_E2E_OK frames=5 max_frame=1080    timeout=30
    Wait For Line On Uart    UIM_IPV6_PEER_RESOURCE logical_peers=2 peer0_frames=3 peer1_frames=2 peer_responder_threads=2
    Wait For Line On Uart    UIM_RESOURCE_QUEUES
    Wait For Line On Uart    UIM_RESOURCE_NET phase=shutdown_complete rx_pkt_current=0 rx_pkt_peak=256 rx_pkt_capacity=4 tx_pkt_current=0 tx_pkt_peak=128 tx_pkt_capacity=4 rx_data_pool=rx_bufs rx_data_capacity=16 rx_data_available=16 rx_data_live=0 rx_data_peak_used=9 tx_data_pool=tx_bufs tx_data_capacity=16 tx_data_available=16 tx_data_live=0 tx_data_peak_used=16
