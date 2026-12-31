*** Settings ***
Resource          ${RENODE_ROOT}/tests/renode-keywords.robot
Suite Setup       Renode Suite Setup
Suite Teardown    Renode Suite Teardown
Test Teardown     Reset Emulation
Test Timeout      60 seconds

*** Keywords ***
Create Radio Pair
    Execute Command    emulation CreateIEEE802_15_4Medium "wireless"
    Execute Command    mach create "a"
    Execute Command    machine LoadPlatformDescription @${PLATFORM}
    Execute Command    connector Connect sysbus.radio wireless
    Configure Radio
    Execute Command    mach create "b"
    Execute Command    machine LoadPlatformDescription @${PLATFORM}
    Execute Command    connector Connect sysbus.radio wireless
    Configure Radio

Configure Radio
    Execute Command    sysbus WriteDoubleWord 0x20000000 0x0000006f
    Execute Command    cpu PC 0x20000000
    Execute Command    cpu PerformanceInMips 1
    Execute Command    sysbus WriteDoubleWord 0x40001510 15
    Execute Command    sysbus WriteDoubleWord 0x40001504 0x20000000
    Execute Command    sysbus WriteDoubleWord 0x40001514 0x4000008
    Execute Command    sysbus WriteDoubleWord 0x40001518 0x40
    Execute Command    sysbus WriteDoubleWord 0x40001534 0x202
    Execute Command    sysbus WriteDoubleWord 0x40001538 0x11021
    Execute Command    sysbus WriteByte 0x20000000 5
    Execute Command    sysbus WriteByte 0x20000001 2
    Execute Command    sysbus WriteByte 0x20000002 0
    Execute Command    sysbus WriteByte 0x20000003 90

*** Test Cases ***
Separated Receiver Accepts Frame
    Create Radio Pair
    Execute Command    emulation SetGlobalQuantum "0.000001"
    Execute Command    sysbus WriteDoubleWord 0x40001200 0x80000
    Execute Command    sysbus WriteDoubleWord 0x40001004 1
    Execute Command    emulation RunFor "0.000130"
    Execute Command    mach set "a"
    Execute Command    sysbus WriteDoubleWord 0x40001200 0x40000
    Execute Command    sysbus WriteDoubleWord 0x40001000 1
    Execute Command    emulation RunFor "0.000482"
    Execute Command    mach set "b"
    ${crc}=    Execute Command    sysbus ReadDoubleWord 0x40001130
    Should Be Equal As Integers    ${crc}    1

Both Radios Transmit After Clear Channel
    Create Radio Pair
    Execute Command    emulation SetGlobalQuantum "0.000001"
    Execute Command    sysbus WriteDoubleWord 0x40001004 1
    Execute Command    mach set "a"
    Execute Command    sysbus WriteDoubleWord 0x40001004 1
    Execute Command    emulation RunFor "0.000130"
    Execute Command    sysbus WriteDoubleWord 0x4000102c 1
    Execute Command    mach set "b"
    Execute Command    sysbus WriteDoubleWord 0x4000102c 1
    Execute Command    emulation RunFor "0.000128"
    ${b}=    Execute Command    sysbus ReadDoubleWord 0x40001144
    Should Be Equal As Integers    ${b}    1
    Execute Command    sysbus WriteDoubleWord 0x40001200 0x40000
    Execute Command    sysbus WriteDoubleWord 0x40001000 1
    Execute Command    mach set "a"
    ${a}=    Execute Command    sysbus ReadDoubleWord 0x40001144
    Should Be Equal As Integers    ${a}    1
    Execute Command    sysbus WriteDoubleWord 0x40001200 0x40000
    Execute Command    sysbus WriteDoubleWord 0x40001000 1
    Execute Command    emulation RunFor "0.000482"
    ${a}=    Execute Command    sysbus ReadDoubleWord 0x40001130
    Should Be Equal As Integers    ${a}    0
    Execute Command    mach set "b"
    ${b}=    Execute Command    sysbus ReadDoubleWord 0x40001130
    Should Be Equal As Integers    ${b}    0
