const fir = @import("fir.zig");
const messaging = @import("message.zig");

const buffer_size = 4000;
const default_tap_count = 41;
pub const max_taps = 64;
const two_pi: f32 = 6.2831853071795864769;

// scipy.signal.firwin(41, 30000, window="hamming", fs=500000)
const lowpass_taps = [default_tap_count]f32{
    0.001207242819,   0.001102427256,   0.0008706909586,
    0.000304471344,   -0.0008279296758, -0.002670239682,
    -0.005160141102,  -0.007940851493,  -0.01033492478,
    -0.01140065723,   -0.01007258078,   -0.00536620009,
    0.003391431624,   0.01635467091,    0.03302528217,
    0.05222949656,    0.0722230323,     0.09091459479,
    0.1061725387,     0.116159983,      0.1196353247,
    0.116159983,      0.1061725387,     0.09091459479,
    0.0722230323,     0.05222949656,    0.03302528217,
    0.01635467091,    0.003391431624,   -0.00536620009,
    -0.01007258078,   -0.01140065723,   -0.01033492478,
    -0.007940851493,  -0.005160141102,  -0.002670239682,
    -0.0008279296758, 0.000304471344,   0.0008706909586,
    0.001102427256,   0.001207242819,
};

const carrier_cos = [4]f32{ 1, 0, -1, 0 };
const carrier_sin = [4]f32{ 0, 1, 0, -1 };

pub const message_iq_sample: u16 = 1;
pub const message_response: u16 = 2;

pub const command_set_taps: u16 = 1;
pub const command_set_demod: u16 = 2;
pub const command_run_count: u16 = 3;
pub const command_run_forever: u16 = 4;
pub const command_stop: u16 = 5;
pub const command_status: u16 = 6;
pub const command_reset: u16 = 7;

pub const status_ok: u16 = 0;
pub const status_bad_command: u16 = 1;
pub const status_bad_payload: u16 = 2;
pub const status_complete: u16 = 3;

pub const stage_mix_i: u32 = 1;
pub const stage_mix_q: u32 = 2;
pub const stage_filter_i: u32 = 4;
pub const stage_filter_q: u32 = 8;
pub const all_stages: u32 = 15;

pub const DemodConfig = extern struct {
    i_gain: f32,
    q_gain: f32,
    stages: u32,
};

pub const Command = extern struct {
    kind: u16,
    count: u32,
    payload: ?*const anyopaque,
    payload_size: usize,
};

pub const Response = extern struct {
    command_kind: u16,
    status: u16,
    run_mode: u32, // 0 stopped, 1 finite, 2 continuous
    remaining: u32,
    tap_count: u32,
    stages: u32,
    i_gain: f32,
    q_gain: f32,
};

pub const IqSample = extern struct {
    index: u32,
    rf: f32,
    i_source: f32,
    q_source: f32,
    i_demod: f32,
    q_demod: f32,
};

var i_buffer: [buffer_size]f32 = undefined;
var q_buffer: [buffer_size]f32 = undefined;
var rf_buffer: [buffer_size]f32 = undefined;
var taps: [max_taps]f32 = undefined;
var active_taps: usize = default_tap_count;
var i_history: [max_taps]f32 = undefined;
var q_history: [max_taps]f32 = undefined;
var i_filter: fir.Filter = undefined;
var q_filter: fir.Filter = undefined;
var sample_index: u32 = 0;
var config = DemodConfig{ .i_gain = 2, .q_gain = -2, .stages = all_stages };
var run_mode: u32 = 0;
var remaining: u32 = 0;

pub export fn ad_demod_init() void {
    for (0..buffer_size) |i| {
        const low_phase: f32 = @floatFromInt(i % 250);
        const high_phase: f32 = @floatFromInt(i % 50);
        i_buffer[i] = 0.5 * @sin(two_pi * low_phase / 250.0);
        q_buffer[i] = 0.3 * @cos(two_pi * high_phase / 50.0);
        rf_buffer[i] = i_buffer[i] * carrier_cos[i % 4] - q_buffer[i] * carrier_sin[i % 4];
    }
    @memcpy(taps[0..default_tap_count], &lowpass_taps);
    active_taps = default_tap_count;
    reset_filters();
    sample_index = 0;
    config = .{ .i_gain = 2, .q_gain = -2, .stages = all_stages };
    run_mode = 0;
    remaining = 0;
}

fn reset_filters() void {
    fir.ad_fir_init(&i_filter, &taps, &i_history, active_taps);
    fir.ad_fir_init(&q_filter, &taps, &q_history, active_taps);
}

fn send_response(transport: *const messaging.Transport, kind: u16, status: u16) bool {
    const response = Response{
        .command_kind = kind,
        .status = status,
        .run_mode = run_mode,
        .remaining = remaining,
        .tap_count = @intCast(active_taps),
        .stages = config.stages,
        .i_gain = config.i_gain,
        .q_gain = config.q_gain,
    };
    const message = messaging.Message{ .kind = message_response, .payload = &response, .payload_size = @sizeOf(Response) };
    return messaging.ad_send_message(transport, &message);
}

pub export fn ad_handle_command(command: *const Command, transport: *const messaging.Transport) bool {
    var status: u16 = status_ok;
    switch (command.kind) {
        command_set_taps => {
            if (command.count == 0 or command.count > max_taps or
                command.payload == null or command.payload_size != @as(usize, command.count) * @sizeOf(f32))
            {
                status = status_bad_payload;
            } else {
                const new_taps: [*]const f32 = @ptrCast(@alignCast(command.payload.?));
                for (new_taps[0..command.count]) |tap| {
                    if (!@import("std").math.isFinite(tap)) status = status_bad_payload;
                }
                if (status == status_ok) {
                    active_taps = command.count;
                    @memcpy(taps[0..active_taps], new_taps[0..active_taps]);
                    reset_filters();
                }
            }
        },
        command_set_demod => {
            if (command.payload == null or command.payload_size != @sizeOf(DemodConfig)) {
                status = status_bad_payload;
            } else {
                const next: *const DemodConfig = @ptrCast(@alignCast(command.payload.?));
                if (!@import("std").math.isFinite(next.i_gain) or !@import("std").math.isFinite(next.q_gain) or
                    next.stages & ~all_stages != 0)
                {
                    status = status_bad_payload;
                } else {
                    config = next.*;
                    reset_filters();
                }
            }
        },
        command_run_count => {
            if (command.count == 0 or command.payload_size != 0) {
                status = status_bad_payload;
            } else {
                run_mode = 1;
                remaining = command.count;
            }
        },
        command_run_forever => {
            if (command.count != 0 or command.payload_size != 0) {
                status = status_bad_payload;
            } else {
                run_mode = 2;
                remaining = 0;
            }
        },
        command_stop => {
            if (command.count != 0 or command.payload_size != 0) {
                status = status_bad_payload;
            } else {
                run_mode = 0;
                remaining = 0;
            }
        },
        command_status => {
            if (command.count != 0 or command.payload_size != 0) status = status_bad_payload;
        },
        command_reset => {
            if (command.count != 0 or command.payload_size != 0) {
                status = status_bad_payload;
            } else ad_demod_init();
        },
        else => status = status_bad_command,
    }
    return send_response(transport, command.kind, status);
}

pub export fn ad_is_running() bool {
    return run_mode != 0;
}

pub export fn ad_run_next(transport: *const messaging.Transport) bool {
    if (run_mode == 0) return false;
    const index = sample_index;
    const slot: usize = @intCast(index);
    const rf = rf_buffer[slot];
    const i_mixed = if (config.stages & stage_mix_i != 0) config.i_gain * rf * carrier_cos[slot % 4] else rf;
    const q_mixed = if (config.stages & stage_mix_q != 0) config.q_gain * rf * carrier_sin[slot % 4] else rf;
    const sample = IqSample{
        .index = index,
        .rf = rf,
        .i_source = i_buffer[slot],
        .q_source = q_buffer[slot],
        .i_demod = if (config.stages & stage_filter_i != 0) fir.ad_fir_process(&i_filter, i_mixed) else i_mixed,
        .q_demod = if (config.stages & stage_filter_q != 0) fir.ad_fir_process(&q_filter, q_mixed) else q_mixed,
    };
    const message = messaging.Message{
        .kind = message_iq_sample,
        .payload = &sample,
        .payload_size = @sizeOf(IqSample),
    };
    sample_index = if (index + 1 == buffer_size) 0 else index + 1;
    const sent = messaging.ad_send_message(transport, &message);
    if (run_mode == 1) {
        remaining -= 1;
        if (remaining == 0) {
            run_mode = 0;
            _ = send_response(transport, command_run_count, status_complete);
        }
    }
    return sent;
}

test "finite run, reconfiguration, continuous run, and stop" {
    const std = @import("std");
    const Capture = struct {
        var sample: IqSample = undefined;
        var response: Response = undefined;
        var sample_count: usize = 0;
        fn send(_: ?*anyopaque, message: *const messaging.Message) callconv(.c) bool {
            if (message.kind == message_iq_sample and message.payload_size == @sizeOf(IqSample)) {
                sample = @as(*const IqSample, @ptrCast(@alignCast(message.payload.?))).*;
                sample_count += 1;
            } else if (message.kind == message_response and message.payload_size == @sizeOf(Response)) {
                response = @as(*const Response, @ptrCast(@alignCast(message.payload.?))).*;
            } else return false;
            return true;
        }
    };
    const transport = messaging.Transport{ .context = null, .send = Capture.send };
    ad_demod_init();
    Capture.sample_count = 0;
    const new_taps = [_]f32{1};
    const set_taps = Command{ .kind = command_set_taps, .count = 1, .payload = &new_taps, .payload_size = @sizeOf(@TypeOf(new_taps)) };
    try std.testing.expect(ad_handle_command(&set_taps, &transport));
    try std.testing.expectEqual(status_ok, Capture.response.status);
    try std.testing.expectEqual(@as(u32, 1), Capture.response.tap_count);

    const stages = DemodConfig{ .i_gain = 1, .q_gain = -1, .stages = stage_mix_i | stage_mix_q };
    const set_demod = Command{ .kind = command_set_demod, .count = 0, .payload = &stages, .payload_size = @sizeOf(DemodConfig) };
    try std.testing.expect(ad_handle_command(&set_demod, &transport));
    try std.testing.expectEqual(stages.stages, Capture.response.stages);

    const run_two = Command{ .kind = command_run_count, .count = 2, .payload = null, .payload_size = 0 };
    try std.testing.expect(ad_handle_command(&run_two, &transport));
    try std.testing.expect(ad_is_running());
    try std.testing.expect(ad_run_next(&transport));
    try std.testing.expectEqual(@as(u32, 0), Capture.sample.index);
    try std.testing.expectApproxEqAbs(@as(f32, 0.3), Capture.sample.q_source, 0.000001);
    try std.testing.expect(ad_run_next(&transport));
    try std.testing.expectEqual(@as(u32, 1), Capture.sample.index);
    try std.testing.expectEqual(@as(usize, 2), Capture.sample_count);
    try std.testing.expect(!ad_is_running());
    try std.testing.expectEqual(status_complete, Capture.response.status);

    const forever = Command{ .kind = command_run_forever, .count = 0, .payload = null, .payload_size = 0 };
    try std.testing.expect(ad_handle_command(&forever, &transport));
    try std.testing.expect(ad_is_running());
    try std.testing.expect(ad_run_next(&transport));
    const stop = Command{ .kind = command_stop, .count = 0, .payload = null, .payload_size = 0 };
    try std.testing.expect(ad_handle_command(&stop, &transport));
    try std.testing.expect(!ad_is_running());

    const bad_taps = Command{ .kind = command_set_taps, .count = 0, .payload = null, .payload_size = 0 };
    try std.testing.expect(ad_handle_command(&bad_taps, &transport));
    try std.testing.expectEqual(status_bad_payload, Capture.response.status);
}
