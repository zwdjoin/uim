*** Settings ***
Resource          ${RENODE_ROOT}/tests/renode-keywords.robot
Suite Setup       Renode Suite Setup
Suite Teardown    Renode Suite Teardown
Test Timeout      300 seconds
*** Variables ***
${QUANTUM}    0.00001
*** Test Cases ***
Run Continuous Wireless With Passive Air Trace
    Execute Command    emulation SetSeed ${SEED}
    Execute Command    emulation CreateIEEE802_15_4Medium "wireless"
    Execute Command    mach create "a"
    Execute Command    machine LoadPlatformDescription @${RENODE_ROOT}/platforms/cpus/nrf52840.repl
    Execute Command    connector Connect sysbus.radio wireless
    Execute Command    wireless SetPacketHookFromFile sysbus.radio @${CURDIR}/pre12_2_4_observe_air.py
    Execute Command    uart0 CreateFileBackend @${UART_A}
    Execute Command    sysbus LoadELF @${ELF_A}
    ${a}=    Create Terminal Tester    sysbus.uart0    machine=a
    Execute Command    mach create "b"
    Execute Command    machine LoadPlatformDescription @${RENODE_ROOT}/platforms/cpus/nrf52840.repl
    Execute Command    connector Connect sysbus.radio wireless
    Execute Command    wireless SetPacketHookFromFile sysbus.radio @${CURDIR}/pre12_2_4_observe_air.py
    Execute Command    uart0 CreateFileBackend @${UART_B}
    Execute Command    sysbus LoadELF @${ELF_B}
    ${b}=    Create Terminal Tester    sysbus.uart0    machine=b
    Execute Command    emulation SetGlobalQuantum "${QUANTUM}"
    Start Emulation
    Wait For Line On Uart    C1B_READY    testerId=${a}    timeout=240
    Wait For Line On Uart    C1B_READY    testerId=${b}    timeout=240
    Execute Command    pause
    Execute Command    mach set "a"
    Execute Command    sysbus WriteDoubleWord `sysbus GetSymbolAddress "c1b_start_gate"` 1
    Execute Command    mach set "b"
    Execute Command    sysbus WriteDoubleWord `sysbus GetSymbolAddress "c1b_start_gate"` 1
    Start Emulation
    Wait For Line On Uart    C1B_WIRELESS_RESULT    testerId=${a}    timeout=240
    Wait For Line On Uart    C1B_WIRELESS_RESULT    testerId=${b}    timeout=240
