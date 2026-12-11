# Pico IQ demodulation demo

This program implements the mixed I/Q example from
[`playbooks/quadrature-modulation.ipynb`](../playbooks/quadrature-modulation.ipynb).
At a virtual 500 kHz sample rate, it generates a 2 kHz square-wave I signal and
a 5 kHz sine-wave Q signal. It modulates them onto a 125 kHz carrier, stores
4,000 RF samples, then repeatedly downconverts those samples with the notebook's
`2 * RF * cos` and `-2 * RF * sin` mixers. Independent 41-tap, 30 kHz Hamming
low-pass FIR filters recover I and Q. Their coefficients are the notebook's
`scipy.signal.firwin` values.

The FIR engine is shared with [`pico-fir`](../pico-fir): both targets compile
[`fir.c`](../pico-fir/fir.c), which holds the streaming delay line and
multiply-accumulate loop. Each demo owns its tap values and filter state, so
the implementation can be optimized in one place later.

## Build and flash

```sh
export PICO_SDK_PATH=/path/to/pico-sdk
cmake -S pico-iq-demod -B pico-iq-demod/build -DPICO_BOARD=pico
cmake --build pico-iq-demod/build
```

For a Pico 2, use `-DPICO_BOARD=pico2`. Hold **BOOTSEL** while plugging in the
board, then copy `pico-iq-demod/build/pico_iq_demod.uf2` to the mounted
`RPI-RP2` drive. Open the board's USB serial port, for example:

```sh
picocom /dev/ttyACM0 -b 115200
```

Output is CSV: `index,rf,i_source,q_source,i_demod,q_demod`. The index repeats
from 0 to 3999. The recovered signals lag the source by 20 virtual samples
because the 41-tap FIR has that group delay. The filter histories continue
across buffer repeats and USB reconnections.

The program waits for a USB serial connection and prints one row about every
5 ms. The virtual 500 kHz rate defines the signal values; it is **not** a
real-time ADC or USB output rate. No ADC or UART pins are used.
