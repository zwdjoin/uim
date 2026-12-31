*** Settings ***
Resource          ${RENODE_ROOT}/tests/renode-keywords.robot
Library           Collections
Suite Setup       Renode Suite Setup
Suite Teardown    Renode Suite Teardown
Test Timeout      ${ROBOT_TIMEOUT}

*** Test Cases ***
Run Mixed UDP Contention
    Execute Command    emulation SetSeed ${SEED}
    Execute Command    emulation CreateIEEE802_15_4Medium "wireless"
    ${limit}=    Evaluate    int(${NODES}) + 1
    ${testers}=    Create List
    FOR    ${i}    IN RANGE    1    ${limit}
        Execute Command    mach create "n${i}"
        Execute Command    machine LoadPlatformDescription @${RENODE_ROOT}/platforms/cpus/nrf52840.repl
        Execute Command    connector Connect sysbus.radio wireless
        Execute Command    wireless SetPacketHookFromFile sysbus.radio @${CURDIR}/pre12_2_4_observe_air.py
        Execute Command    uart0 CreateFileBackend @${UART_DIR}/N${i}.uart.log
        IF    ${DROP_ACK}
            Execute Command    wireless SetPacketHookFromFile sysbus.radio @${CURDIR}/pre12_2_4_drop_ack.py
        END
        Execute Command    sysbus LoadELF @${ELF}
        Execute Command    sysbus WriteDoubleWord `sysbus GetSymbolAddress "c1b_multi_role"` ${i}
        Execute Command    sysbus WriteDoubleWord `sysbus GetSymbolAddress "c1b_multi_nodes"` ${NODES}
        ${size}=    Evaluate    [int(x) for x in "${SIZES}".split(",")][${i}-1]
        ${expected}=    Evaluate    [int(x) for x in "${SIZES}".split(",")][(${i}-2)%int(${NODES})]
        ${period}=    Evaluate    [int(x) for x in "${PERIODS}".split(",")][${i}-1]
        Execute Command    sysbus WriteDoubleWord `sysbus GetSymbolAddress "c1b_multi_bytes"` ${size}
        Execute Command    sysbus WriteDoubleWord `sysbus GetSymbolAddress "c1b_multi_period_ms"` ${period}
        Execute Command    sysbus WriteDoubleWord `sysbus GetSymbolAddress "c1b_multi_gate"` 0
        Execute Command    sysbus WriteDoubleWord `sysbus GetSymbolAddress "c1b_multi_expected_bytes"` ${expected}
        Execute Command    sysbus WriteDoubleWord `sysbus GetSymbolAddress "c1b_multi_recovery_ms"` ${RECOVERY_MS}
        Execute Command    sysbus WriteDoubleWord `sysbus GetSymbolAddress "c1b_multi_window_ms"` ${WINDOW_MS}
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
