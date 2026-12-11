# Pico FIR demo

This program runs the hand-built ten-tap FIR from
[`playbooks/fir-filters.ipynb`](../playbooks/fir-filters.ipynb). Its coefficients
are `[1, 2, 3, 4, 5, 5, 4, 3, 2, 1] / 30`, with a zero-filled delay line at
startup. It filters a repeating 4,000-sample buffer containing equal-amplitude
5 kHz and 225 kHz tones, generated at the notebook's 500 kHz *virtual* sample
rate. The buffer joins cleanly when it repeats, and the FIR history continues
across that boundary.

## Build and flash

```sh
export PICO_SDK_PATH=/path/to/pico-sdk
cmake -S pico-fir -B pico-fir/build -DPICO_BOARD=pico
cmake --build pico-fir/build
```

For a Pico 2, use `-DPICO_BOARD=pico2`. Hold **BOOTSEL** while plugging in the
board, then copy `pico-fir/build/pico_fir.uf2` to the mounted `RPI-RP2` drive.

Open the board's USB serial port at any baud rate, for example:

```sh
picocom /dev/ttyACM0 -b 115200
```

The output is CSV: `index,input,filtered`. The index runs from 0 to 3999 and
then repeats. The program waits for a USB serial connection before printing.
It prints one row about every 5 ms so a terminal can keep up; this is a
simulation of samples defined at 500 kHz, **not** real-time 500 kHz acquisition
or USB transmission. No ADC or UART pins are used.

## Live graph

With the board connected, run from the repository root:

```sh
uv run --with pyserial pico-fir/graph.py /dev/ttyACM0
```

The graph shows a rolling 500 received samples of the input and filtered
signals. Use `--window 1000` to show more samples. Close `picocom` first if it
is using the same port.
