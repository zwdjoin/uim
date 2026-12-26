*** Settings ***
Resource          ${RENODE_ROOT}/tests/renode-keywords.robot
Suite Setup       Renode Suite Setup
Suite Teardown    Renode Suite Teardown
Test Timeout      120 seconds
*** Test Cases ***
Validate Failure Observation
    Execute Command    mach create
    Execute Command    machine LoadPlatformDescription @${RENODE_ROOT}/platforms/cpus/nrf52840.repl
    Execute Command    sysbus LoadELF @${ELF}
    Execute Command    uart0 CreateFileBackend @${UARTLOG}
    Create Terminal Tester    sysbus.uart0
    Start Emulation
    Wait For Line On Uart    C1B_FAULT_RESULT send=-1 send_errno=9 recv=-1 recv_errno=9 core=1
    Wait For Line On Uart    C1B_EVENT i=0
    Wait For Line On Uart    C1B_EVENT i=1
    Wait For Line On Uart    C1B_EVENT i=2
    Wait For Line On Uart    C1B_TRACE_END    timeout=100
