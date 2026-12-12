pub const Filter = extern struct {
    coefficients: [*]const f32,
    history: [*]f32,
    tap_count: usize,
    next_slot: usize,
};

pub export fn ad_fir_init(filter: *Filter, coefficients: [*]const f32, history: [*]f32, tap_count: usize) void {
    filter.* = .{
        .coefficients = coefficients,
        .history = history,
        .tap_count = tap_count,
        .next_slot = 0,
    };
    @memset(history[0..tap_count], 0);
}

pub export fn ad_fir_process(filter: *Filter, input: f32) f32 {
    if (filter.tap_count == 0) return 0;
    filter.history[filter.next_slot] = input;

    var sum: f32 = 0;
    var slot = filter.next_slot;
    for (0..filter.tap_count) |tap| {
        sum += filter.coefficients[tap] * filter.history[slot];
        slot = if (slot == 0) filter.tap_count - 1 else slot - 1;
    }
    filter.next_slot = if (filter.next_slot + 1 == filter.tap_count) 0 else filter.next_slot + 1;
    return sum;
}

test "streaming FIR keeps history across blocks" {
    const std = @import("std");
    const weights = [_]f32{ 0.25, 0.5, 0.25 };
    var history: [3]f32 = undefined;
    var filter: Filter = undefined;
    ad_fir_init(&filter, &weights, &history, 3);
    try std.testing.expectEqual(@as(f32, 0.25), ad_fir_process(&filter, 1));
    try std.testing.expectEqual(@as(f32, 1.0), ad_fir_process(&filter, 2));
    try std.testing.expectEqual(@as(f32, 2.0), ad_fir_process(&filter, 3));
    try std.testing.expectEqual(@as(f32, 3.0), ad_fir_process(&filter, 4));
}
