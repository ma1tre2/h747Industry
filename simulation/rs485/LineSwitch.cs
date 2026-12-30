using Antmicro.Renode.Core;

namespace Antmicro.Renode.Peripherals.Miscellaneous
{
    // Open the link for one complete burst. The UART event still fires, but
    // the far end never sees DE asserted and discards all bytes in that burst.
    public sealed class LineSwitch : IPeripheral, IGPIOReceiver
    {
        public LineSwitch(IGPIOReceiver target)
        {
            this.target = target;
        }

        public int OpenOnBurst { get; set; }
        public int Bursts { get; private set; }

        public void Reset()
        {
            Bursts = 0;
            enabled = false;
        }

        public void OnGPIO(int line, bool value)
        {
            if(value && !enabled) Bursts++;
            enabled = value;
            target.OnGPIO(0, value && Bursts != OpenOnBurst);
        }

        private bool enabled;
        private readonly IGPIOReceiver target;
    }
}
