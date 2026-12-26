*** Settings ***
Resource          ${RENODE_ROOT}/tests/renode-keywords.robot
Suite Setup       Renode Suite Setup
Suite Teardown    Renode Suite Teardown
Test Timeout      60 seconds
*** Test Cases ***
Capture
    Execute Command    mach create
    Execute Command    machine LoadPlatformDescription @${RENODE_ROOT}/platforms/cpus/nrf52840.repl
    Execute Command    sysbus LoadELF @${ELF}
    Execute Command    uart0 CreateFileBackend @${UARTLOG}
    Create Terminal Tester    sysbus.uart0
    Start Emulation
    Wait For Line On Uart    PROJECT EXECUTION    timeout=35
