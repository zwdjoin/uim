*** Settings ***
Resource          ${RENODE_ROOT}/tests/renode-keywords.robot
Suite Setup       Renode Suite Setup
Suite Teardown    Renode Suite Teardown
Test Timeout      90 seconds
*** Test Cases ***
Temperature System Workqueue
    Execute Command    mach create "temp-test"
    Execute Command    machine LoadPlatformDescription @${RENODE_ROOT}/platforms/cpus/nrf52840.repl
    Execute Command    uart0 CreateFileBackend @${UART}
    Execute Command    sysbus LoadELF @${ELF}
    ${uart}=    Create Terminal Tester    sysbus.uart0
    Start Emulation
    Wait For Line On Uart    TEMP_WORKQUEUE_RESULT fetch=0 sentinel=1    testerId=${uart}    timeout=15
