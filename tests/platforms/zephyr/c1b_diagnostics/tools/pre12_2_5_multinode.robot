*** Settings ***
Resource          ${RENODE_ROOT}/tests/renode-keywords.robot
Library           Collections
Suite Setup       Renode Suite Setup
Suite Teardown    Renode Suite Teardown
Test Timeout      300 seconds

*** Test Cases ***
Run Unordered UDP Contention
    Execute Command    emulation SetSeed ${SEED}
    Execute Command    emulation CreateIEEE802_15_4Medium "wireless"
    ${limit}=    Evaluate    int(${NODES}) + 1
    ${testers}=    Create List
    FOR    ${i}    IN RANGE    1    ${limit}
        Execute Command    mach create "n${i}"
        Execute Command    machine LoadPlatformDescription @${RENODE_ROOT}/platforms/cpus/nrf52840.repl
        Execute Command    connector Connect sysbus.radio wireless
        Execute Command    uart0 CreateFileBackend @${UART_DIR}/N${i}.uart.log
        Execute Command    sysbus LoadELF @${ELF}
        Execute Command    sysbus WriteDoubleWord `sysbus GetSymbolAddress "c1b_multi_role"` ${i}
        Execute Command    sysbus WriteDoubleWord `sysbus GetSymbolAddress "c1b_multi_nodes"` ${NODES}
        Execute Command    sysbus WriteDoubleWord `sysbus GetSymbolAddress "c1b_multi_bytes"` ${BYTES}
        Execute Command    sysbus WriteDoubleWord `sysbus GetSymbolAddress "c1b_multi_period_ms"` ${PERIOD}
        Execute Command    sysbus WriteDoubleWord `sysbus GetSymbolAddress "c1b_multi_gate"` 0
        Execute Command    sysbus WriteDoubleWord `sysbus GetSymbolAddress "c1b_multi_expected_bytes"` 0
        Execute Command    sysbus WriteDoubleWord `sysbus GetSymbolAddress "c1b_multi_recovery_ms"` 0
        ${tester}=    Create Terminal Tester    sysbus.uart0    machine=n${i}
        Append To List    ${testers}    ${tester}
    END
    Execute Command    emulation SetGlobalQuantum "${QUANTUM}"
    Start Emulation
    FOR    ${tester}    IN    @{testers}
        Wait For Line On Uart    C1B_MULTI_READY    testerId=${tester}    timeout=240
    END
    Execute Command    pause
    FOR    ${i}    IN RANGE    1    ${limit}
        Execute Command    mach set "n${i}"
        Execute Command    sysbus WriteDoubleWord `sysbus GetSymbolAddress "c1b_multi_gate"` 1
    END
    Start Emulation
    FOR    ${tester}    IN    @{testers}
        Wait For Line On Uart    C1B_MULTI_DONE    testerId=${tester}    timeout=240
    END
