*** Settings ***
Resource          ${RENODE_ROOT}/tests/renode-keywords.robot
Suite Setup       Renode Suite Setup
Suite Teardown    Renode Suite Teardown

*** Keywords ***
Create Radio
    Execute Command    mach create
    Execute Command    machine LoadPlatformDescription @${RENODE_ROOT}/platforms/cpus/nrf52840.repl
    Execute Command    sysbus WriteDoubleWord 0x40001510 15
    Execute Command    cpu IsHalted true
    Execute Command    sysbus WriteDoubleWord 0x40001504 0x20000000
    Execute Command    sysbus WriteDoubleWord 0x40001514 0x04000008
    Execute Command    sysbus WriteDoubleWord 0x40001518 0x40
    Execute Command    sysbus WriteDoubleWord 0x40001534 0x202
    Execute Command    sysbus WriteDoubleWord 0x40001538 0x11021
    Execute Command    sysbus WriteDoubleWord 0x40001104 0

Inject Frame
    Execute Python    radio = self.Machine['sysbus.radio']; radio.ReceiveFrame(System.Array[System.Byte]([0,5,2,0,90,0x67,0x48]), radio)

*** Test Cases ***
Discard Frame Injected While Disabled
    Create Radio
    Inject Frame
    ${before}=    Execute Command    sysbus ReadDoubleWord 0x40001104
    Should Be Equal As Integers    ${before}    0
    Execute Command    emulation RunFor "0.001"
    Execute Command    sysbus WriteDoubleWord 0x40001004 1
    Execute Command    emulation RunFor "0.001"
    Execute Command    sysbus WriteDoubleWord 0x40001008 1
    Execute Command    emulation RunFor "0.0002"
    ${after}=    Execute Command    sysbus ReadDoubleWord 0x40001104
    Should Be Equal As Integers    ${after}    0

Control Frame Injected While Receiving
    Create Radio
    Execute Command    sysbus WriteDoubleWord 0x40001004 1
    Execute Command    emulation RunFor "0.001"
    Execute Command    sysbus WriteDoubleWord 0x40001008 1
    Inject Frame
    Execute Command    emulation RunFor "0.0002"
    ${after}=    Execute Command    sysbus ReadDoubleWord 0x40001104
    Should Be Equal As Integers    ${after}    1
