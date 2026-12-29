// SPDX-FileCopyrightText: 2026 Star Studio contributors
// SPDX-License-Identifier: AGPL-3.0-or-later

const std = @import("std");
const adw = @import("adw");
const state = @import("state.zig");

pub const MessageKind = enum {
    state_update,
    catalog_results,
    toast,
};

pub const MessageCallback = *const fn (
    ctx: ?*anyopaque,
    kind: MessageKind,
    payload: std.json.Value,
) void;

pub const DaemonClient = struct {
    allocator: std.mem.Allocator,
    subprocess: ?*adw.GSubprocess = null,
    stdin_stream: ?*adw.GOutputStream = null,
    stdout_reader: ?*adw.GDataInputStream = null,
    next_id: i64 = 1,
    pending_catalog_id: i64 = -1,
    callback: ?MessageCallback = null,
    callback_ctx: ?*anyopaque = null,

    pub fn init(allocator: std.mem.Allocator) DaemonClient {
        return .{ .allocator = allocator };
    }

    pub fn start(
        self: *DaemonClient,
        daemon_path: [:0]const u8,
        data_dir: ?[:0]const u8,
        indi_bin_dir: ?[:0]const u8,
        callback: MessageCallback,
        ctx: ?*anyopaque,
    ) bool {
        self.callback = callback;
        self.callback_ctx = ctx;

        var argv_buf = [_]?[*:0]const u8{ null, null, null, null, null, null, null, null };
        var argc: usize = 0;
        argv_buf[argc] = daemon_path.ptr;
        argc += 1;
        if (data_dir) |d| {
            argv_buf[argc] = "--data-dir";
            argc += 1;
            argv_buf[argc] = d.ptr;
            argc += 1;
        }
        if (indi_bin_dir) |b| {
            argv_buf[argc] = "--indi-bin-dir";
            argc += 1;
            argv_buf[argc] = b.ptr;
            argc += 1;
        }
        argv_buf[argc] = null;

        var gerr: [*c]adw.GError = null;
        const flags: adw.GSubprocessFlags = adw.G_SUBPROCESS_FLAGS_STDIN_PIPE | adw.G_SUBPROCESS_FLAGS_STDOUT_PIPE;
        const proc = adw.g_subprocess_newv(@ptrCast(&argv_buf[0]), flags, &gerr);
        if (proc == null) {
            if (gerr != null) adw.g_error_free(gerr);
            return false;
        }

        self.subprocess = proc;
        self.stdin_stream = adw.g_subprocess_get_stdin_pipe(proc);
        const raw_stdout = adw.g_subprocess_get_stdout_pipe(proc);
        self.stdout_reader = adw.g_data_input_stream_new(raw_stdout);
        self.scheduleReadLine();
        return true;
    }

    pub fn stop(self: *DaemonClient) void {
        if (self.subprocess != null) {
            _ = self.sendRawRequest("daemon.shutdown", "{}");
        }
        if (self.stdout_reader) |r| {
            adw.g_object_unref(r);
            self.stdout_reader = null;
        }
        if (self.subprocess) |p| {
            adw.g_subprocess_force_exit(p);
            adw.g_object_unref(p);
            self.subprocess = null;
        }
        self.stdin_stream = null;
    }

    pub fn sendRawRequest(self: *DaemonClient, method: []const u8, params_json: []const u8) i64 {
        const out = self.stdin_stream orelse return -1;
        const id = self.next_id;
        self.next_id += 1;

        const line = std.fmt.allocPrint(
            self.allocator,
            "{{\"jsonrpc\":\"2.0\",\"id\":{d},\"method\":\"{s}\",\"params\":{s}}}\n",
            .{ id, method, params_json },
        ) catch return -1;
        defer self.allocator.free(line);

        var bytes_written: usize = 0;
        var gerr: [*c]adw.GError = null;
        const ok = adw.g_output_stream_write_all(out, line.ptr, line.len, &bytes_written, null, &gerr);
        if (ok == 0) {
            if (gerr != null) adw.g_error_free(gerr);
            return -1;
        }
        _ = adw.g_output_stream_flush(out, null, null);
        return id;
    }

    pub fn sendCatalogSearch(self: *DaemonClient, query: []const u8) void {
        var escaped = std.ArrayList(u8).empty;
        defer escaped.deinit(self.allocator);
        escaped.appendSlice(self.allocator, "{\"query\":\"") catch return;
        for (query) |ch| {
            switch (ch) {
                '"' => escaped.appendSlice(self.allocator, "\\\"") catch return,
                '\\' => escaped.appendSlice(self.allocator, "\\\\") catch return,
                '\n', '\r', '\t' => {},
                else => escaped.append(self.allocator, ch) catch return,
            }
        }
        escaped.appendSlice(self.allocator, "\",\"limit\":30}") catch return;
        self.pending_catalog_id = self.sendRawRequest("catalog.search", escaped.items);
    }

    fn scheduleReadLine(self: *DaemonClient) void {
        const reader = self.stdout_reader orelse return;
        adw.g_data_input_stream_read_line_async(
            reader,
            adw.G_PRIORITY_DEFAULT,
            null,
            onLineRead,
            self,
        );
    }

    fn onLineRead(source: ?*adw.GObject, result: ?*adw.GAsyncResult, user_data: adw.gpointer) callconv(.c) void {
        const self: *DaemonClient = @ptrCast(@alignCast(user_data orelse return));
        const reader: *adw.GDataInputStream = @ptrCast(@alignCast(source orelse return));

        var length: usize = 0;
        var gerr: [*c]adw.GError = null;
        const raw_line = adw.g_data_input_stream_read_line_finish_utf8(reader, result, &length, &gerr);
        if (gerr != null) {
            adw.g_error_free(gerr);
            return;
        }
        if (raw_line == null) return;
        defer adw.g_free(raw_line);

        const slice = raw_line[0..length];
        self.handleLine(slice);
        self.scheduleReadLine();
    }

    fn handleLine(self: *DaemonClient, line: []const u8) void {
        if (line.len == 0) return;
        const cb = self.callback orelse return;

        var parsed = std.json.parseFromSlice(state.RpcEnvelope, self.allocator, line, .{
            .ignore_unknown_fields = true,
        }) catch return;
        defer parsed.deinit();

        const env = parsed.value;
        if (env.method) |method| {
            if (std.mem.eql(u8, method, "event.stateChanged")) {
                if (env.params) |p| cb(self.callback_ctx, .state_update, p);
            } else if (std.mem.eql(u8, method, "event.toast")) {
                if (env.params) |p| cb(self.callback_ctx, .toast, p);
            }
            return;
        }

        if (env.result) |res| {
            if (env.id != null and env.id.? == self.pending_catalog_id) {
                cb(self.callback_ctx, .catalog_results, res);
            } else if (res == .object and res.object.get("schema") != null) {
                cb(self.callback_ctx, .state_update, res);
            }
        }
    }
};
