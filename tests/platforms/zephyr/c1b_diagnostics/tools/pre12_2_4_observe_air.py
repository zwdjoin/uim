# Passive test-only packet hook. Never changes the packet.
from Antmicro.Renode.Logging import LogLevel

if len(packet) >= 3:
    self.Log(LogLevel.Warning, "UIM_AIR_RX " + "".join("%02x" % int(b) for b in packet))
