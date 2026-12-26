*** Settings ***
Resource          ${RENODE_ROOT}/tests/renode-keywords.robot
Suite Setup       Renode Suite Setup
Suite Teardown    Renode Suite Teardown
Test Timeout      120 seconds
*** Test Cases ***
Capture Uninstrumented Core UDP Control
    Execute Command    mach create
    Execute Command    machine LoadPlatformDescription @${RENODE_ROOT}/platforms/cpus/nrf52840.repl
    Execute Command    sysbus LoadELF @${ELF}
    Execute Command    uart0 CreateFileBackend @${UARTLOG}
    Create Terminal Tester    sysbus.uart0
    Start Emulation
    Wait For Line On Uart    UIM_IPV6_CORE_UDP_E2E_OK    timeout=100
