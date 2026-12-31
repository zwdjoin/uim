from pathlib import Path
import sys
r=Path(sys.argv[1])/'src'
def edit(p, changes):
 p=r/p
 s=p.read_text(encoding='utf-8-sig')
 for old,new in changes:
  if s.count(old)!=1: raise ValueError((str(p),old[:80],s.count(old)))
  s=s.replace(old,new)
 p.write_text(s)
helper='''// Experimental trace only. No trace is written unless UIM_WINDOW_TRACE is set.
using System;
using System.IO;
using System.Runtime.CompilerServices;
using Antmicro.Renode.Core;
namespace Antmicro.Renode.Time
{
    public static class Pre12WindowTrace
    {
        private struct Entry { public ulong Local, Clock, A, B, C, D; public int Machine, Kind; public long Seq; }
        private const int Capacity = 32768, Pre = 16000, Post = 1500;
        private static readonly Entry[] Buffer = new Entry[Capacity];
        private static readonly object Gate = new object();
        private static readonly string Path = Environment.GetEnvironmentVariable("UIM_WINDOW_TRACE");
        private static long total, trigger = -1;
        private static bool stopped;
        static Pre12WindowTrace()
        {
            if(Path == null) return;
            AppDomain.CurrentDomain.ProcessExit += (_, __) =>
            {
                lock(Gate)
                {
                    long start = Math.Max(0, total - Capacity);
                    if(trigger >= 0) start = Math.Max(start, trigger - Pre);
                    using(var w = new StreamWriter(new FileStream(Path, FileMode.CreateNew, FileAccess.Write, FileShare.Read)))
                    {
                        w.WriteLine("sequence,local_ticks,clock_ticks,machine,kind,a,b,c,d");
                        for(long i = start; i < total; i++)
                        {
                            var e = Buffer[i % Capacity];
                            w.WriteLine($"{e.Seq},{e.Local},{e.Clock},{e.Machine},{e.Kind},{e.A},{e.B},{e.C},{e.D}");
                        }
                    }
                    File.WriteAllText(Path + ".summary", $"capacity={Capacity} total={total} start={start} trigger={trigger} frozen={stopped} overwritten={Math.Max(0, total-Capacity)}\\n");
                }
            };
        }
        public static void Record(IMachine machine, int kind, ulong a=0, ulong b=0, ulong c=0, ulong d=0)
        {
            if(Path == null || stopped) return;
            if(kind == 201 && !Relevant(b) && !Relevant(c)) return;
            if(kind == 202 && !Relevant(b) && !Relevant(c)) return;
            lock(Gate)
            {
                if(stopped) return;
                if(trigger < 0 && kind == 101 && a == 0x54c && c == 130 && b >= 130) trigger = total;
                Buffer[total % Capacity] = new Entry { Seq=total, Local=machine.LocalTimeSource.ElapsedVirtualTime.Ticks,
                    Clock=machine.ClockSource.CurrentValue.Ticks, Machine=RuntimeHelpers.GetHashCode(machine), Kind=kind,A=a,B=b,C=c,D=d };
                total++;
                if(trigger >= 0 && total >= trigger + Post) stopped = true;
            }
        }
        private static bool Relevant(ulong address)
        {
            var page = address & 0xfffff000UL;
            return page == 0x40001000 || page == 0x40008000 || page == 0x40017000 || page == 0x4000b000;
        }
        public static uint Hash(byte[] data)
        {
            unchecked { uint h = 2166136261; foreach(var b in data) h = (h ^ b) * 16777619; return h; }
        }
    }
}
'''
(r/'Emulator/Main/Time/Pre12WindowTrace.cs').write_text(helper)
T='Antmicro.Renode.Time.Pre12WindowTrace'
edit(Path('Emulator/Peripherals/Peripherals/Timers/NRF52840_Timer.cs'),[
 ('return base.ReadDoubleWord(offset);',f'''var result = base.ReadDoubleWord(offset);
            if(offset >= 0x540 && offset < 0x558) {T}.Record(Machine, 101, (ulong)offset, result, compares[1], running ? 1UL : 0UL);
            return result;'''),
 ('NRF52840Timing.Sync(Machine);\n            base.WriteDoubleWord(offset, value);',f'''NRF52840Timing.Sync(Machine);
            {T}.Record(Machine, 100, (ulong)offset, value, baseCount, running ? 1UL : 0UL);
            base.WriteDoubleWord(offset, value);'''),
 ('private void CompareReached()\n        {',f'''private void CompareReached()
        {{
            {T}.Record(Machine, 102, scheduledTarget, baseCount);''')])
edit(Path('Emulator/Peripherals/Peripherals/Miscellaneous/NRF52840_PPI.cs'),[
 ('NRF52840Timing.Sync(Machine);\n            if(offset',f'''NRF52840Timing.Sync(Machine);
            {T}.Record(Machine, 200, (ulong)offset, value);
            if(offset'''),
 ('if(!channelEnabled[id].Value) return;',f'''{T}.Record(Machine, 201, (ulong)id, eventEndpoint[id], taskEndpoint[id], channelEnabled[id].Value ? 1UL : 0UL);
            if(!channelEnabled[id].Value) return;'''),
 ('if(resetVersion != resetGeneration) return;',f'''{T}.Record(Machine, 202, (ulong)j, task, fork);
                        if(resetVersion != resetGeneration) return;''')])
edit(Path('Emulator/Peripherals/Peripherals/Miscellaneous/NRF52840_EGU.cs'),[
 ('base.WriteDoubleWord(offset, value);',f'''{T}.Record(Machine, 300, (ulong)offset, value);
            base.WriteDoubleWord(offset, value);'''),
 ('events[i].Value = true;',f'''{T}.Record(Machine, 301, (ulong)i);
                        events[i].Value = true;''')])
edit(Path('Emulator/Peripherals/Peripherals/Wireless/NRF52840_Radio.cs'),[
 ('var rxStamp = TimeDomainsManager.Instance.GetEffectiveVirtualTimeStamp();',f'''{T}.Record(Machine, 400, (ulong)radioState, (ulong)frame.Length, {T}.Hash(frame));
            var rxStamp = TimeDomainsManager.Instance.GetEffectiveVirtualTimeStamp();'''),
 ('private void SetEvent(Events @event)\n        {',f'''private void SetEvent(Events @event)
        {{
            {T}.Record(Machine, 401, (ulong)@event, (ulong)radioState);'''),
 ('var txStamp = TimeDomainsManager.Instance.GetEffectiveVirtualTimeStamp();',f'''var pos = addressLength + headerLengthInAir;
            if(payloadLengthInRAM >= 3 && pos + 2 < data.Length)
                {T}.Record(Machine, 404, payloadLengthOnAir, (ulong)(data[pos] | (data[pos+1] << 8)), data[pos+2], {T}.Hash(data));
            var txStamp = TimeDomainsManager.Instance.GetEffectiveVirtualTimeStamp();''')])
for name,number in [('TxEnable',1),('RxEnable',2),('Start',3),('Disable',0)]:
 edit(Path('Emulator/Peripherals/Peripherals/Wireless/NRF52840_Radio.cs'),[
  (f'private void {name}()\n        {{',f'''private void {name}()
        {{
            {T}.Record(Machine, 402, {number}, (ulong)radioState);''')])
edit(Path('Emulator/Main/Peripherals/Wireless/WirelessMedium.cs'),[
 ('var senderPosition = radios[sender];',f'''{T}.Record(sender.GetMachine(), 500, (ulong)packet.Length, {T}.Hash(packet));
            var senderPosition = radios[sender];'''),
 ('receiver.GetMachine().HandleTimeDomainEvent(receiver.ReceiveFrame',f'''{T}.Record(receiver.GetMachine(), 501, (ulong)packet.Length, {T}.Hash(packet), vts.TimeElapsed.Ticks);
                receiver.GetMachine().HandleTimeDomainEvent(receiver.ReceiveFrame''')])
