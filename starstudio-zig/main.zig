const std = @import("std");

const schema = "starstudio.process-boundary-state.v1";

const GtkApplication = opaque {};
const GtkEventController = opaque {};
const GtkEventControllerKey = opaque {};
const GtkWidget = opaque {};
const GtkWindow = opaque {};
const GApplication = opaque {};
const gpointer = ?*anyopaque;
const GCallback = ?*const anyopaque;

const GTK_ORIENTATION_HORIZONTAL = 0;
const GTK_ORIENTATION_VERTICAL = 1;
const GDK_KEY_Left = 0xff51;
const GDK_KEY_Right = 0xff53;

extern fn gtk_application_new(application_id: [*:0]const u8, flags: c_int) ?*GtkApplication;
extern fn gtk_application_window_new(application: ?*GtkApplication) ?*GtkWidget;
extern fn gtk_box_new(orientation: c_int, spacing: c_int) ?*GtkWidget;
extern fn gtk_box_append(box: ?*GtkWidget, child: ?*GtkWidget) void;
extern fn gtk_button_new_from_icon_name(icon_name: [*:0]const u8) ?*GtkWidget;
extern fn gtk_button_new_with_label(label: [*:0]const u8) ?*GtkWidget;
extern fn gtk_event_controller_key_new() ?*GtkEventController;
extern fn gtk_frame_new(label: ?[*:0]const u8) ?*GtkWidget;
extern fn gtk_frame_set_child(frame: ?*GtkWidget, child: ?*GtkWidget) void;
extern fn gtk_label_new(str: [*:0]const u8) ?*GtkWidget;
extern fn gtk_label_set_text(label: ?*GtkWidget, str: [*:0]const u8) void;
extern fn gtk_label_set_wrap(label: ?*GtkWidget, wrap: c_int) void;
extern fn gtk_label_set_xalign(label: ?*GtkWidget, xalign: f32) void;
extern fn gtk_switch_new() ?*GtkWidget;
extern fn gtk_switch_set_active(switch_widget: ?*GtkWidget, is_active: c_int) void;
extern fn gtk_window_present(window: ?*GtkWindow) void;
extern fn gtk_window_set_child(window: ?*GtkWindow, child: ?*GtkWidget) void;
extern fn gtk_window_set_default_size(window: ?*GtkWindow, width: c_int, height: c_int) void;
extern fn gtk_window_set_title(window: ?*GtkWindow, title: [*:0]const u8) void;
extern fn gtk_widget_add_css_class(widget: ?*GtkWidget, css_class: [*:0]const u8) void;
extern fn gtk_widget_add_controller(widget: ?*GtkWidget, controller: ?*GtkEventController) void;
extern fn gtk_widget_grab_focus(widget: ?*GtkWidget) c_int;
extern fn gtk_widget_set_hexpand(widget: ?*GtkWidget, expand: c_int) void;
extern fn gtk_widget_set_focusable(widget: ?*GtkWidget, focusable: c_int) void;
extern fn gtk_widget_set_margin_bottom(widget: ?*GtkWidget, margin: c_int) void;
extern fn gtk_widget_set_margin_end(widget: ?*GtkWidget, margin: c_int) void;
extern fn gtk_widget_set_margin_start(widget: ?*GtkWidget, margin: c_int) void;
extern fn gtk_widget_set_margin_top(widget: ?*GtkWidget, margin: c_int) void;
extern fn gtk_widget_set_sensitive(widget: ?*GtkWidget, sensitive: c_int) void;
extern fn gtk_widget_set_size_request(widget: ?*GtkWidget, width: c_int, height: c_int) void;
extern fn gtk_widget_set_tooltip_text(widget: ?*GtkWidget, text: ?[*:0]const u8) void;
extern fn gtk_widget_set_vexpand(widget: ?*GtkWidget, expand: c_int) void;
extern fn gtk_widget_set_visible(widget: ?*GtkWidget, visible: c_int) void;
extern fn g_application_run(application: ?*GApplication, argc: c_int, argv: ?[*]?[*:0]u8) c_int;
extern fn g_object_unref(object: gpointer) void;
extern fn g_signal_connect_data(
    instance: gpointer,
    detailed_signal: [*:0]const u8,
    c_handler: GCallback,
    data: gpointer,
    destroy_data: gpointer,
    connect_flags: c_int,
) usize;

const BoundaryState = struct {
    camera: [*:0]const u8 = "Camera ready for preview",
    preview: [*:0]const u8 = "Reviewing recent frames",
    next_step: [*:0]const u8 = "Compare recent frames while capture continues",
    last_frame: [*:0]const u8 = "Latest frame 4 of 4: Review while the next capture settles",
};

const ReviewFrame = struct {
    title: [*:0]const u8,
    detail: [*:0]const u8,
    drift: [*:0]const u8,
    triage: [*:0]const u8,
};

const review_frames = [_]ReviewFrame{
    .{
        .title = "Frame 1 of 4",
        .detail = "Stars visible. Framing is usable.",
        .drift = "Drift from latest: 2.4 px left",
        .triage = "Triage: keep candidate",
    },
    .{
        .title = "Frame 2 of 4",
        .detail = "Thin cloud softened the background.",
        .drift = "Drift from latest: 1.6 px left",
        .triage = "Triage: review before keeping",
    },
    .{
        .title = "Frame 3 of 4",
        .detail = "Focus is slightly softer than the latest frame.",
        .drift = "Drift from latest: 0.8 px left",
        .triage = "Triage: bad candidate",
    },
    .{
        .title = "Frame 4 of 4",
        .detail = "Latest frame. Stars are round and framing is steady.",
        .drift = "Drift from previous: 0.8 px right",
        .triage = "Triage: keep candidate",
    },
};

const ScreenshotScenario = enum {
    latest_follow_on,
    previous_hold_new,
    marked_bad,
    capture_wait,
};

const ShellRuntime = struct {
    selected_index: usize = review_frames.len - 1,
    selected_label: ?*GtkWidget = null,
    detail_label: ?*GtkWidget = null,
    drift_label: ?*GtkWidget = null,
    triage_label: ?*GtkWidget = null,
    action_label: ?*GtkWidget = null,
    new_frame_label: ?*GtkWidget = null,
    previous_button: ?*GtkWidget = null,
    next_button: ?*GtkWidget = null,
    follow_latest_switch: ?*GtkWidget = null,
    following_latest: bool = true,
};

var shell_runtime: ShellRuntime = .{};
var startup_scenario: ScreenshotScenario = .latest_follow_on;

fn addMargins(widget: ?*GtkWidget, margin: c_int) void {
    gtk_widget_set_margin_top(widget, margin);
    gtk_widget_set_margin_bottom(widget, margin);
    gtk_widget_set_margin_start(widget, margin);
    gtk_widget_set_margin_end(widget, margin);
}

fn label(text: [*:0]const u8, css_class: ?[*:0]const u8) ?*GtkWidget {
    const widget = gtk_label_new(text);
    gtk_label_set_xalign(widget, 0.0);
    gtk_label_set_wrap(widget, 1);
    if (css_class) |class| {
        gtk_widget_add_css_class(widget, class);
    }
    return widget;
}

fn appendStatusRow(parent: ?*GtkWidget, title: [*:0]const u8, value: [*:0]const u8) void {
    const row = gtk_box_new(GTK_ORIENTATION_VERTICAL, 4);
    addMargins(row, 6);
    gtk_box_append(row, label(title, "caption-heading"));
    gtk_box_append(row, label(value, "dim-label"));
    gtk_box_append(parent, row);
}

fn iconButton(icon_name: [*:0]const u8, tooltip: [*:0]const u8) ?*GtkWidget {
    const button = gtk_button_new_from_icon_name(icon_name);
    gtk_widget_set_tooltip_text(button, tooltip);
    return button;
}

fn canMovePrevious(index: usize) bool {
    return index > 0;
}

fn canMoveNext(index: usize) bool {
    return index + 1 < review_frames.len;
}

fn boolInt(value: bool) c_int {
    return if (value) 1 else 0;
}

fn isLatestFrame(index: usize) bool {
    return index + 1 == review_frames.len;
}

fn updateSelectedFrame() void {
    const frame = review_frames[shell_runtime.selected_index];
    gtk_label_set_text(shell_runtime.selected_label, frame.title);
    gtk_label_set_text(shell_runtime.detail_label, frame.detail);
    gtk_label_set_text(shell_runtime.drift_label, frame.drift);
    gtk_label_set_text(shell_runtime.triage_label, frame.triage);
    gtk_switch_set_active(shell_runtime.follow_latest_switch, boolInt(shell_runtime.following_latest));
    gtk_widget_set_visible(shell_runtime.new_frame_label, boolInt(!shell_runtime.following_latest));
    gtk_widget_set_sensitive(shell_runtime.previous_button, boolInt(canMovePrevious(shell_runtime.selected_index)));
    gtk_widget_set_sensitive(shell_runtime.next_button, boolInt(canMoveNext(shell_runtime.selected_index)));
    if (shell_runtime.following_latest) {
        gtk_label_set_text(shell_runtime.action_label, "Following latest frames");
    } else if (isLatestFrame(shell_runtime.selected_index)) {
        gtk_label_set_text(shell_runtime.action_label, "Latest selected; follow latest paused");
    } else {
        gtk_label_set_text(shell_runtime.action_label, "Reviewing previous frame; latest stays ready");
    }
}

fn selectFrame(index: usize, following_latest: bool) void {
    shell_runtime.selected_index = @min(index, review_frames.len - 1);
    shell_runtime.following_latest = following_latest;
    updateSelectedFrame();
}

fn selectPreviousFrame() void {
    if (canMovePrevious(shell_runtime.selected_index)) {
        selectFrame(shell_runtime.selected_index - 1, false);
    }
}

fn selectNextFrame() void {
    if (canMoveNext(shell_runtime.selected_index)) {
        const next_index = shell_runtime.selected_index + 1;
        selectFrame(next_index, isLatestFrame(next_index));
    }
}

fn onKeyPressed(
    controller: ?*GtkEventControllerKey,
    keyval: c_uint,
    keycode: c_uint,
    modifier_state: c_uint,
    user_data: gpointer,
) callconv(.c) c_int {
    _ = controller;
    _ = keycode;
    _ = modifier_state;
    _ = user_data;

    if (keyval == GDK_KEY_Left and canMovePrevious(shell_runtime.selected_index)) {
        selectPreviousFrame();
        return 1;
    }

    if (keyval == GDK_KEY_Right and canMoveNext(shell_runtime.selected_index)) {
        selectNextFrame();
        return 1;
    }

    return 0;
}

fn onPreviousClicked(button: ?*GtkWidget, user_data: gpointer) callconv(.c) void {
    _ = button;
    _ = user_data;
    selectPreviousFrame();
}

fn onNextClicked(button: ?*GtkWidget, user_data: gpointer) callconv(.c) void {
    _ = button;
    _ = user_data;
    selectNextFrame();
}

fn onKeepClicked(button: ?*GtkWidget, user_data: gpointer) callconv(.c) void {
    _ = button;
    _ = user_data;
    gtk_label_set_text(shell_runtime.triage_label, "Triage: marked good for review");
}

fn onBadClicked(button: ?*GtkWidget, user_data: gpointer) callconv(.c) void {
    _ = button;
    _ = user_data;
    gtk_label_set_text(shell_runtime.triage_label, "Triage: marked bad for review");
}

fn onFollowLatestStateSet(switch_widget: ?*GtkWidget, state: c_int, user_data: gpointer) callconv(.c) c_int {
    _ = switch_widget;
    _ = user_data;
    if (state != 0) {
        selectFrame(review_frames.len - 1, true);
    } else {
        shell_runtime.following_latest = false;
        updateSelectedFrame();
    }
    return 0;
}

fn parseScreenshotScenario(name: []const u8) ?ScreenshotScenario {
    if (std.mem.eql(u8, name, "latest-follow-on")) return .latest_follow_on;
    if (std.mem.eql(u8, name, "previous-hold-new")) return .previous_hold_new;
    if (std.mem.eql(u8, name, "marked-bad")) return .marked_bad;
    if (std.mem.eql(u8, name, "capture-wait")) return .capture_wait;
    return null;
}

fn buildShell(app: ?*GtkApplication, state: BoundaryState) void {
    const window_widget = gtk_application_window_new(app);
    const window: ?*GtkWindow = @ptrCast(window_widget);
    gtk_window_set_title(window, "Star Studio Zig");
    gtk_window_set_default_size(window, 980, 640);

    const root = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    addMargins(root, 18);
    gtk_widget_set_focusable(root, 1);
    gtk_window_set_child(window, root);

    const key_controller = gtk_event_controller_key_new();
    _ = g_signal_connect_data(@ptrCast(key_controller), "key-pressed", @ptrCast(&onKeyPressed), null, null, 0);
    gtk_widget_add_controller(root, key_controller);

    const heading = label("Frame Review", "title-2");
    gtk_box_append(root, heading);
    gtk_box_append(root, label("Latest frame is ready while the next capture settles.", "dim-label"));

    const content = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 18);
    gtk_widget_set_hexpand(content, 1);
    gtk_widget_set_vexpand(content, 1);
    gtk_widget_set_margin_top(content, 18);
    gtk_box_append(root, content);

    const preview_frame = gtk_frame_new(null);
    gtk_widget_set_hexpand(preview_frame, 1);
    gtk_widget_set_vexpand(preview_frame, 1);
    gtk_widget_set_size_request(preview_frame, 620, 420);
    gtk_box_append(content, preview_frame);

    const preview_box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 10);
    addMargins(preview_box, 18);
    gtk_frame_set_child(preview_frame, preview_box);
    shell_runtime.selected_index = review_frames.len - 1;
    shell_runtime.selected_label = label(review_frames[shell_runtime.selected_index].title, "title-3");
    shell_runtime.detail_label = label(review_frames[shell_runtime.selected_index].detail, null);
    shell_runtime.drift_label = label(review_frames[shell_runtime.selected_index].drift, "dim-label");
    shell_runtime.triage_label = label(review_frames[shell_runtime.selected_index].triage, "caption-heading");
    shell_runtime.action_label = label("Following latest frames", "dim-label");
    shell_runtime.new_frame_label = label("New frame ready", "caption-heading");
    gtk_widget_add_css_class(shell_runtime.new_frame_label, "accent");
    gtk_widget_set_visible(shell_runtime.new_frame_label, 0);
    gtk_box_append(preview_box, shell_runtime.selected_label);
    gtk_box_append(preview_box, label("Selected frame stays in view when a new capture finishes.", "dim-label"));
    gtk_box_append(preview_box, shell_runtime.detail_label);
    gtk_box_append(preview_box, shell_runtime.drift_label);
    gtk_box_append(preview_box, shell_runtime.triage_label);
    gtk_box_append(preview_box, shell_runtime.action_label);
    gtk_box_append(preview_box, shell_runtime.new_frame_label);

    const navigation_actions = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    gtk_widget_set_margin_top(navigation_actions, 12);
    shell_runtime.previous_button = iconButton("go-previous-symbolic", "Previous Frame (Left)");
    shell_runtime.next_button = iconButton("go-next-symbolic", "Next Frame (Right)");
    _ = g_signal_connect_data(shell_runtime.previous_button, "clicked", @ptrCast(&onPreviousClicked), null, null, 0);
    _ = g_signal_connect_data(shell_runtime.next_button, "clicked", @ptrCast(&onNextClicked), null, null, 0);
    gtk_box_append(navigation_actions, shell_runtime.previous_button);
    gtk_box_append(navigation_actions, shell_runtime.next_button);
    gtk_box_append(preview_box, navigation_actions);

    const triage_actions = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    gtk_widget_set_margin_top(triage_actions, 12);
    const keep_button = gtk_button_new_with_label("Good");
    const bad_button = gtk_button_new_with_label("Bad");
    gtk_widget_set_tooltip_text(keep_button, "Mark this frame as a good candidate");
    gtk_widget_set_tooltip_text(bad_button, "Mark this frame as a bad candidate");
    _ = g_signal_connect_data(keep_button, "clicked", @ptrCast(&onKeepClicked), null, null, 0);
    _ = g_signal_connect_data(bad_button, "clicked", @ptrCast(&onBadClicked), null, null, 0);
    gtk_box_append(triage_actions, keep_button);
    gtk_box_append(triage_actions, bad_button);
    gtk_box_append(preview_box, triage_actions);

    const side = gtk_box_new(GTK_ORIENTATION_VERTICAL, 12);
    gtk_widget_set_size_request(side, 280, -1);
    gtk_box_append(content, side);
    gtk_box_append(side, label("Session", "heading"));
    appendStatusRow(side, "Camera", state.camera);
    appendStatusRow(side, "Latest frame", state.last_frame);
    const capture_wait_text: [*:0]const u8 = switch (startup_scenario) {
        .capture_wait => "Waiting for guiding to settle after dither.",
        else => "Settling after dither. Next capture starts when guiding is steady.",
    };
    appendStatusRow(side, "Capture wait", capture_wait_text);
    appendStatusRow(side, "Review", state.next_step);

    const follow_row = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    gtk_widget_set_margin_top(follow_row, 12);
    gtk_box_append(follow_row, label("Follow Latest", "caption-heading"));
    shell_runtime.follow_latest_switch = gtk_switch_new();
    gtk_widget_set_tooltip_text(shell_runtime.follow_latest_switch, "Keep review on the newest incoming frame");
    _ = g_signal_connect_data(shell_runtime.follow_latest_switch, "state-set", @ptrCast(&onFollowLatestStateSet), null, null, 0);
    gtk_box_append(follow_row, shell_runtime.follow_latest_switch);
    gtk_box_append(side, follow_row);

    switch (startup_scenario) {
        .latest_follow_on => selectFrame(review_frames.len - 1, true),
        .previous_hold_new => selectFrame(review_frames.len - 2, false),
        .marked_bad => {
            selectFrame(review_frames.len - 2, false);
            gtk_label_set_text(shell_runtime.triage_label, "Triage: marked bad for review");
        },
        .capture_wait => selectFrame(review_frames.len - 1, true),
    }

    gtk_window_present(window);
    _ = gtk_widget_grab_focus(root);
}

fn activate(app: ?*GtkApplication, user_data: gpointer) callconv(.c) void {
    _ = user_data;
    buildShell(app, .{});
}

fn printSelfCheck() void {
    std.debug.print(
        \\starstudio_zig_shell=ready
        \\state_contract={s}
        \\render_surface=gtk4
        \\hig_alignment=capture-first,native-window-chrome,task-language,accessible-grouping
        \\preview_area=primary
        \\device_readiness=Camera ready for preview
        \\preview_status=reviewing_recent_frames
        \\selected_frame=4_of_4
        \\latest_frame=4_of_4
        \\follow_latest_mode=on
        \\follow_latest_control=switch
        \\new_frame_feedback=badge-when-reviewing-previous
        \\keyboard_navigation=left-right
        \\visible_navigation_controls=previous,next,follow-latest-switch
        \\capture_wait_reason=dither_settling
        \\status_feedback=persistent-session-row,transient-inline-badge,blocking-alert-only-for-failures
        \\drift_context=visible
        \\triage_actions=good,bad
        \\triage_semantics=non-destructive-review-mark
        \\action_feedback=selection-and-triage-labels
        \\storage_identity_policy=deferred
        \\screenshot_scenarios=latest-follow-on,previous-hold-new,marked-bad,capture-wait
        \\
    , .{schema});
}

pub fn main(init: std.process.Init) !u8 {
    var args = std.process.Args.Iterator.init(init.minimal.args);
    _ = args.next();
    while (args.next()) |arg| {
        if (std.mem.eql(u8, arg, "--self-check")) {
            printSelfCheck();
            return 0;
        }

        if (std.mem.eql(u8, arg, "--scenario")) {
            const value = args.next() orelse return 1;
            startup_scenario = parseScreenshotScenario(value) orelse return 1;
            continue;
        }

        if (std.mem.startsWith(u8, arg, "--scenario=")) {
            const value = arg["--scenario=".len..];
            startup_scenario = parseScreenshotScenario(value) orelse return 1;
            continue;
        }
    }

    const app = gtk_application_new("link.milhan.starstudio.zig", 0) orelse return 1;
    defer g_object_unref(app);
    _ = g_signal_connect_data(app, "activate", @ptrCast(&activate), null, null, 0);
    return @intCast(g_application_run(@ptrCast(app), 0, null));
}

test "shell self-check names the process boundary contract" {
    try std.testing.expectEqualStrings("starstudio.process-boundary-state.v1", schema);
}

test "shell state uses task language" {
    const state: BoundaryState = .{};
    try std.testing.expect(std.mem.indexOf(u8, std.mem.span(state.camera), "ready for preview") != null);
    try std.testing.expect(std.mem.indexOf(u8, std.mem.span(state.next_step), "Compare recent frames") != null);
}

test "frame review starts at latest while preserving history" {
    try std.testing.expect(review_frames.len >= 2);
    try std.testing.expectEqualStrings("Frame 4 of 4", std.mem.span(review_frames[review_frames.len - 1].title));
}

test "frame review exposes drift and triage without storage policy" {
    const frame = review_frames[2];
    try std.testing.expect(std.mem.indexOf(u8, std.mem.span(frame.drift), "Drift") != null);
    try std.testing.expect(std.mem.indexOf(u8, std.mem.span(frame.triage), "bad candidate") != null);
    try std.testing.expect(std.mem.indexOf(u8, std.mem.span(frame.triage), "directory") == null);
    try std.testing.expect(std.mem.indexOf(u8, std.mem.span(frame.triage), "filename") == null);
    try std.testing.expect(std.mem.indexOf(u8, std.mem.span(frame.triage), "reject") == null);
}

test "frame review navigation boundaries are obvious" {
    try std.testing.expect(!canMovePrevious(0));
    try std.testing.expect(canMoveNext(0));
    try std.testing.expect(canMovePrevious(review_frames.len - 1));
    try std.testing.expect(!canMoveNext(review_frames.len - 1));
}

test "follow latest mode follows selected frame intent" {
    try std.testing.expect(!isLatestFrame(0));
    try std.testing.expect(isLatestFrame(review_frames.len - 1));
}

test "screenshot scenario names stay stable" {
    try std.testing.expect(parseScreenshotScenario("latest-follow-on") != null);
    try std.testing.expect(parseScreenshotScenario("previous-hold-new") != null);
    try std.testing.expect(parseScreenshotScenario("marked-bad") != null);
    try std.testing.expect(parseScreenshotScenario("capture-wait") != null);
}
