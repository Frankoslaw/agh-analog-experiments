"""Live plot of the Pico FIR CSV stream."""

import argparse
from collections import deque

import matplotlib.pyplot as plt
import serial
from matplotlib.animation import FuncAnimation


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("port", help="Pico USB serial port, e.g. /dev/ttyACM0")
    parser.add_argument("--window", type=int, default=500, help="visible samples (default: 500)")
    args = parser.parse_args()
    if args.window < 2:
        parser.error("--window must be at least 2")

    samples = deque(maxlen=args.window)
    inputs = deque(maxlen=args.window)
    filtered = deque(maxlen=args.window)
    pending = bytearray()
    count = 0

    fig, ax = plt.subplots()
    input_line, = ax.plot([], [], label="Input", alpha=0.7)
    filtered_line, = ax.plot([], [], label="Filtered")
    ax.set(xlabel="Received sample", ylabel="Amplitude", ylim=(-1, 1), title="Pico FIR")
    ax.legend(loc="upper right")

    with serial.Serial(args.port, 115200, timeout=0) as port:
        def update(_):
            nonlocal count
            pending.extend(port.read(min(port.in_waiting, 16384)))
            while b"\n" in pending:
                row, _, remainder = pending.partition(b"\n")
                pending[:] = remainder
                try:
                    index, source, output = row.decode().strip().split(",")
                    int(index)
                    source, output = float(source), float(output)
                except (ValueError, UnicodeError):
                    continue  # CSV header or an incomplete/corrupt row
                samples.append(count)
                inputs.append(source)
                filtered.append(output)
                count += 1
            if len(pending) > 1024:
                pending.clear()
            if samples:
                input_line.set_data(samples, inputs)
                filtered_line.set_data(samples, filtered)
                ax.set_xlim(max(0, count - args.window), max(args.window, count))

        animation = FuncAnimation(fig, update, interval=50, cache_frame_data=False)
        plt.show()
        animation.pause()


if __name__ == "__main__":
    main()
