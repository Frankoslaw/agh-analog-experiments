"""Live vector plots calculated from an I/Q demodulator CSV stream."""

import argparse
import math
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

    fig, axes = plt.subplots(4, 1, sharex=True)
    lines = [axes[0].plot([], [], label="RF")[0]]
    lines.extend(axes[1].plot([], [], label=label)[0] for label in ("Magnitude", "RMS"))
    lines.append(axes[2].plot([], [], label="Phase")[0])
    lines.append(axes[3].plot([], [], label="Level")[0])
    # CSV order: rf, magnitude, phase_deg, rms, level_dbfs.
    line_order = (lines[0], lines[1], lines[3], lines[2], lines[4])
    for ax, title, limits in zip(axes, ("RF", "Amplitude", "Phase (deg)", "Level (dBFS)"),
                                 ((-1, 1), (0, 1), (-180, 180), (-120, 10))):
        ax.set(title=title, ylim=limits)
        ax.legend(loc="upper right")
    axes[-1].set_xlabel("Received sample")
    fig.tight_layout()

    vector_fig, vector_ax = plt.subplots(subplot_kw={"projection": "polar"})
    vector_point, = vector_ax.plot([], [], "o", markersize=10)
    vector_ax.set(title="Recovered phase and magnitude", rlim=(0, 0.6))
    vector_ax.grid(True)
    vector_fig.tight_layout()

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
                    rf, _, _, i_demod, q_demod = (float(field) for field in fields[1:])
                except (ValueError, UnicodeError):
                    continue
                magnitude = math.hypot(i_demod, q_demod)
                phase = math.atan2(q_demod, i_demod) if magnitude > 1e-6 else math.nan
                rms = magnitude / math.sqrt(2)
                level_dbfs = 20 * math.log10(max(magnitude, 1e-6))
                parsed = (rf, magnitude, math.degrees(phase), rms, level_dbfs)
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
                if math.isfinite(phase := values[2][-1]):
                    vector_point.set_data([math.radians(phase)], [values[1][-1]])
                else:
                    vector_point.set_data([], [])
                vector_ax.set_rmax(max(0.6, 1.1 * max(values[1])))
                vector_fig.canvas.draw_idle()

        animation = FuncAnimation(fig, update, interval=50, cache_frame_data=False)
        plt.show()
        animation.pause()


if __name__ == "__main__":
    main()
