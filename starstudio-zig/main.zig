const std = @import("std");

const schema = "starstudio.process-boundary-state.v1";

pub fn main() void {
    std.debug.print(
        \\starstudio_zig_skeleton=ready
        \\state_contract={s}
        \\render_surface=not-started
        \\
    , .{schema});
}

test "skeleton names the process boundary contract" {
    try std.testing.expectEqualStrings("starstudio.process-boundary-state.v1", schema);
}
