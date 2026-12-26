*** Settings ***
Resource          ${RENODE_ROOT}/tests/renode-keywords.robot
Suite Setup       Renode Suite Setup
Suite Teardown    Renode Suite Teardown
Test Timeout      120 seconds
*** Test Cases ***
Capture Core UDP Trace
    Execute Command    mach create
    Execute Command    machine LoadPlatformDescription @${RENODE_ROOT}/platforms/cpus/nrf52840.repl
    Execute Command    sysbus LoadELF @${ELF}
    Execute Command    uart0 CreateFileBackend @${UARTLOG}
    Create Terminal Tester    sysbus.uart0
    Start Emulation
    Wait For Line On Uart    C1B_TRACE_END    timeout=100
