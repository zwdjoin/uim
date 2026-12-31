# Renode packet hook, one ACK loss per receiving radio. Test-only.
from Antmicro.Renode.Logging import LogLevel

if not globals().get("ack_dropped", False) and len(packet) >= 7 and packet[1] == 5 and (packet[2] & 7) == 2:
    ack_dropped = True
    # An invalid IEEE PHR is discarded by the receiver model.
    packet[1] = 0
    self.Log(LogLevel.Warning, "UIM_TEST_ACK_DROPPED")
