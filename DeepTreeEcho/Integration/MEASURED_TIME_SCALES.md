# Measured time scales

Maps the nine temporal scales of the time crystal neuron (Nanobrain Fig 6.14) onto processes that
actually run in this repo. It is the
companion to `../TimeCrystal/`, which adds a new oscillator clock from the generated model; this
adds no clock, only measurements of what was already running. The table lives in `MeasuredTimeScales.h`; this page explains it.

| Scale | Process | Period | Component | How the period is known |
|---|---|---|---|---|
| 8 ms | *(none)* | | | |
| 26 ms | body-schema sync | 33 ms | Io-Ch | declared |
| 52 ms | 4E cognition tick | 50 ms | Me | declared |
| 52 ms | blink, lid closing | 70 ms | Ac | measured |
| 0.11 s | cognitive step | 0.1 s | AIS[3] | measured |
| 0.11 s | gaming mastery tick | 0.1 s | An-n | declared |
| 0.16 s | reaction onset | 0.16 s | Se-n | measured |
| 0.25 s | provider poll | 0.25 s | Ax-d | measured |
| 0.25 s | pose smoothing half-life | 0.25 s | Fi-lo | measured |
| 0.25 s | whole blink | 0.25 s | Mu-p | measured |
| 0.33 s | stream handoff (3 streams, 4 steps apart) | 0.4 s | Rh | measured |
| 0.5 s | gap between saccades | 0.47 s mean | Au | measured |
| 0.5 s | goal progress update | 0.5 s | Gl | declared |
| 1 s | neck sway | 0.88 s | Me-Rh | measured |
| 1 s | Sys6 step | 1.0 s | Sy-c | measured |
| 1 s | 12-step cognitive cycle | 1.2 s | Fi-lo | measured |
| slower | gap between blinks | 4 s mean | | measured |
| slower | breath | 4.3 s | | measured |
| slower | `DeepTreeEchoCore` 12-step cycle | 12 s | | declared |
| slower | Sys6 cycle | 30 s | | measured |

- **Measured**: a test runs the real code and times it. **Declared**: the code does not build
  without Unreal, so the test only checks that the constant in the source is unchanged.
- A process joins a scale only if its period is within half an octave (a factor of 1.41) of it.
- **8 ms is empty on purpose.** A 60 fps tick is 16.7 ms, so no per-frame process can express it.
- Component names are analogies chosen by function. Only the periods are tested.
- Pose-dependent periods are for the neutral pose: a sharper player reacts faster, for example.
- **There are two 12-step cycles.** `Cognitive/CognitiveCycleManager` takes 0.1 s per step;
  `Core/DeepTreeEchoCore` declares 1 s per step, which is the length `../TimeCrystal/` uses.

Run the checks:

```bash
./DeepTreeEcho/Tests/run_all.sh        # includes StandaloneMeasuredTimeScales
./Scripts/verify-engine-clocks.sh      # cognitive cycle, Sys6 and OpenCog clocks
```
