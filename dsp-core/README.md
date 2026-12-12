# DSP core

`fir.zig` implements a streaming FIR filter with caller-owned storage.
`message.zig` dispatches typed payloads to a caller-supplied transport.
`demod.zig` generates the demonstration signal, performs I/Q mixing and
filtering, and handles commands. The transport owns both command decoding and
response/sample encoding, so USB, RTT, CSV, and packed binary adapters can
share the same command and message API. The core has no board SDK dependency.

`ad_handle_command` accepts tap changes (1–64 coefficients), demodulation
gains and stage flags, finite or continuous runs, stop, status, and reset.
It emits an `ad_response_t` for each command. `ad_run_next` emits one
`ad_iq_sample_t` while a run is active and a completion response when a finite
run ends. A transport consumes each payload synchronously before returning.

`dsp_core.h` exposes the C ABI. Run host tests with `zig test dsp-core/lib.zig`
(Zig 0.17.1). The `pico-iq-demod` CMake build cross-compiles the library for
Pico ARM boards.
