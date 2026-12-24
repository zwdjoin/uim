*** Settings ***
Resource          ${RENODE_ROOT}/tests/renode-keywords.robot
Suite Setup       Renode Suite Setup
Suite Teardown    Renode Suite Teardown

*** Variables ***
${ELF}    ${UIM_ZEPHYR_ELF}

*** Test Cases ***
Core Runtime Lifecycle And Fault Injection With Three Dispatch Generations
    Execute Command    mach create "uim"
    Execute Command    machine LoadPlatformDescription @${RENODE_ROOT}/platforms/cpus/nrf52840.repl
    Execute Command    sysbus LoadELF @${ELF}
    Create Terminal Tester    sysbus.uart0
    Start Emulation
    Wait For Line On Uart    UIM_ZEPHYR_FAULT memory_exhaustion
    Wait For Line On Uart    UIM_ZEPHYR_FAULT close_busy_recovery
    Wait For Line On Uart    UIM_ZEPHYR_LIFECYCLE_OK run=1
    Wait For Line On Uart    UIM_ZEPHYR_TRANSPORT_DISPATCH_OK run=2 budget=3 owner_only=1
    Wait For Line On Uart    UIM_ZEPHYR_LIFECYCLE_OK run=2
    Wait For Line On Uart    UIM_ZEPHYR_LIFECYCLE_OK run=3
    Wait For Line On Uart    UIM_ZEPHYR_LIFECYCLE_OK run=4
    Wait For Line On Uart    UIM_ZEPHYR_UDP_BIDIRECTIONAL_OK    timeout=20
    Wait For Line On Uart    UIM_ZEPHYR_UDP_QUEUE_BOUND_OK
