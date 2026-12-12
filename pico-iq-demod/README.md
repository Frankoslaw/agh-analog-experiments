# Raspberry Pi Pico I/Q demodulator

This program implements a variant of the mixed I/Q example from
[`playbooks/quadrature-modulation.ipynb`](../playbooks/quadrature-modulation.ipynb).
At a virtual 500 kHz sample rate, it generates a 0.5-amplitude 2 kHz sine-wave
I signal and a 0.3-amplitude 10 kHz cosine-wave Q signal. Their different
frequencies and amplitudes make the recovered channels easy to compare with
their sources. It modulates them onto a 125 kHz carrier, stores
4,000 RF samples, then repeatedly downconverts those samples with the notebook's
`2 * RF * cos` and `-2 * RF * sin` mixers. Independent 41-tap, 30 kHz Hamming
low-pass FIR filters recover I and Q. Their coefficients are the notebook's
`scipy.signal.firwin` values.

The hardware independent Zig [`dsp-core`](../dsp-core) owns signal generation,
FIR filtering, I/Q demodulation, command handling, and message dispatch. This
frontend's [`pico_platform.c`](pico_platform.c) handles USB connection, text
command decoding, CSV response/sample encoding, and timing. A different
frontend can use packed binary or RTT without changing the core API.

## Build and flash

```sh
export PICO_SDK_PATH=/path/to/pico-sdk
zig version # Zig 0.17.1 is required on PATH
cmake -S pico-iq-demod -B pico-iq-demod/build -DPICO_BOARD=pico
cmake --build pico-iq-demod/build
```

For a Pico 2, use `-DPICO_BOARD=pico2`. Hold **BOOTSEL** while plugging in the
board, then copy `pico-iq-demod/build/pico_iq_demod.uf2` to the mounted
`RPI-RP2` drive. Open the board's USB serial port, for example:

```sh
picocom /dev/ttyACM0 -b 115200
```

Sample output is CSV: `index,rf,i_source,q_source,i_demod,q_demod`. The index repeats
from 0 to 3999. The recovered signals lag the source by 20 virtual samples
because the 41-tap FIR has that group delay. The filter histories continue
across buffer repeats and USB reconnections.

[`iq-graphs/graph-vector.py`](../iq-graphs/graph-vector.py) treats the filtered I and Q as the complex envelope `I + jQ`:
`magnitude = sqrt(I² + Q²)` is peak carrier amplitude,
`phase_deg = atan2(Q, I)` is relative to the 125 kHz carrier,
`rms = magnitude / sqrt(2)` is the equivalent sine-carrier RMS, and
`level_dbfs = 20 log10(magnitude / 1.0)` uses 1.0 sample unit as full scale.
Phase is undefined when magnitude is at or below `1e-6`; level is floored at
−120 dBFS. These are instantaneous values after FIR delay, not an average over
the buffer. They are in volts only if the RF input samples are calibrated in
volts; the current buffer is simulated.

The program waits for a USB serial connection and a `RUN` command, then prints
one row about every 5 ms. The virtual 500 kHz rate defines the signal values; it is **not** a
real-time ADC or USB output rate. No ADC or UART pins are used.

## Commands

Send newline-terminated commands over USB serial (uppercase names):

| Command | Effect |
| --- | --- |
| `STATUS` | Report the current run and configuration. |
| `TAPS 0.25 0.5 0.25` | Replace both FIR filters with 1–64 coefficients and clear their histories. |
| `DEMOD 2 -2 15` | Set I/Q mixer gains and a stage bitmask. Bits 1 and 2 enable I and Q mixing; bits 4 and 8 enable I and Q filtering. Use `0` to bypass all stages. |
| `RUN 100` | Emit exactly 100 samples, then stop. |
| `RUN FOREVER` | Emit samples until `STOP`. |
| `STOP` | Stop the active run. |
| `RESET` | Restore default taps and stages, clear filter histories, reset the sample index, and stop. |

Each accepted command emits `RSP,command,status,mode,remaining,taps,stages,i_gain,q_gain`.
Status `0` means success; `1` means unknown command kind; `2` means invalid
payload; `3` marks the end of a finite run. Mode `0` is stopped, `1` is finite,
and `2` is continuous. Malformed text commands emit `ERR,syntax`. These lines
are separate from sample rows and are ignored by the graph scripts.

## Live graphs

With the board connected, run either script from the repository root:

```sh
uv run --with pyserial iq-graphs/graph.py /dev/ttyACM0 --run FOREVER
uv run --with pyserial iq-graphs/graph-vector.py /dev/ttyACM0 --run FOREVER
```

`graph.py` shows RF and the source/recovered I and Q signals, plus a separate
I/Q plane with a moving point for the latest recovered sample.
`graph-vector.py` shows RF, magnitude, RMS, phase, and level, plus a separate
polar plot with the latest sample's phase and magnitude. Each time-series graph
shows a rolling 500 received samples; use
`--window 1000` to show more. Close `picocom` before opening the same port.
