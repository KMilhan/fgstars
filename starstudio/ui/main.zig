// SPDX-FileCopyrightText: 2026 Star Studio contributors
// SPDX-License-Identifier: AGPL-3.0-or-later

const std = @import("std");
const adw = @import("adw");
const ipc = @import("ipc.zig");
const state = @import("state.zig");

extern fn starstudio_register_resource() void;
extern fn starstudio_unregister_resource() void;

const CliOptions = struct {
    daemon_path: ?[:0]const u8 = null,
    data_dir: ?[:0]const u8 = null,
    indi_bin_dir: ?[:0]const u8 = null,
    self_check: bool = false,
    screenshot_dir: ?[:0]const u8 = null,

    fn deinit(self: *CliOptions, allocator: std.mem.Allocator) void {
        if (self.daemon_path) |p| allocator.free(p);
        if (self.data_dir) |p| allocator.free(p);
        if (self.indi_bin_dir) |p| allocator.free(p);
        if (self.screenshot_dir) |p| allocator.free(p);
    }
};

const GeometryAudit = struct {
    window_width: i32 = 0,
    window_height: i32 = 0,
    canvas_width: i32 = 0,
    canvas_height: i32 = 0,
    clipped_widgets: usize = 0,
    checked_widgets: usize = 0,
};

const AppContext = struct {
    allocator: std.mem.Allocator,
    cli: CliOptions,
    client: ipc.DaemonClient,
    adw_app: ?*adw.AdwApplication = null,

    window: ?*adw.AdwApplicationWindow = null,
    toast_overlay: ?*adw.AdwToastOverlay = null,
    split_view: ?*adw.AdwOverlaySplitView = null,
    window_title: ?*adw.AdwWindowTitle = null,
    sidebar_toggle: ?*adw.GtkToggleButton = null,
    find_target_btn: ?*adw.GtkButton = null,
    capture_btn: ?*adw.GtkButton = null,
    capture_btn_content: ?*adw.AdwButtonContent = null,
    status_banner: ?*adw.AdwBanner = null,
    canvas_overlay: ?*adw.GtkOverlay = null,
    canvas_stack: ?*adw.GtkStack = null,
    empty_connect_btn: ?*adw.GtkButton = null,
    preview_picture: ?*adw.GtkPicture = null,
    frame_hud_box: ?*adw.GtkBox = null,
    frame_hud_label: ?*adw.GtkLabel = null,
    frame_triage_badge: ?*adw.GtkLabel = null,
    wait_pill_box: ?*adw.GtkBox = null,
    wait_pill_label: ?*adw.GtkLabel = null,

    prev_btn: ?*adw.GtkButton = null,
    next_btn: ?*adw.GtkButton = null,
    frame_counter_label: ?*adw.GtkLabel = null,
    unseen_badge_label: ?*adw.GtkLabel = null,
    mark_good_btn: ?*adw.GtkToggleButton = null,
    mark_bad_btn: ?*adw.GtkToggleButton = null,
    follow_switch: ?*adw.GtkSwitch = null,

    connect_all_btn: ?*adw.GtkButton = null,
    target_row: ?*adw.AdwActionRow = null,
    slew_target_btn: ?*adw.GtkButton = null,
    exposure_spin: ?*adw.AdwSpinRow = null,
    gain_spin: ?*adw.AdwSpinRow = null,
    capture_status_row: ?*adw.AdwActionRow = null,

    camera_row: ?*adw.AdwExpanderRow = null,
    camera_switch: ?*adw.GtkSwitch = null,
    camera_cooler_row: ?*adw.AdwSwitchRow = null,
    camera_temp_row: ?*adw.AdwSpinRow = null,
    camera_diag_row: ?*adw.AdwActionRow = null,

    mount_row: ?*adw.AdwExpanderRow = null,
    mount_switch: ?*adw.GtkSwitch = null,
    mount_park_row: ?*adw.AdwSwitchRow = null,
    mount_diag_row: ?*adw.AdwActionRow = null,

    focuser_row: ?*adw.AdwExpanderRow = null,
    focuser_switch: ?*adw.GtkSwitch = null,
    focuser_pos_row: ?*adw.AdwSpinRow = null,

    wheel_row: ?*adw.AdwExpanderRow = null,
    wheel_switch: ?*adw.GtkSwitch = null,
    wheel_diag_row: ?*adw.AdwActionRow = null,

    site_row: ?*adw.AdwExpanderRow = null,
    site_switch: ?*adw.GtkSwitch = null,
    site_diag_row: ?*adw.AdwActionRow = null,

    target_dialog: ?*adw.AdwDialog = null,
    target_search_entry: ?*adw.GtkSearchEntry = null,
    target_results_list: ?*adw.GtkListBox = null,
    catalog_parsed: ?std.json.Parsed(state.CatalogSearchResult) = null,

    latest_state: ?std.json.Parsed(state.SessionState) = null,
    displayed_preview_path: []u8 = &.{},
    syncing_ui: bool = false,
    glib_warning_count: usize = 0,
    automation_stage: u8 = 0,
    automation_ticks: usize = 0,
    self_check_exit_code: c_int = 0,

    fn deinit(self: *AppContext) void {
        self.client.stop();
        if (self.target_dialog) |d| {
            adw.g_object_unref(d);
            self.target_dialog = null;
        }
        if (self.latest_state) |*s| s.deinit();
        if (self.catalog_parsed) |*c| c.deinit();
        if (self.displayed_preview_path.len > 0) self.allocator.free(self.displayed_preview_path);
    }
};

var g_ctx: ?*AppContext = null;

fn toZ(allocator: std.mem.Allocator, text: []const u8) ![:0]u8 {
    return allocator.dupeSentinel(u8, text, 0);
}

inline fn asWidget(ptr: anytype) *adw.GtkWidget {
    return @ptrCast(@alignCast(ptr));
}

fn builderObj(comptime T: type, builder: *adw.GtkBuilder, id: [*:0]const u8) *T {
    const obj = adw.gtk_builder_get_object(builder, id) orelse @panic("missing GtkBuilder object");
    return @ptrCast(@alignCast(obj));
}

fn connectSignal(instance: anytype, signal: [*:0]const u8, cb: anytype, data: ?*anyopaque) void {
    _ = adw.g_signal_connect_data(
        @ptrCast(instance),
        signal,
        @ptrCast(cb),
        data,
        null,
        0,
    );
}

fn glibStructuredLogTrap(
    log_level: adw.GLogLevelFlags,
    fields: [*c]const adw.GLogField,
    n_fields: adw.gsize,
    user_data: adw.gpointer,
) callconv(.c) adw.GLogWriterOutput {
    const is_problem = (log_level & (adw.G_LOG_LEVEL_CRITICAL | adw.G_LOG_LEVEL_WARNING | adw.G_LOG_LEVEL_ERROR)) != 0;
    if (is_problem) {
        if (user_data) |ptr| {
            const ctx: *AppContext = @ptrCast(@alignCast(ptr));
            ctx.glib_warning_count += 1;
        }
    }
    return adw.g_log_writer_default(log_level, fields, n_fields, null);
}

fn glibLogTrap(
    domain: [*c]const adw.gchar,
    level: adw.GLogLevelFlags,
    message: [*c]const adw.gchar,
    user_data: adw.gpointer,
) callconv(.c) void {
    const is_problem = (level & (adw.G_LOG_LEVEL_CRITICAL | adw.G_LOG_LEVEL_WARNING | adw.G_LOG_LEVEL_ERROR)) != 0;
    if (is_problem) {
        if (user_data) |ptr| {
            const ctx: *AppContext = @ptrCast(@alignCast(ptr));
            ctx.glib_warning_count += 1;
        }
    }
    adw.g_log_default_handler(domain, level, message, null);
}

fn onDaemonMessage(raw_ctx: ?*anyopaque, kind: ipc.MessageKind, payload: std.json.Value) void {
    const ctx: *AppContext = @ptrCast(@alignCast(raw_ctx orelse return));
    switch (kind) {
        .state_update => {
            const parsed = state.parseSessionState(ctx.allocator, payload) catch return;
            if (ctx.latest_state) |*old| old.deinit();
            ctx.latest_state = parsed;
            applyStateToUi(ctx);
        },
        .catalog_results => {
            const parsed = state.parseCatalogSearchResult(ctx.allocator, payload) catch return;
            if (ctx.catalog_parsed) |*old| old.deinit();
            ctx.catalog_parsed = parsed;
            populateCatalogList(ctx);
        },
        .toast => {
            var parsed = state.parseToastEvent(ctx.allocator, payload) catch return;
            defer parsed.deinit();
            showToast(ctx, parsed.value.message);
        },
    }
}

fn showToast(ctx: *AppContext, message: []const u8) void {
    const overlay = ctx.toast_overlay orelse return;
    if (message.len == 0) return;
    const z = toZ(ctx.allocator, message) catch return;
    defer ctx.allocator.free(z);
    const toast = adw.adw_toast_new(z.ptr);
    adw.adw_toast_set_timeout(toast, 3);
    adw.adw_toast_overlay_add_toast(overlay, toast);
}

fn setActionRowSubtitle(allocator: std.mem.Allocator, row: ?*adw.AdwActionRow, text: []const u8) void {
    const r = row orelse return;
    const z = toZ(allocator, text) catch return;
    defer allocator.free(z);
    adw.adw_action_row_set_subtitle(r, z.ptr);
}

fn setExpanderSubtitle(allocator: std.mem.Allocator, row: ?*adw.AdwExpanderRow, text: []const u8) void {
    const r = row orelse return;
    const z = toZ(allocator, text) catch return;
    defer allocator.free(z);
    adw.adw_expander_row_set_subtitle(r, z.ptr);
}

fn syncDeviceWidget(
    ctx: *AppContext,
    dev_opt: ?state.DeviceState,
    expander: ?*adw.AdwExpanderRow,
    sw: ?*adw.GtkSwitch,
    diag_row: ?*adw.AdwActionRow,
) void {
    const dev = dev_opt orelse return;
    setExpanderSubtitle(ctx.allocator, expander, dev.statusSummary);
    if (sw) |s| {
        const is_on = std.mem.eql(u8, dev.connectionState, "connected") or
            std.mem.eql(u8, dev.connectionState, "connecting");
        adw.gtk_switch_set_active(s, if (is_on) 1 else 0);
    }
    if (diag_row != null and dev.diagnostics.len > 0) {
        var buf = std.ArrayList(u8).empty;
        defer buf.deinit(ctx.allocator);
        for (dev.diagnostics, 0..) |d, i| {
            if (i > 0) buf.appendSlice(ctx.allocator, " · ") catch break;
            buf.appendSlice(ctx.allocator, d.label) catch break;
            buf.appendSlice(ctx.allocator, ": ") catch break;
            buf.appendSlice(ctx.allocator, d.value) catch break;
            if (d.changedFromDefault) buf.appendSlice(ctx.allocator, " (changed)") catch break;
        }
        setActionRowSubtitle(ctx.allocator, diag_row, buf.items);
    }
}

fn applyStateToUi(ctx: *AppContext) void {
    const parsed = ctx.latest_state orelse return;
    const s = parsed.value;
    ctx.syncing_ui = true;
    defer ctx.syncing_ui = false;

    // Header & target subtitle
    if (s.selectedTarget) |t| {
        const sub = if (t.longName.len > 0)
            std.fmt.allocPrint(ctx.allocator, "{s} · {s}", .{ t.name, t.longName }) catch null
        else
            std.fmt.allocPrint(ctx.allocator, "{s} · {s}", .{ t.name, t.typeLabel }) catch null;
        if (sub) |txt| {
            defer ctx.allocator.free(txt);
            if (toZ(ctx.allocator, txt)) |z| {
                defer ctx.allocator.free(z);
                if (ctx.window_title) |wt| adw.adw_window_title_set_subtitle(wt, z.ptr);
            } else |_| {}
        }
        if (ctx.target_row) |tr| {
            if (toZ(ctx.allocator, t.name)) |z| {
                defer ctx.allocator.free(z);
                adw.adw_preferences_row_set_title(@ptrCast(tr), z.ptr);
            } else |_| {}
            const coord = std.fmt.allocPrint(ctx.allocator, "{s} · {s} {s}", .{ t.typeLabel, t.raText, t.decText }) catch null;
            if (coord) |c| {
                defer ctx.allocator.free(c);
                setActionRowSubtitle(ctx.allocator, tr, c);
            }
        }
    } else {
        if (ctx.window_title) |wt| adw.adw_window_title_set_subtitle(wt, "No target selected");
    }

    // Banner (blocking / session uncertainty)
    if (ctx.status_banner) |banner| {
        if (s.bannerText.len > 0) {
            if (toZ(ctx.allocator, s.bannerText)) |z| {
                defer ctx.allocator.free(z);
                adw.adw_banner_set_title(banner, z.ptr);
            } else |_| {}
            adw.adw_banner_set_revealed(banner, 1);
        } else {
            adw.adw_banner_set_revealed(banner, 0);
        }
    }

    // Capture button & status
    const running = std.mem.eql(u8, s.capture.state, "running");
    if (ctx.capture_btn) |btn| {
        adw.gtk_widget_set_sensitive(@ptrCast(btn), if (s.capture.previewAllowed or running) 1 else 0);
        if (running) {
            adw.gtk_widget_remove_css_class(@ptrCast(btn), "suggested-action");
            adw.gtk_widget_add_css_class(@ptrCast(btn), "destructive-action");
        } else {
            adw.gtk_widget_remove_css_class(@ptrCast(btn), "destructive-action");
            adw.gtk_widget_add_css_class(@ptrCast(btn), "suggested-action");
        }
    }
    if (ctx.capture_btn_content) |content| {
        adw.adw_button_content_set_label(content, if (running) "Abort" else "Capture Preview");
        adw.adw_button_content_set_icon_name(content, if (running) "process-stop-symbolic" else "camera-photo-symbolic");
    }
    setActionRowSubtitle(ctx.allocator, ctx.capture_status_row, s.capture.statusText);

    // Wait pill (does not cover or reset selected frame)
    if (ctx.wait_pill_box) |box| {
        const show_wait = s.capture.waitReason.len > 0;
        adw.gtk_widget_set_visible(@ptrCast(box), if (show_wait) 1 else 0);
        if (show_wait) {
            if (ctx.wait_pill_label) |lbl| {
                if (toZ(ctx.allocator, s.capture.waitReason)) |z| {
                    defer ctx.allocator.free(z);
                    adw.gtk_label_set_text(lbl, z.ptr);
                } else |_| {}
            }
        }
    }

    // Equipment rows
    const cam_dev = s.findDevice("camera");
    const mount_dev = s.findDevice("mount");
    syncDeviceWidget(ctx, cam_dev, ctx.camera_row, ctx.camera_switch, ctx.camera_diag_row);
    syncDeviceWidget(ctx, mount_dev, ctx.mount_row, ctx.mount_switch, ctx.mount_diag_row);
    syncDeviceWidget(ctx, s.findDevice("focuser"), ctx.focuser_row, ctx.focuser_switch, null);
    syncDeviceWidget(ctx, s.findDevice("filter-wheel"), ctx.wheel_row, ctx.wheel_switch, ctx.wheel_diag_row);
    syncDeviceWidget(ctx, s.findDevice("site"), ctx.site_row, ctx.site_switch, ctx.site_diag_row);

    const mount_connected = if (mount_dev) |m| std.mem.eql(u8, m.connectionState, "connected") else false;
    if (ctx.slew_target_btn) |btn| {
        adw.gtk_widget_set_sensitive(@ptrCast(btn), if (mount_connected and s.selectedTarget != null) 1 else 0);
    }

    if (ctx.camera_cooler_row) |row| {
        adw.adw_switch_row_set_active(row, if (s.capture.coolerEnabled) 1 else 0);
    }
    if (ctx.camera_temp_row) |row| {
        adw.adw_spin_row_set_value(row, s.capture.targetTempC);
    }
    if (ctx.mount_park_row) |row| {
        adw.adw_switch_row_set_active(row, if (s.mountParked) 1 else 0);
    }
    if (ctx.focuser_pos_row) |row| {
        adw.adw_spin_row_set_value(row, @floatFromInt(s.focuserPosition));
    }

    if (ctx.connect_all_btn) |btn| {
        adw.gtk_button_set_label(btn, if (s.connectedDeviceCount > 0) "Disconnect" else "Connect");
    }

    // Frame review canvas & controls
    const frame_count = s.review.frames.len;
    const selected_opt = s.selectedFrame();
    if (selected_opt) |frame| {
        if (ctx.canvas_stack) |stack| adw.gtk_stack_set_visible_child_name(stack, "image");
        if (!std.mem.eql(u8, ctx.displayed_preview_path, frame.previewPath)) {
            if (toZ(ctx.allocator, frame.previewPath)) |zpath| {
                defer ctx.allocator.free(zpath);
                var gerr: [*c]adw.GError = null;
                const tex = adw.gdk_texture_new_from_filename(zpath.ptr, &gerr);
                if (tex != null) {
                    if (ctx.preview_picture) |pic| adw.gtk_picture_set_paintable(pic, @ptrCast(tex));
                    adw.g_object_unref(tex);
                    if (ctx.displayed_preview_path.len > 0) ctx.allocator.free(ctx.displayed_preview_path);
                    ctx.displayed_preview_path = ctx.allocator.dupe(u8, frame.previewPath) catch &.{};
                } else if (gerr != null) {
                    adw.g_error_free(gerr);
                }
            } else |_| {}
        }

        if (ctx.frame_hud_box) |box| adw.gtk_widget_set_visible(@ptrCast(box), 1);
        const hud_txt = std.fmt.allocPrint(
            ctx.allocator,
            "{s} · {d:.1} s · {s}",
            .{ frame.targetName, frame.exposureSeconds, frame.driftSummary },
        ) catch null;
        if (hud_txt) |ht| {
            defer ctx.allocator.free(ht);
            if (toZ(ctx.allocator, ht)) |z| {
                defer ctx.allocator.free(z);
                if (ctx.frame_hud_label) |lbl| adw.gtk_label_set_text(lbl, z.ptr);
            } else |_| {}
        }

        if (ctx.frame_triage_badge) |badge| {
            if (std.mem.eql(u8, frame.triage, "good")) {
                adw.gtk_label_set_text(badge, "Good");
                adw.gtk_widget_remove_css_class(asWidget(badge), "starstudio-badge-bad");
                adw.gtk_widget_set_visible(asWidget(badge), 1);
            } else if (std.mem.eql(u8, frame.triage, "bad")) {
                adw.gtk_label_set_text(badge, "Bad");
                adw.gtk_widget_add_css_class(asWidget(badge), "starstudio-badge-bad");
                adw.gtk_widget_set_visible(asWidget(badge), 1);
            } else {
                adw.gtk_widget_set_visible(asWidget(badge), 0);
            }
        }

        const idx = s.review.selectedIndex;
        const counter = std.fmt.allocPrint(ctx.allocator, "Frame {d} of {d}", .{ idx + 1, frame_count }) catch null;
        if (counter) |c| {
            defer ctx.allocator.free(c);
            if (toZ(ctx.allocator, c)) |z| {
                defer ctx.allocator.free(z);
                if (ctx.frame_counter_label) |lbl| adw.gtk_label_set_text(lbl, z.ptr);
            } else |_| {}
        }

        if (ctx.prev_btn) |b| adw.gtk_widget_set_sensitive(@ptrCast(b), if (idx > 0) 1 else 0);
        if (ctx.next_btn) |b| adw.gtk_widget_set_sensitive(@ptrCast(b), if (idx + 1 < @as(i64, @intCast(frame_count))) 1 else 0);
        if (ctx.mark_good_btn) |b| {
            adw.gtk_widget_set_sensitive(@ptrCast(b), 1);
            adw.gtk_toggle_button_set_active(b, if (std.mem.eql(u8, frame.triage, "good")) 1 else 0);
        }
        if (ctx.mark_bad_btn) |b| {
            adw.gtk_widget_set_sensitive(@ptrCast(b), 1);
            adw.gtk_toggle_button_set_active(b, if (std.mem.eql(u8, frame.triage, "bad")) 1 else 0);
        }
    } else {
        if (ctx.canvas_stack) |stack| adw.gtk_stack_set_visible_child_name(stack, "empty");
        if (ctx.frame_hud_box) |box| adw.gtk_widget_set_visible(@ptrCast(box), 0);
        if (ctx.frame_counter_label) |lbl| adw.gtk_label_set_text(lbl, "No frames captured");
        if (ctx.prev_btn) |b| adw.gtk_widget_set_sensitive(@ptrCast(b), 0);
        if (ctx.next_btn) |b| adw.gtk_widget_set_sensitive(@ptrCast(b), 0);
        if (ctx.mark_good_btn) |b| adw.gtk_widget_set_sensitive(@ptrCast(b), 0);
        if (ctx.mark_bad_btn) |b| adw.gtk_widget_set_sensitive(@ptrCast(b), 0);
    }

    if (ctx.follow_switch) |sw| {
        adw.gtk_switch_set_active(sw, if (s.review.followLatest) 1 else 0);
    }
    if (ctx.unseen_badge_label) |badge| {
        if (s.review.unseenLatestCount > 0) {
            const msg = std.fmt.allocPrint(ctx.allocator, "+{d} new", .{s.review.unseenLatestCount}) catch null;
            if (msg) |m| {
                defer ctx.allocator.free(m);
                if (toZ(ctx.allocator, m)) |z| {
                    defer ctx.allocator.free(z);
                    adw.gtk_label_set_text(badge, z.ptr);
                } else |_| {}
            }
            adw.gtk_widget_set_visible(asWidget(badge), 1);
        } else {
            adw.gtk_widget_set_visible(asWidget(badge), 0);
        }
    }
}

fn populateCatalogList(ctx: *AppContext) void {
    const list = ctx.target_results_list orelse return;
    while (adw.gtk_widget_get_first_child(asWidget(list))) |child| {
        adw.gtk_list_box_remove(list, child);
    }

    const parsed = ctx.catalog_parsed orelse return;
    for (parsed.value.items, 0..) |item, idx| {
        const row = adw.adw_action_row_new();
        const title_txt = if (item.longName.len > 0)
            std.fmt.allocPrint(ctx.allocator, "{s} — {s}", .{ item.name, item.longName }) catch null
        else
            ctx.allocator.dupe(u8, item.name) catch null;
        if (title_txt) |tt| {
            defer ctx.allocator.free(tt);
            if (toZ(ctx.allocator, tt)) |z| {
                defer ctx.allocator.free(z);
                adw.adw_preferences_row_set_title(@ptrCast(row), z.ptr);
            } else |_| {}
        }

        const sub_txt = if (item.magnitude < 50.0)
            std.fmt.allocPrint(ctx.allocator, "{s} · Mag {d:.1} · {s} {s}", .{ item.typeLabel, item.magnitude, item.raText, item.decText }) catch null
        else
            std.fmt.allocPrint(ctx.allocator, "{s} · {s} {s}", .{ item.typeLabel, item.raText, item.decText }) catch null;
        if (sub_txt) |st| {
            defer ctx.allocator.free(st);
            if (toZ(ctx.allocator, st)) |z| {
                defer ctx.allocator.free(z);
                adw.adw_action_row_set_subtitle(@ptrCast(row), z.ptr);
            } else |_| {}
        }

        adw.gtk_list_box_row_set_activatable(@ptrCast(row), 1);
        const select_btn = adw.gtk_button_new_with_label("Select");
        adw.gtk_widget_set_valign(select_btn, adw.GTK_ALIGN_CENTER);
        adw.adw_action_row_add_suffix(@ptrCast(row), select_btn);

        const idx_ptr: adw.gpointer = @ptrFromInt(idx + 1);
        connectSignal(select_btn, "clicked", &onCatalogItemSelected, idx_ptr);
        connectSignal(row, "activated", &onCatalogRowActivated, idx_ptr);
        adw.gtk_list_box_append(list, row);
    }
}

fn selectCatalogIndex(idx: usize) void {
    const ctx = g_ctx orelse return;
    const parsed = ctx.catalog_parsed orelse return;
    if (idx >= parsed.value.items.len) return;
    const item = parsed.value.items[idx];

    const params = std.fmt.allocPrint(
        ctx.allocator,
        "{{\"name\":\"{s}\",\"longName\":\"{s}\",\"typeLabel\":\"{s}\",\"raDeg\":{d:.6},\"decDeg\":{d:.6},\"magnitude\":{d:.2}}}",
        .{ item.name, item.longName, item.typeLabel, item.raDeg, item.decDeg, item.magnitude },
    ) catch return;
    defer ctx.allocator.free(params);
    _ = ctx.client.sendRawRequest("session.selectTarget", params);

    if (ctx.target_dialog) |dlg| {
        _ = adw.adw_dialog_close(dlg);
    }
}

fn onCatalogItemSelected(_: *adw.GtkButton, user_data: adw.gpointer) callconv(.c) void {
    const raw = @intFromPtr(user_data);
    if (raw > 0) selectCatalogIndex(raw - 1);
}

fn onCatalogRowActivated(_: *adw.AdwActionRow, user_data: adw.gpointer) callconv(.c) void {
    const raw = @intFromPtr(user_data);
    if (raw > 0) selectCatalogIndex(raw - 1);
}

fn onFindTargetClicked(_: *adw.GtkButton, user_data: adw.gpointer) callconv(.c) void {
    const ctx: *AppContext = @ptrCast(@alignCast(user_data orelse return));
    const dlg = ctx.target_dialog orelse return;
    const win = ctx.window orelse return;
    ctx.client.sendCatalogSearch("");
    adw.adw_dialog_present(dlg, @ptrCast(win));
    if (ctx.target_search_entry) |entry| {
        _ = adw.gtk_widget_grab_focus(asWidget(entry));
    }
}

fn onSearchChanged(entry: *adw.GtkSearchEntry, user_data: adw.gpointer) callconv(.c) void {
    const ctx: *AppContext = @ptrCast(@alignCast(user_data orelse return));
    const raw = adw.gtk_editable_get_text(@ptrCast(entry));
    const slice = std.mem.span(raw);
    ctx.client.sendCatalogSearch(slice);
}

fn onSidebarToggled(btn: *adw.GtkToggleButton, user_data: adw.gpointer) callconv(.c) void {
    const ctx: *AppContext = @ptrCast(@alignCast(user_data orelse return));
    const sv = ctx.split_view orelse return;
    const active = adw.gtk_toggle_button_get_active(btn);
    adw.adw_overlay_split_view_set_show_sidebar(sv, active);
}

fn onConnectAllClicked(_: *adw.GtkButton, user_data: adw.gpointer) callconv(.c) void {
    const ctx: *AppContext = @ptrCast(@alignCast(user_data orelse return));
    const has_connected = if (ctx.latest_state) |s| s.value.connectedDeviceCount > 0 else false;
    if (has_connected) {
        _ = ctx.client.sendRawRequest("devices.disconnect", "{\"role\":\"all\"}");
    } else {
        _ = ctx.client.sendRawRequest("devices.connect", "{\"role\":\"all\"}");
    }
}

fn onEmptyConnectClicked(_: *adw.GtkButton, user_data: adw.gpointer) callconv(.c) void {
    const ctx: *AppContext = @ptrCast(@alignCast(user_data orelse return));
    _ = ctx.client.sendRawRequest("devices.connect", "{\"role\":\"all\"}");
}

fn sendDeviceSwitch(ctx: *AppContext, role: []const u8, active: bool) void {
    if (ctx.syncing_ui) return;
    const params = std.fmt.allocPrint(ctx.allocator, "{{\"role\":\"{s}\"}}", .{role}) catch return;
    defer ctx.allocator.free(params);
    _ = ctx.client.sendRawRequest(if (active) "devices.connect" else "devices.disconnect", params);
}

fn onCameraSwitch(_: *adw.GtkSwitch, active: adw.gboolean, user_data: adw.gpointer) callconv(.c) adw.gboolean {
    const ctx: *AppContext = @ptrCast(@alignCast(user_data orelse return 0));
    sendDeviceSwitch(ctx, "camera", active != 0);
    return 0;
}

fn onMountSwitch(_: *adw.GtkSwitch, active: adw.gboolean, user_data: adw.gpointer) callconv(.c) adw.gboolean {
    const ctx: *AppContext = @ptrCast(@alignCast(user_data orelse return 0));
    sendDeviceSwitch(ctx, "mount", active != 0);
    return 0;
}

fn onFocuserSwitch(_: *adw.GtkSwitch, active: adw.gboolean, user_data: adw.gpointer) callconv(.c) adw.gboolean {
    const ctx: *AppContext = @ptrCast(@alignCast(user_data orelse return 0));
    sendDeviceSwitch(ctx, "focuser", active != 0);
    return 0;
}

fn onWheelSwitch(_: *adw.GtkSwitch, active: adw.gboolean, user_data: adw.gpointer) callconv(.c) adw.gboolean {
    const ctx: *AppContext = @ptrCast(@alignCast(user_data orelse return 0));
    sendDeviceSwitch(ctx, "filter-wheel", active != 0);
    return 0;
}

fn onSiteSwitch(_: *adw.GtkSwitch, active: adw.gboolean, user_data: adw.gpointer) callconv(.c) adw.gboolean {
    const ctx: *AppContext = @ptrCast(@alignCast(user_data orelse return 0));
    sendDeviceSwitch(ctx, "site", active != 0);
    return 0;
}

fn onCameraCoolerChanged(row: *adw.AdwSwitchRow, _: *adw.GParamSpec, user_data: adw.gpointer) callconv(.c) void {
    const ctx: *AppContext = @ptrCast(@alignCast(user_data orelse return));
    if (ctx.syncing_ui) return;
    const enabled = adw.adw_switch_row_get_active(row) != 0;
    const params = if (enabled) "{\"coolerEnabled\":true}" else "{\"coolerEnabled\":false}";
    _ = ctx.client.sendRawRequest("devices.setCamera", params);
}

fn onCameraTempChanged(row: *adw.AdwSpinRow, _: *adw.GParamSpec, user_data: adw.gpointer) callconv(.c) void {
    const ctx: *AppContext = @ptrCast(@alignCast(user_data orelse return));
    if (ctx.syncing_ui) return;
    const temp_c = adw.adw_spin_row_get_value(row);
    const params = std.fmt.allocPrint(ctx.allocator, "{{\"targetTempC\":{d:.1}}}", .{temp_c}) catch return;
    defer ctx.allocator.free(params);
    _ = ctx.client.sendRawRequest("devices.setCamera", params);
}

fn onMountParkChanged(row: *adw.AdwSwitchRow, _: *adw.GParamSpec, user_data: adw.gpointer) callconv(.c) void {
    const ctx: *AppContext = @ptrCast(@alignCast(user_data orelse return));
    if (ctx.syncing_ui) return;
    const parked = adw.adw_switch_row_get_active(row) != 0;
    const params = if (parked) "{\"parked\":true}" else "{\"parked\":false}";
    _ = ctx.client.sendRawRequest("mount.setParked", params);
}

fn onFocuserPosChanged(row: *adw.AdwSpinRow, _: *adw.GParamSpec, user_data: adw.gpointer) callconv(.c) void {
    const ctx: *AppContext = @ptrCast(@alignCast(user_data orelse return));
    if (ctx.syncing_ui) return;
    const pos: i64 = @intFromFloat(adw.adw_spin_row_get_value(row));
    const params = std.fmt.allocPrint(ctx.allocator, "{{\"position\":{d}}}", .{pos}) catch return;
    defer ctx.allocator.free(params);
    _ = ctx.client.sendRawRequest("devices.setFocuser", params);
}

fn onCapturePreviewClicked(_: *adw.GtkButton, user_data: adw.gpointer) callconv(.c) void {
    const ctx: *AppContext = @ptrCast(@alignCast(user_data orelse return));
    const is_running = if (ctx.latest_state) |s| std.mem.eql(u8, s.value.capture.state, "running") else false;
    if (is_running) {
        _ = ctx.client.sendRawRequest("capture.abort", "{}");
        return;
    }
    const exp = if (ctx.exposure_spin) |sp| adw.adw_spin_row_get_value(sp) else 1.0;
    const gain: i64 = if (ctx.gain_spin) |sp| @intFromFloat(adw.adw_spin_row_get_value(sp)) else 25;
    const params = std.fmt.allocPrint(ctx.allocator, "{{\"exposureSeconds\":{d:.2},\"gain\":{d}}}", .{ exp, gain }) catch return;
    defer ctx.allocator.free(params);
    _ = ctx.client.sendRawRequest("capture.preview", params);
}

fn onSlewTargetClicked(_: *adw.GtkButton, user_data: adw.gpointer) callconv(.c) void {
    const ctx: *AppContext = @ptrCast(@alignCast(user_data orelse return));
    _ = ctx.client.sendRawRequest("mount.slew", "{}");
}

fn onBannerDismissed(banner: *adw.AdwBanner, _: adw.gpointer) callconv(.c) void {
    adw.adw_banner_set_revealed(banner, 0);
}

fn stepFrame(ctx: *AppContext, delta: i64) void {
    const parsed = ctx.latest_state orelse return;
    const count: i64 = @intCast(parsed.value.review.frames.len);
    if (count == 0) return;
    const next_idx = std.math.clamp(parsed.value.review.selectedIndex + delta, 0, count - 1);
    const params = std.fmt.allocPrint(ctx.allocator, "{{\"index\":{d}}}", .{next_idx}) catch return;
    defer ctx.allocator.free(params);
    _ = ctx.client.sendRawRequest("review.select", params);
}

fn onPrevFrameClicked(_: *adw.GtkButton, user_data: adw.gpointer) callconv(.c) void {
    const ctx: *AppContext = @ptrCast(@alignCast(user_data orelse return));
    stepFrame(ctx, -1);
}

fn onNextFrameClicked(_: *adw.GtkButton, user_data: adw.gpointer) callconv(.c) void {
    const ctx: *AppContext = @ptrCast(@alignCast(user_data orelse return));
    stepFrame(ctx, 1);
}

fn onFollowLatestChanged(_: *adw.GtkSwitch, active: adw.gboolean, user_data: adw.gpointer) callconv(.c) adw.gboolean {
    const ctx: *AppContext = @ptrCast(@alignCast(user_data orelse return 0));
    if (ctx.syncing_ui) return 0;
    const params = if (active != 0) "{\"followLatest\":true}" else "{\"followLatest\":false}";
    _ = ctx.client.sendRawRequest("review.setFollowLatest", params);
    return 0;
}

fn sendTriage(ctx: *AppContext, triage: []const u8) void {
    const parsed = ctx.latest_state orelse return;
    const frame = parsed.value.selectedFrame() orelse return;
    const params = std.fmt.allocPrint(
        ctx.allocator,
        "{{\"frameId\":\"{s}\",\"triage\":\"{s}\"}}",
        .{ frame.id, triage },
    ) catch return;
    defer ctx.allocator.free(params);
    _ = ctx.client.sendRawRequest("review.mark", params);
}

fn onMarkGoodToggled(btn: *adw.GtkToggleButton, user_data: adw.gpointer) callconv(.c) void {
    const ctx: *AppContext = @ptrCast(@alignCast(user_data orelse return));
    if (ctx.syncing_ui) return;
    const active = adw.gtk_toggle_button_get_active(btn) != 0;
    sendTriage(ctx, if (active) "good" else "none");
}

fn onMarkBadToggled(btn: *adw.GtkToggleButton, user_data: adw.gpointer) callconv(.c) void {
    const ctx: *AppContext = @ptrCast(@alignCast(user_data orelse return));
    if (ctx.syncing_ui) return;
    const active = adw.gtk_toggle_button_get_active(btn) != 0;
    sendTriage(ctx, if (active) "bad" else "none");
}

fn onCanvasKeyPressed(
    _: *adw.GtkEventControllerKey,
    keyval: adw.guint,
    _: adw.guint,
    _: adw.GdkModifierType,
    user_data: adw.gpointer,
) callconv(.c) adw.gboolean {
    const ctx: *AppContext = @ptrCast(@alignCast(user_data orelse return 0));
    switch (keyval) {
        adw.GDK_KEY_Left => {
            stepFrame(ctx, -1);
            return 1;
        },
        adw.GDK_KEY_Right => {
            stepFrame(ctx, 1);
            return 1;
        },
        adw.GDK_KEY_g, adw.GDK_KEY_G => {
            sendTriage(ctx, "good");
            return 1;
        },
        adw.GDK_KEY_b, adw.GDK_KEY_B => {
            sendTriage(ctx, "bad");
            return 1;
        },
        else => return 0,
    }
}

fn auditWidgetTree(root: *adw.GtkWidget, widget: *adw.GtkWidget, out: *GeometryAudit) void {
    if (adw.gtk_widget_get_visible(widget) == 0) return;

    var bounds: adw.graphene_rect_t = undefined;
    if (adw.gtk_widget_compute_bounds(widget, root, &bounds) != 0) {
        out.checked_widgets += 1;
        const right = bounds.origin.x + bounds.size.width;
        const root_w: f32 = @floatFromInt(out.window_width);
        // Allow 2px rounding margin; flag horizontal overflow outside the window.
        if (bounds.size.width > 0 and right > root_w + 2.0) {
            out.clipped_widgets += 1;
        }
    }

    var child = adw.gtk_widget_get_first_child(widget);
    while (child) |c| {
        auditWidgetTree(root, c, out);
        child = adw.gtk_widget_get_next_sibling(c);
    }
}

fn runGeometryAudit(ctx: *AppContext) GeometryAudit {
    var audit = GeometryAudit{};
    const win: *adw.GtkWidget = @ptrCast(ctx.window orelse return audit);
    audit.window_width = adw.gtk_widget_get_width(win);
    audit.window_height = adw.gtk_widget_get_height(win);
    if (ctx.canvas_overlay) |ov| {
        audit.canvas_width = adw.gtk_widget_get_width(asWidget(ov));
        audit.canvas_height = adw.gtk_widget_get_height(asWidget(ov));
    }
    auditWidgetTree(win, win, &audit);
    return audit;
}

fn captureWindowPng(ctx: *AppContext, filename: []const u8) bool {
    const dir = ctx.cli.screenshot_dir orelse return false;
    const win: *adw.GtkWidget = @ptrCast(ctx.window orelse return false);
    const native = adw.gtk_widget_get_native(win) orelse return false;
    const renderer = adw.gtk_native_get_renderer(native) orelse return false;

    const w: f32 = @floatFromInt(adw.gtk_widget_get_width(win));
    const h: f32 = @floatFromInt(adw.gtk_widget_get_height(win));
    if (w <= 0 or h <= 0) return false;

    const paintable = adw.gtk_widget_paintable_new(win) orelse return false;
    defer adw.g_object_unref(paintable);

    const snapshot = adw.gtk_snapshot_new() orelse return false;
    defer adw.g_object_unref(snapshot);

    adw.gdk_paintable_snapshot(paintable, snapshot, @floatCast(w), @floatCast(h));
    const node = adw.gtk_snapshot_free_to_node(@ptrCast(adw.g_object_ref(snapshot))) orelse return false;
    defer adw.gsk_render_node_unref(node);

    var viewport = adw.graphene_rect_t{
        .origin = .{ .x = 0, .y = 0 },
        .size = .{ .width = w, .height = h },
    };
    const tex = adw.gsk_renderer_render_texture(renderer, node, &viewport) orelse return false;
    defer adw.g_object_unref(tex);

    const full_path = std.fmt.allocPrint(ctx.allocator, "{s}/{s}", .{ dir, filename }) catch return false;
    defer ctx.allocator.free(full_path);
    const zpath = toZ(ctx.allocator, full_path) catch return false;
    defer ctx.allocator.free(zpath);

    return adw.gdk_texture_save_to_png(tex, zpath.ptr) != 0;
}

fn onAutomationTick(user_data: adw.gpointer) callconv(.c) adw.gboolean {
    const ctx: *AppContext = @ptrCast(@alignCast(user_data orelse return 0));
    ctx.automation_ticks += 1;

    // Wait until window has real layout dimensions.
    const audit = runGeometryAudit(ctx);
    if (audit.window_width < 400 or audit.window_height < 300) {
        if (ctx.automation_ticks > 60) {
            ctx.self_check_exit_code = 2;
            adw.g_application_quit(@ptrCast(ctx.adw_app.?));
            return 0;
        }
        return 1;
    }

    switch (ctx.automation_stage) {
        0 => {
            // Stage 0: Capture clean initial empty shell screenshot, then connect equipment & search Orion.
            _ = captureWindowPng(ctx, "01-initial-empty-shell.png");
            if (ctx.target_search_entry) |entry| {
                adw.gtk_editable_set_text(@ptrCast(entry), "Orion");
            }
            ctx.client.sendCatalogSearch("Orion");
            _ = ctx.client.sendRawRequest("devices.connect", "{\"role\":\"all\"}");
            ctx.automation_stage = 1;
            ctx.automation_ticks = 0;
            return 1;
        },
        1 => {
            // Stage 1: Wait for catalog search + camera capture-ready.
            const has_cat = if (ctx.catalog_parsed) |c| c.value.items.len > 0 else false;
            const cam_ready = if (ctx.latest_state) |s| s.value.capture.previewAllowed else false;
            if ((has_cat and cam_ready) or ctx.automation_ticks >= 40) {
                if (has_cat) {
                    if (ctx.target_dialog) |dlg| {
                        adw.adw_dialog_present(dlg, @ptrCast(ctx.window.?));
                    }
                }
                ctx.automation_stage = 2;
                ctx.automation_ticks = 0;
            }
            return 1;
        },
        2 => {
            // Stage 2: Capture Target Finder dialog screenshot, select M 42, slew, and capture real preview frame #1.
            if (ctx.automation_ticks < 3) return 1;
            _ = captureWindowPng(ctx, "02-target-finder-dialog.png");
            selectCatalogIndex(0);
            _ = ctx.client.sendRawRequest("mount.slew", "{}");
            _ = ctx.client.sendRawRequest("capture.preview", "{\"exposureSeconds\":1.0,\"gain\":25}");
            ctx.automation_stage = 3;
            ctx.automation_ticks = 0;
            return 1;
        },
        3 => {
            // Stage 3: Wait for real FITS->PNG frame #1 to arrive & render cleanly, then capture screenshot and trigger frame #2.
            const n = if (ctx.latest_state) |s| s.value.review.frames.len else 0;
            if (n >= 1 and ctx.displayed_preview_path.len > 0) {
                ctx.automation_stage = 4;
                ctx.automation_ticks = 0;
            } else if (ctx.automation_ticks >= 80) {
                ctx.automation_stage = 7;
                ctx.automation_ticks = 0;
            }
            return 1;
        },
        4 => {
            if (ctx.automation_ticks < 2) return 1;
            _ = captureWindowPng(ctx, "03-live-preview-follow-on.png");
            _ = ctx.client.sendRawRequest("capture.preview", "{\"exposureSeconds\":1.0,\"gain\":25}");
            ctx.automation_stage = 5;
            ctx.automation_ticks = 0;
            return 1;
        },
        5 => {
            // Stage 5: Wait for frame #2, then step back to frame #1 (Follow Latest turns off).
            const n = if (ctx.latest_state) |s| s.value.review.frames.len else 0;
            if (n >= 2) {
                stepFrame(ctx, -1);
                ctx.automation_stage = 6;
                ctx.automation_ticks = 0;
            } else if (ctx.automation_ticks >= 80) {
                ctx.automation_stage = 7;
                ctx.automation_ticks = 0;
            }
            return 1;
        },
        6 => {
            // Stage 6: Wait until daemon confirms selectedIndex == 0, then mark frame #1 as Bad.
            const sel_idx = if (ctx.latest_state) |s| s.value.review.selectedIndex else -1;
            if (sel_idx == 0) {
                sendTriage(ctx, "bad");
                ctx.automation_stage = 7;
                ctx.automation_ticks = 0;
            } else if (ctx.automation_ticks >= 20) {
                ctx.automation_stage = 7;
                ctx.automation_ticks = 0;
            }
            return 1;
        },
        else => {
            const is_bad = if (ctx.latest_state) |s|
                if (s.value.selectedFrame()) |f| std.mem.eql(u8, f.triage, "bad") else false
            else
                false;
            if ((!is_bad and ctx.automation_ticks < 15) or ctx.automation_ticks < 3) return 1;
            _ = captureWindowPng(ctx, "04-frame-review-history-bad.png");

            const final_audit = runGeometryAudit(ctx);
            const win_area: f64 = @floatFromInt(final_audit.window_width * final_audit.window_height);
            const canvas_area: f64 = @floatFromInt(final_audit.canvas_width * final_audit.canvas_height);
            const ratio: f64 = if (win_area > 0) canvas_area / win_area else 0.0;
            const frames_n = if (ctx.latest_state) |s| s.value.review.frames.len else 0;
            const catalog_n = if (ctx.catalog_parsed) |c| c.value.items.len else 0;
            const detected_stars: i64 = if (ctx.latest_state) |s|
                if (s.value.selectedFrame()) |f| f.detectedStars else 0
            else
                0;
            const selected_triage: []const u8 = if (ctx.latest_state) |s|
                if (s.value.selectedFrame()) |f| f.triage else "none"
            else
                "none";
            const follow_latest = if (ctx.latest_state) |s| s.value.review.followLatest else true;

            const passed = final_audit.clipped_widgets == 0 and
                ratio >= 0.60 and
                ctx.glib_warning_count == 0 and
                catalog_n > 0 and
                frames_n >= 2 and
                detected_stars > 0 and
                std.mem.eql(u8, selected_triage, "bad") and
                !follow_latest;

            const out_line = std.fmt.allocPrint(
                ctx.allocator,
                "{{\"status\":\"{s}\",\"windowWidth\":{d},\"windowHeight\":{d},\"canvasWidth\":{d},\"canvasHeight\":{d},\"canvasAreaRatio\":{d:.3},\"checkedWidgets\":{d},\"clippedWidgets\":{d},\"glibWarnings\":{d},\"catalogResults\":{d},\"capturedFrames\":{d},\"detectedStars\":{d},\"selectedTriage\":\"{s}\",\"followLatest\":{s}}}\n",
                .{
                    if (passed) "pass" else "fail",
                    final_audit.window_width,
                    final_audit.window_height,
                    final_audit.canvas_width,
                    final_audit.canvas_height,
                    ratio,
                    final_audit.checked_widgets,
                    final_audit.clipped_widgets,
                    ctx.glib_warning_count,
                    catalog_n,
                    frames_n,
                    detected_stars,
                    selected_triage,
                    if (follow_latest) "true" else "false",
                },
            ) catch "";
            defer if (out_line.len > 0) ctx.allocator.free(out_line);
            _ = std.c.write(1, out_line.ptr, out_line.len);

            ctx.self_check_exit_code = if (passed) 0 else 1;
            adw.g_application_quit(@ptrCast(ctx.adw_app.?));
            return 0;
        },
    }
}

fn onActivate(app: *adw.GtkApplication, user_data: adw.gpointer) callconv(.c) void {
    const ctx: *AppContext = @ptrCast(@alignCast(user_data orelse return));

    const provider = adw.gtk_css_provider_new();
    adw.gtk_css_provider_load_from_resource(provider, "/org/starstudio/App/style.css");
    if (adw.gdk_display_get_default()) |display| {
        adw.gtk_style_context_add_provider_for_display(
            display,
            @ptrCast(provider),
            adw.GTK_STYLE_PROVIDER_PRIORITY_APPLICATION,
        );
    }
    adw.g_object_unref(provider);

    const builder = adw.gtk_builder_new_from_resource("/org/starstudio/App/window.ui") orelse @panic("window.ui load failed");
    defer adw.g_object_unref(builder);

    const dlg_builder = adw.gtk_builder_new_from_resource("/org/starstudio/App/target_dialog.ui") orelse @panic("target_dialog.ui load failed");
    defer adw.g_object_unref(dlg_builder);

    ctx.window = builderObj(adw.AdwApplicationWindow, builder, "main_window");
    adw.gtk_window_set_application(@ptrCast(ctx.window.?), app);

    ctx.toast_overlay = builderObj(adw.AdwToastOverlay, builder, "toast_overlay");
    ctx.split_view = builderObj(adw.AdwOverlaySplitView, builder, "split_view");
    ctx.window_title = builderObj(adw.AdwWindowTitle, builder, "window_title");
    ctx.sidebar_toggle = builderObj(adw.GtkToggleButton, builder, "sidebar_toggle_button");
    ctx.find_target_btn = builderObj(adw.GtkButton, builder, "find_target_button");
    ctx.capture_btn = builderObj(adw.GtkButton, builder, "capture_preview_button");
    ctx.capture_btn_content = builderObj(adw.AdwButtonContent, builder, "capture_button_content");
    ctx.status_banner = builderObj(adw.AdwBanner, builder, "status_banner");
    ctx.canvas_overlay = builderObj(adw.GtkOverlay, builder, "canvas_overlay");
    ctx.canvas_stack = builderObj(adw.GtkStack, builder, "canvas_stack");
    ctx.empty_connect_btn = builderObj(adw.GtkButton, builder, "empty_connect_button");
    ctx.preview_picture = builderObj(adw.GtkPicture, builder, "preview_picture");
    ctx.frame_hud_box = builderObj(adw.GtkBox, builder, "frame_hud_box");
    ctx.frame_hud_label = builderObj(adw.GtkLabel, builder, "frame_hud_label");
    ctx.frame_triage_badge = builderObj(adw.GtkLabel, builder, "frame_triage_badge");
    ctx.wait_pill_box = builderObj(adw.GtkBox, builder, "wait_pill_box");
    ctx.wait_pill_label = builderObj(adw.GtkLabel, builder, "wait_pill_label");

    ctx.prev_btn = builderObj(adw.GtkButton, builder, "prev_frame_button");
    ctx.next_btn = builderObj(adw.GtkButton, builder, "next_frame_button");
    ctx.frame_counter_label = builderObj(adw.GtkLabel, builder, "frame_counter_label");
    ctx.unseen_badge_label = builderObj(adw.GtkLabel, builder, "unseen_badge_label");
    ctx.mark_good_btn = builderObj(adw.GtkToggleButton, builder, "mark_good_button");
    ctx.mark_bad_btn = builderObj(adw.GtkToggleButton, builder, "mark_bad_button");
    ctx.follow_switch = builderObj(adw.GtkSwitch, builder, "follow_latest_switch");

    ctx.connect_all_btn = builderObj(adw.GtkButton, builder, "connect_all_button");
    ctx.target_row = builderObj(adw.AdwActionRow, builder, "target_row");
    ctx.slew_target_btn = builderObj(adw.GtkButton, builder, "slew_target_button");
    ctx.exposure_spin = builderObj(adw.AdwSpinRow, builder, "exposure_spin_row");
    ctx.gain_spin = builderObj(adw.AdwSpinRow, builder, "gain_spin_row");
    ctx.capture_status_row = builderObj(adw.AdwActionRow, builder, "capture_status_row");

    ctx.camera_row = builderObj(adw.AdwExpanderRow, builder, "camera_row");
    ctx.camera_switch = builderObj(adw.GtkSwitch, builder, "camera_switch");
    ctx.camera_cooler_row = builderObj(adw.AdwSwitchRow, builder, "camera_cooler_row");
    ctx.camera_temp_row = builderObj(adw.AdwSpinRow, builder, "camera_temp_row");
    ctx.camera_diag_row = builderObj(adw.AdwActionRow, builder, "camera_diag_row");

    ctx.mount_row = builderObj(adw.AdwExpanderRow, builder, "mount_row");
    ctx.mount_switch = builderObj(adw.GtkSwitch, builder, "mount_switch");
    ctx.mount_park_row = builderObj(adw.AdwSwitchRow, builder, "mount_park_row");
    ctx.mount_diag_row = builderObj(adw.AdwActionRow, builder, "mount_diag_row");

    ctx.focuser_row = builderObj(adw.AdwExpanderRow, builder, "focuser_row");
    ctx.focuser_switch = builderObj(adw.GtkSwitch, builder, "focuser_switch");
    ctx.focuser_pos_row = builderObj(adw.AdwSpinRow, builder, "focuser_pos_row");

    ctx.wheel_row = builderObj(adw.AdwExpanderRow, builder, "wheel_row");
    ctx.wheel_switch = builderObj(adw.GtkSwitch, builder, "wheel_switch");
    ctx.wheel_diag_row = builderObj(adw.AdwActionRow, builder, "wheel_diag_row");

    ctx.site_row = builderObj(adw.AdwExpanderRow, builder, "site_row");
    ctx.site_switch = builderObj(adw.GtkSwitch, builder, "site_switch");
    ctx.site_diag_row = builderObj(adw.AdwActionRow, builder, "site_diag_row");

    ctx.target_dialog = builderObj(adw.AdwDialog, dlg_builder, "target_dialog");
    _ = adw.g_object_ref(ctx.target_dialog.?);
    ctx.target_search_entry = builderObj(adw.GtkSearchEntry, dlg_builder, "target_search_entry");
    ctx.target_results_list = builderObj(adw.GtkListBox, dlg_builder, "target_results_list");

    connectSignal(ctx.find_target_btn.?, "clicked", &onFindTargetClicked, ctx);
    connectSignal(ctx.sidebar_toggle.?, "toggled", &onSidebarToggled, ctx);
    connectSignal(ctx.capture_btn.?, "clicked", &onCapturePreviewClicked, ctx);
    connectSignal(ctx.status_banner.?, "button-clicked", &onBannerDismissed, ctx);
    connectSignal(ctx.empty_connect_btn.?, "clicked", &onEmptyConnectClicked, ctx);
    connectSignal(ctx.connect_all_btn.?, "clicked", &onConnectAllClicked, ctx);
    connectSignal(ctx.slew_target_btn.?, "clicked", &onSlewTargetClicked, ctx);

    connectSignal(ctx.camera_switch.?, "state-set", &onCameraSwitch, ctx);
    connectSignal(ctx.camera_cooler_row.?, "notify::active", &onCameraCoolerChanged, ctx);
    connectSignal(ctx.camera_temp_row.?, "notify::value", &onCameraTempChanged, ctx);
    connectSignal(ctx.mount_switch.?, "state-set", &onMountSwitch, ctx);
    connectSignal(ctx.mount_park_row.?, "notify::active", &onMountParkChanged, ctx);
    connectSignal(ctx.focuser_switch.?, "state-set", &onFocuserSwitch, ctx);
    connectSignal(ctx.focuser_pos_row.?, "notify::value", &onFocuserPosChanged, ctx);
    connectSignal(ctx.wheel_switch.?, "state-set", &onWheelSwitch, ctx);
    connectSignal(ctx.site_switch.?, "state-set", &onSiteSwitch, ctx);

    connectSignal(ctx.prev_btn.?, "clicked", &onPrevFrameClicked, ctx);
    connectSignal(ctx.next_btn.?, "clicked", &onNextFrameClicked, ctx);
    connectSignal(ctx.follow_switch.?, "state-set", &onFollowLatestChanged, ctx);
    connectSignal(ctx.mark_good_btn.?, "toggled", &onMarkGoodToggled, ctx);
    connectSignal(ctx.mark_bad_btn.?, "toggled", &onMarkBadToggled, ctx);
    connectSignal(ctx.target_search_entry.?, "search-changed", &onSearchChanged, ctx);

    const key_ctrl = adw.gtk_event_controller_key_new();
    connectSignal(key_ctrl, "key-pressed", &onCanvasKeyPressed, ctx);
    adw.gtk_widget_add_controller(@ptrCast(ctx.window.?), key_ctrl);

    const daemon_path = ctx.cli.daemon_path orelse "zig-out/bin/starstudio-daemon";
    if (!ctx.client.start(daemon_path, ctx.cli.data_dir, ctx.cli.indi_bin_dir, &onDaemonMessage, ctx)) {
        adw.adw_banner_set_title(ctx.status_banner.?, "Unable to start starstudio-daemon backend process.");
        adw.adw_banner_set_revealed(ctx.status_banner.?, 1);
    }

    adw.gtk_window_present(@ptrCast(ctx.window.?));

    if (ctx.cli.self_check or ctx.cli.screenshot_dir != null) {
        _ = adw.g_timeout_add(150, &onAutomationTick, ctx);
    }
}

pub fn main(init: std.process.Init) !void {
    const allocator = init.gpa;
    var cli = CliOptions{};
    defer cli.deinit(allocator);

    var arg_it = try init.minimal.args.iterateAllocator(allocator);
    defer arg_it.deinit();
    const exe_arg = arg_it.next();

    while (arg_it.next()) |arg| {
        if (std.mem.eql(u8, arg, "--self-check")) {
            cli.self_check = true;
        } else if (std.mem.eql(u8, arg, "--screenshot-dir")) {
            if (arg_it.next()) |v| cli.screenshot_dir = try allocator.dupeSentinel(u8, v, 0);
        } else if (std.mem.eql(u8, arg, "--daemon")) {
            if (arg_it.next()) |v| cli.daemon_path = try allocator.dupeSentinel(u8, v, 0);
        } else if (std.mem.eql(u8, arg, "--data-dir")) {
            if (arg_it.next()) |v| cli.data_dir = try allocator.dupeSentinel(u8, v, 0);
        } else if (std.mem.eql(u8, arg, "--indi-bin-dir")) {
            if (arg_it.next()) |v| cli.indi_bin_dir = try allocator.dupeSentinel(u8, v, 0);
        }
    }

    // Default daemon lookup beside the starstudio executable.
    if (cli.daemon_path == null) {
        if (exe_arg) |exe| {
            if (std.fs.path.dirname(exe)) |dir| {
                cli.daemon_path = try std.fmt.allocPrintSentinel(allocator, "{s}/starstudio-daemon", .{dir}, 0);
            }
        }
    }

    starstudio_register_resource();
    defer starstudio_unregister_resource();

    var ctx = AppContext{
        .allocator = allocator,
        .cli = cli,
        .client = ipc.DaemonClient.init(allocator),
    };
    g_ctx = &ctx;
    defer {
        ctx.deinit();
        g_ctx = null;
    }

    _ = adw.g_log_set_default_handler(&glibLogTrap, &ctx);
    adw.g_log_set_writer_func(&glibStructuredLogTrap, &ctx, null);

    const flags: adw.GApplicationFlags = if (cli.self_check or cli.screenshot_dir != null)
        adw.G_APPLICATION_NON_UNIQUE
    else
        adw.G_APPLICATION_DEFAULT_FLAGS;

    const app = adw.adw_application_new("org.starstudio.App", flags);
    if (app == null) return error.AppInitFailed;
    ctx.adw_app = @ptrCast(app);
    defer adw.g_object_unref(app);

    connectSignal(app, "activate", &onActivate, &ctx);
    const rc = adw.g_application_run(@ptrCast(app), 0, null);

    const final_rc = if (cli.self_check or cli.screenshot_dir != null) ctx.self_check_exit_code else rc;
    if (final_rc != 0) std.process.exit(@intCast(final_rc));
}
