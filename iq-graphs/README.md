# I/Q graphs

These scripts plot an I/Q CSV stream from any target using the columns
`index,rf,i_source,q_source,i_demod,q_demod`. They read from a serial port;
the producer can use USB, RTT through a serial bridge, or another serial
transport.

```sh
uv run --with pyserial iq-graphs/graph.py /dev/ttyACM0
uv run --with pyserial iq-graphs/graph-vector.py /dev/ttyACM0
```

For a target using the command protocol, add `--run FOREVER` to send the run
request when the graph opens the port.
