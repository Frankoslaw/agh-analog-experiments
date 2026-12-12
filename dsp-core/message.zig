pub const Message = extern struct {
    kind: u16,
    payload: ?*const anyopaque,
    payload_size: usize,
};

pub const SendFn = *const fn (?*anyopaque, *const Message) callconv(.c) bool;

pub const Transport = extern struct {
    context: ?*anyopaque,
    send: ?SendFn,
};

// The transport owns encoding, framing, and the physical connection.
// The payload only has to remain valid until this synchronous call returns.
pub export fn ad_send_message(transport: *const Transport, message: *const Message) bool {
    const send = transport.send orelse return false;
    if (message.payload == null and message.payload_size != 0) return false;
    return send(transport.context, message);
}

test "message dispatch passes the same typed payload to a transport" {
    const std = @import("std");
    const Capture = struct {
        var seen_kind: u16 = 0;
        var seen_size: usize = 0;
        fn send(_: ?*anyopaque, message: *const Message) callconv(.c) bool {
            seen_kind = message.kind;
            seen_size = message.payload_size;
            return true;
        }
    };
    const payload: u32 = 42;
    const transport = Transport{ .context = null, .send = Capture.send };
    const message = Message{ .kind = 7, .payload = &payload, .payload_size = @sizeOf(u32) };
    try std.testing.expect(ad_send_message(&transport, &message));
    try std.testing.expectEqual(@as(u16, 7), Capture.seen_kind);
    try std.testing.expectEqual(@as(usize, 4), Capture.seen_size);
    const disconnected = Transport{ .context = null, .send = null };
    try std.testing.expect(!ad_send_message(&disconnected, &message));
}
