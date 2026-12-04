#pragma once

namespace crossdesk {

// Turns an existing top-level window into a frameless window that keeps the
// native resize border, the system shadow and DWM rounding, while the Slint
// session bar supplies the caption and the window controls.
//
// The native caption is removed with WM_NCCALCSIZE, resize edges are restored
// through WM_NCHITTEST, and maximized geometry is corrected in WM_GETMINMAXINFO
// so the client area is not clipped by the monitor work area.
//
// Snap Layouts cannot be offered by a custom caption. Window placement, edge
// resizing, Aero snap by dragging and the system shadow still work.
//
// Returns false when the window cannot be subclassed; callers must then keep
// the decorated window and the floating capsule.
bool ConfigureFramelessStreamWindow(void* native_window);

}  // namespace crossdesk
