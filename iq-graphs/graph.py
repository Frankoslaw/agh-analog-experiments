"""Live plot of an I/Q demodulator CSV stream."""

import argparse
from collections import deque

import matplotlib.pyplot as plt
import serial
from matplotlib.animation import FuncAnimation


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("port", help="serial port carrying I/Q CSV, e.g. /dev/ttyACM0")
    parser.add_argument("--run", metavar="COUNT|FOREVER", help="send a RUN command when connecting")
    parser.add_argument("--window", type=int, default=500, help="visible samples (default: 500)")
    args = parser.parse_args()
    if args.window < 2:
        parser.error("--window must be at least 2")
    if args.run is not None and args.run.upper() != "FOREVER":
        if not args.run.isascii() or not args.run.isdecimal() or not 1 <= int(args.run) <= 4294967295:
            parser.error("--run must be a positive count or FOREVER")

    samples = deque(maxlen=args.window)
    values = [deque(maxlen=args.window) for _ in range(5)]
    pending = bytearray()
    count = 0

    fig, axes = plt.subplots(3, 1, sharex=True)
    lines = [axes[0].plot([], [], label="RF")[0]]
    for ax, labels in zip(axes[1:], (("I source", "I demod"), ("Q source", "Q demod"))):
        lines.extend(ax.plot([], [], label=label)[0] for label in labels)
    # CSV order: rf, i_source, q_source, i_demod, q_demod.
    line_order = (lines[0], lines[1], lines[3], lines[2], lines[4])
    for ax, title in zip(axes, ("RF", "In-phase", "Quadrature")):
        ax.set(ylabel="Amplitude", title=title)
        ax.margins(y=0.1)
        ax.legend(loc="upper right")
    axes[-1].set_xlabel("Received sample")
    fig.tight_layout()

    iq_fig, iq_ax = plt.subplots()
    iq_point, = iq_ax.plot([], [], "o", markersize=10)
    iq_ax.axhline(0, color="0.7", linewidth=1)
    iq_ax.axvline(0, color="0.7", linewidth=1)
    iq_ax.set(xlabel="I demod", ylabel="Q demod", title="Recovered I/Q")
    iq_ax.set_aspect("equal", adjustable="box")
    iq_ax.grid(True)
    iq_fig.tight_layout()

    with serial.Serial(args.port, 115200, timeout=0) as port:
        if args.run is not None:
            port.write(f"RUN {args.run.upper()}\n".encode("ascii"))

        def update(_):
            nonlocal count
            pending.extend(port.read(min(port.in_waiting, 16384)))
            while b"\n" in pending:
                row, _, remainder = pending.partition(b"\n")
                pending[:] = remainder
                try:
                    fields = row.decode().strip().split(",")
                    if len(fields) != 6:
                        continue
                    int(fields[0])
                    parsed = [float(field) for field in fields[1:]]
                except (ValueError, UnicodeError):
                    continue
                samples.append(count)
                for series, value in zip(values, parsed):
                    series.append(value)
                count += 1
            if len(pending) > 1024:
                pending.clear()
            if samples:
                for line, series in zip(line_order, values):
                    line.set_data(samples, series)
                axes[-1].set_xlim(max(0, count - args.window), max(args.window, count))
                for ax in axes:
                    ax.relim()
                    ax.autoscale_view(scalex=False, scaley=True)
                iq_point.set_data([values[3][-1]], [values[4][-1]])
                radius = 1.1 * max(0.1, *(abs(value) for series in values[3:]
                                           for value in series))
                iq_ax.set(xlim=(-radius, radius), ylim=(-radius, radius))
                iq_fig.canvas.draw_idle()

        animation = FuncAnimation(fig, update, interval=50, cache_frame_data=False)
        plt.show()
        animation.pause()


if __name__ == "__main__":
    main()
