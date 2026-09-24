# User operation

All actions are generated on button/contact release. Times below include the
30 ms debounce interval to normal human accuracy.

## Normal triggering

- RF: hold a learned remote button. The output remains LOW while frames arrive.
  About 250 ms after the transmission stops, the output pulses HIGH once.
- Manual input: connect the Manual Trigger input to GND. The output remains LOW
  while grounded and pulses once after the contact opens.
- Holding either input cannot generate repeated pulses.

## Learn a remote button

1. Short-press Learn for less than 4 seconds.
2. Within 15 seconds, press and hold the desired remote button long enough to
   send at least three repeated frames.
3. The full 24-bit button code is saved and learn mode exits. Relearning an
   existing code does not create a duplicate or rewrite flash.

A short Learn press while already waiting cancels learn mode. Up to 10 codes
can be stored. Releasing the button used during learning is suppressed and does
not operate the relay.

## Set relay pulse duration

1. Hold Learn for 4-10 seconds and release to enter delay configuration.
2. Each subsequent short press advances one step through:
   `200 ms -> 500 ms -> 1 s -> 2 s -> 5 s -> 10 s -> 200 ms`.
3. Stop pressing. After 5 seconds of inactivity the selected value is saved
   and normal operation resumes.

The factory default is 500 ms. This low-cost board has no dedicated indicator,
so count presses from the known current setting during setup.

## Erase learned remotes

Hold Learn for at least 10 seconds and release. All learned RF codes are
erased. The selected pulse duration is retained.
