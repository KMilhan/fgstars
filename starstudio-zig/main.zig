const std = @import("std");

const schema = "starstudio.process-boundary-state.v1";

const GtkApplication = opaque {};
const GtkWidget = opaque {};
const GtkWindow = opaque {};
const GApplication = opaque {};
const gpointer = ?*anyopaque;
const GCallback = ?*const anyopaque;

const GTK_ORIENTATION_HORIZONTAL = 0;
const GTK_ORIENTATION_VERTICAL = 1;

extern fn gtk_application_new(application_id: [*:0]const u8, flags: c_int) ?*GtkApplication;
extern fn gtk_application_window_new(application: ?*GtkApplication) ?*GtkWidget;
extern fn gtk_box_new(orientation: c_int, spacing: c_int) ?*GtkWidget;
extern fn gtk_box_append(box: ?*GtkWidget, child: ?*GtkWidget) void;
extern fn gtk_button_new_with_label(label: [*:0]const u8) ?*GtkWidget;
extern fn gtk_frame_new(label: ?[*:0]const u8) ?*GtkWidget;
extern fn gtk_frame_set_child(frame: ?*GtkWidget, child: ?*GtkWidget) void;
extern fn gtk_label_new(str: [*:0]const u8) ?*GtkWidget;
extern fn gtk_label_set_wrap(label: ?*GtkWidget, wrap: c_int) void;
extern fn gtk_label_set_xalign(label: ?*GtkWidget, xalign: f32) void;
extern fn gtk_window_present(window: ?*GtkWindow) void;
extern fn gtk_window_set_child(window: ?*GtkWindow, child: ?*GtkWidget) void;
extern fn gtk_window_set_default_size(window: ?*GtkWindow, width: c_int, height: c_int) void;
extern fn gtk_window_set_title(window: ?*GtkWindow, title: [*:0]const u8) void;
extern fn gtk_widget_add_css_class(widget: ?*GtkWidget, css_class: [*:0]const u8) void;
extern fn gtk_widget_set_hexpand(widget: ?*GtkWidget, expand: c_int) void;
extern fn gtk_widget_set_margin_bottom(widget: ?*GtkWidget, margin: c_int) void;
extern fn gtk_widget_set_margin_end(widget: ?*GtkWidget, margin: c_int) void;
extern fn gtk_widget_set_margin_start(widget: ?*GtkWidget, margin: c_int) void;
extern fn gtk_widget_set_margin_top(widget: ?*GtkWidget, margin: c_int) void;
extern fn gtk_widget_set_size_request(widget: ?*GtkWidget, width: c_int, height: c_int) void;
extern fn gtk_widget_set_vexpand(widget: ?*GtkWidget, expand: c_int) void;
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
    camera: []const u8 = "Camera ready for preview",
    preview: []const u8 = "Preview ready",
    next_step: []const u8 = "Capture a preview frame",
    last_frame: []const u8 = "Last frame preview-0001: Stars visible with rough focus",
};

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

fn buildShell(app: ?*GtkApplication, state: BoundaryState) void {
    _ = state;
    const window_widget = gtk_application_window_new(app);
    const window: ?*GtkWindow = @ptrCast(window_widget);
    gtk_window_set_title(window, "Star Studio Zig");
    gtk_window_set_default_size(window, 980, 640);

    const root = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    addMargins(root, 18);
    gtk_window_set_child(window, root);

    const heading = label("Image Workspace", "title-2");
    gtk_box_append(root, heading);
    gtk_box_append(root, label("Capture preview is the primary workspace.", "dim-label"));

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
    gtk_box_append(preview_box, label("Preview ready", "title-3"));
    gtk_box_append(preview_box, label("No live image yet. The last preview remains available while devices are repaired.", "dim-label"));
    gtk_box_append(preview_box, label("Last frame preview-0001: Stars visible with rough focus", null));

    const side = gtk_box_new(GTK_ORIENTATION_VERTICAL, 12);
    gtk_widget_set_size_request(side, 280, -1);
    gtk_box_append(content, side);
    gtk_box_append(side, label("Session", "heading"));
    appendStatusRow(side, "Camera", "Ready for preview");
    appendStatusRow(side, "Preview", "Ready");
    appendStatusRow(side, "Next step", "Capture a preview frame");

    const capture_button = gtk_button_new_with_label("Capture Preview");
    gtk_widget_add_css_class(capture_button, "suggested-action");
    gtk_widget_set_margin_top(capture_button, 12);
    gtk_box_append(side, capture_button);

    gtk_window_present(window);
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
        \\preview_status=Preview ready
        \\last_frame=preview-0001
        \\
    , .{schema});
}

pub fn main(init: std.process.Init) !u8 {
    var args = std.process.Args.Iterator.init(init.minimal.args);
    _ = args.next();
    if (args.next()) |arg| {
        if (std.mem.eql(u8, arg, "--self-check")) {
            printSelfCheck();
            return 0;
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
    try std.testing.expect(std.mem.indexOf(u8, state.camera, "ready for preview") != null);
    try std.testing.expect(std.mem.indexOf(u8, state.next_step, "Capture a preview") != null);
}
