*** Settings ***
Resource ${RENODE_ROOT}/tests/renode-keywords.robot
Suite Setup Renode Suite Setup
Suite Teardown Renode Suite Teardown
Test Timeout 90 seconds
*** Test Cases ***
Zephyr L2 Retry
    Execute Command    mach create
    Execute Command    machine LoadPlatformDescription @${RENODE_ROOT}/platforms/cpus/nrf52840.repl
    Execute Command    sysbus LoadELF @${ELF}
    ${uart}=    Create Terminal Tester    sysbus.uart0
    Start Emulation
    Wait For Line On Uart    PROJECT EXECUTION SUCCESSFUL    testerId=${uart}    timeout=30
