# EV1527 / EV1537 RF decoding

The receiver DATA signal is captured on both edges through `PC4/EXTI4`. The ISR
stores only elapsed 6 MHz SysTick counts and the new pin level in a 32-entry
ring buffer. Classification and frame assembly run in the cooperative main
loop.

## Frame model

The decoder accepts the common 24-bit EV1527 pulse-distance format:

- zero: short HIGH, long LOW
- one: long HIGH, short LOW
- sync: short HIGH, long LOW gap

The full 24-bit value is learned. This intentionally treats each remote button
code as a separate learnable entry. It is more robust across clones than
assuming every transmitter uses exactly 20 address bits plus 4 data bits, and
it prevents an unlearned button on an otherwise learned handset from firing.

## Tolerance and validation

No exact nominal pulse width is hard-coded. The shorter member of each data
pair must be 150-800 us; the longer member must be 2.0-5.5 times the shorter.
The sync LOW window is 5-20 ms. A frame is discarded immediately on a bad
pair, excess bit, or capture overflow.

Three identical frames with no more than 120 ms between frames are required.
After validation, matching learned frames refresh the held-remote state. When
frames stop for 250 ms, one relay pulse is generated on release. Further polls
cannot retrigger until another validated press is seen.

## Tuning after measurement

Capture several remotes at the `PC4` test point with a logic analyzer. Adjust
only the `RF_*` constants in `firmware/include/config.h`:

1. Set `RF_SHORT_MIN_US` below the smallest observed short pulse with margin.
2. Set `RF_SHORT_MAX_US` above the largest observed short pulse but below the
   smallest long pulse.
3. Keep ratio limits broad enough for temperature/supply drift without
   accepting pairs whose two halves are nearly equal.
4. Set the sync window around measured inter-frame LOW gaps.

Run `scripts/test.ps1` after changing any threshold.

## Optional debug build

`scripts/build.ps1 -Environment debug` enables compact decoded-frame and state
messages through ch32fun's SWIO debug channel. It does not reserve a UART pin.
Production `release` builds compile these messages out.
