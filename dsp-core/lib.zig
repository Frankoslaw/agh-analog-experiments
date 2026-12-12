pub const fir = @import("fir.zig");
pub const message = @import("message.zig");
pub const demod = @import("demod.zig");

comptime {
    _ = fir.ad_fir_init;
    _ = fir.ad_fir_process;
    _ = message.ad_send_message;
    _ = demod.ad_demod_init;
    _ = demod.ad_handle_command;
    _ = demod.ad_is_running;
    _ = demod.ad_run_next;
}

test {
    _ = fir;
    _ = message;
    _ = demod;
}
