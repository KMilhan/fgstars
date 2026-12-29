// SPDX-FileCopyrightText: 2026 Star Studio contributors
// SPDX-License-Identifier: AGPL-3.0-or-later

const std = @import("std");

pub const DiagnosticItem = struct {
    label: []const u8 = "",
    value: []const u8 = "",
    changedFromDefault: bool = false,
};

pub const DeviceState = struct {
    role: []const u8 = "",
    displayName: []const u8 = "",
    indiDeviceName: []const u8 = "",
    iconName: []const u8 = "",
    connectionState: []const u8 = "desired",
    sessionState: []const u8 = "normal",
    statusSummary: []const u8 = "",
    blockingReason: []const u8 = "",
    lastKnownState: []const u8 = "",
    captureReady: bool = false,
    diagnostics: []const DiagnosticItem = &.{},
};

pub const SelectedTarget = struct {
    name: []const u8 = "",
    longName: []const u8 = "",
    typeLabel: []const u8 = "",
    raDeg: f64 = 0.0,
    decDeg: f64 = 0.0,
    magnitude: f64 = 99.0,
    raText: []const u8 = "",
    decText: []const u8 = "",
};

pub const AlignmentState = struct {
    state: []const u8 = "idle",
    summary: []const u8 = "Ready to center target",
    solverMode: []const u8 = "",
    hasSolution: bool = false,
    solvedRaDeg: f64 = 0.0,
    solvedDecDeg: f64 = 0.0,
    solvedRaText: []const u8 = "",
    solvedDecText: []const u8 = "",
    pixelScaleArcsec: f64 = 0.0,
    orientationDeg: f64 = 0.0,
    errorArcsec: f64 = 0.0,
    extractedStars: i64 = 0,
    iteration: i64 = 0,
};

pub const SequenceState = struct {
    state: []const u8 = "idle",
    targetFrames: i64 = 4,
    completedFrames: i64 = 0,
    exposureSeconds: f64 = 1.0,
    gain: i64 = 25,
    filterSlot: i64 = 1,
    ditherEvery: i64 = 2,
    statusText: []const u8 = "Ready to start sequence",
    nextTransition: []const u8 = "",
};

pub const GuidingState = struct {
    active: bool = false,
    state: []const u8 = "idle",
    rmsRaArcsec: f64 = 0.0,
    rmsDecArcsec: f64 = 0.0,
    rmsTotalArcsec: f64 = 0.0,
    lastDriftDxPx: f64 = 0.0,
    lastDriftDyPx: f64 = 0.0,
    lastDriftArcsec: f64 = 0.0,
    sampleCount: i64 = 0,
    statusText: []const u8 = "Guiding off",
};

pub const CaptureState = struct {
    state: []const u8 = "waiting-for-camera",
    previewAllowed: bool = false,
    statusText: []const u8 = "",
    waitReason: []const u8 = "",
    exposureSeconds: f64 = 1.0,
    gain: i64 = 25,
    coolerEnabled: bool = true,
    targetTempC: f64 = -10.0,
    liveTempC: f64 = 18.0,
};

pub const ReviewFrame = struct {
    id: []const u8 = "",
    sequenceNumber: i64 = 0,
    targetName: []const u8 = "",
    previewPath: []const u8 = "",
    fitsPath: []const u8 = "",
    exposureSeconds: f64 = 0.0,
    gain: i64 = 0,
    sensorTempC: f64 = 0.0,
    hasSensorTemp: bool = false,
    width: i64 = 0,
    height: i64 = 0,
    detectedStars: i64 = 0,
    estimatedHfrPx: f64 = 0.0,
    medianAdu: f64 = 0.0,
    driftDxPx: f64 = 0.0,
    driftDyPx: f64 = 0.0,
    driftArcsec: f64 = 0.0,
    driftSummary: []const u8 = "",
    triage: []const u8 = "none",
};

pub const ReviewState = struct {
    selectedIndex: i64 = -1,
    followLatest: bool = true,
    unseenLatestCount: i64 = 0,
    goodCount: i64 = 0,
    badCount: i64 = 0,
    unmarkedCount: i64 = 0,
    frames: []const ReviewFrame = &.{},
};

pub const SessionState = struct {
    schema: []const u8 = "",
    indiConnected: bool = false,
    indiPort: i64 = 0,
    catalogReady: bool = false,
    connectedDeviceCount: i64 = 0,
    totalDeviceCount: i64 = 0,
    mountParked: bool = false,
    focuserPosition: i64 = 50000,
    filterSlot: i64 = 1,
    bannerText: []const u8 = "",
    devices: []const DeviceState = &.{},
    selectedTarget: ?SelectedTarget = null,
    alignment: AlignmentState = .{},
    sequence: SequenceState = .{},
    guiding: GuidingState = .{},
    capture: CaptureState = .{},
    review: ReviewState = .{},

    pub fn findDevice(self: *const SessionState, role: []const u8) ?DeviceState {
        for (self.devices) |dev| {
            if (std.mem.eql(u8, dev.role, role)) return dev;
        }
        return null;
    }

    pub fn selectedFrame(self: *const SessionState) ?ReviewFrame {
        if (self.review.frames.len == 0 or self.review.selectedIndex < 0) return null;
        const idx: usize = @intCast(self.review.selectedIndex);
        if (idx >= self.review.frames.len) return null;
        return self.review.frames[idx];
    }
};

pub const CatalogEntry = struct {
    name: []const u8 = "",
    longName: []const u8 = "",
    catalogId: []const u8 = "",
    typeLabel: []const u8 = "",
    raDeg: f64 = 0.0,
    decDeg: f64 = 0.0,
    magnitude: f64 = 99.0,
    raText: []const u8 = "",
    decText: []const u8 = "",
};

pub const CatalogSearchResult = struct {
    items: []const CatalogEntry = &.{},
};

pub const ToastEvent = struct {
    message: []const u8 = "",
    priority: []const u8 = "normal",
};

pub const RpcEnvelope = struct {
    jsonrpc: ?[]const u8 = null,
    id: ?i64 = null,
    method: ?[]const u8 = null,
    params: ?std.json.Value = null,
    result: ?std.json.Value = null,
};

pub fn parseSessionState(allocator: std.mem.Allocator, value: std.json.Value) !std.json.Parsed(SessionState) {
    return std.json.parseFromValue(SessionState, allocator, value, .{
        .ignore_unknown_fields = true,
        .allocate = .alloc_always,
    });
}

pub fn parseCatalogSearchResult(allocator: std.mem.Allocator, value: std.json.Value) !std.json.Parsed(CatalogSearchResult) {
    return std.json.parseFromValue(CatalogSearchResult, allocator, value, .{
        .ignore_unknown_fields = true,
        .allocate = .alloc_always,
    });
}

pub fn parseToastEvent(allocator: std.mem.Allocator, value: std.json.Value) !std.json.Parsed(ToastEvent) {
    return std.json.parseFromValue(ToastEvent, allocator, value, .{
        .ignore_unknown_fields = true,
        .allocate = .alloc_always,
    });
}
