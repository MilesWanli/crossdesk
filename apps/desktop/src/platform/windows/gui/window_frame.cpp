#include "platform/windows/gui/window_frame.h"

#include <dwmapi.h>
#include <windows.h>
#include <windowsx.h>

#include <algorithm>

namespace crossdesk {
namespace {

// Logical pixels, scaled by the window DPI. Matches the resize border of a
// standard resizable window closely enough that dragging still feels native.
constexpr int kResizeBorderLogical = 5;
// Corners use a larger square so a diagonal drag is not mistaken for an edge.
constexpr int kResizeCornerLogical = 12;
constexpr UINT_PTR kFrameSubclassId = 2;

int ScaleForWindow(HWND window, int logical) {
  const UINT dpi = window ? GetDpiForWindow(window) : USER_DEFAULT_SCREEN_DPI;
  return MulDiv(logical, dpi ? static_cast<int>(dpi)
                             : USER_DEFAULT_SCREEN_DPI,
                USER_DEFAULT_SCREEN_DPI);
}

// Corner and edge zones are computed against the client rectangle in screen
// coordinates so the hit test stays correct on any monitor and DPI.
LRESULT HitTest(HWND window, POINT screen_point) {
  RECT client{};
  if (!GetClientRect(window, &client)) return HTCLIENT;
  MapWindowPoints(window, nullptr, reinterpret_cast<POINT*>(&client), 2);
  if (!PtInRect(&client, screen_point)) return HTCLIENT;

  const bool maximized = IsZoomed(window) != FALSE;
  if (maximized) {
    // A maximized window cannot be resized by dragging its borders.
    return HTCLIENT;
  }

  const int border = ScaleForWindow(window, kResizeBorderLogical);
  const int corner = ScaleForWindow(window, kResizeCornerLogical);
  const bool left = screen_point.x < client.left + corner;
  const bool right = screen_point.x >= client.right - corner;
  const bool top = screen_point.y < client.top + corner;
  const bool bottom = screen_point.y >= client.bottom - corner;
  if (top && left) return HTTOPLEFT;
  if (top && right) return HTTOPRIGHT;
  if (bottom && left) return HTBOTTOMLEFT;
  if (bottom && right) return HTBOTTOMRIGHT;
  // Fall back to the thinner edge band once past the corner square.
  if (screen_point.y < client.top + border) return HTTOP;
  if (screen_point.y >= client.bottom - border) return HTBOTTOM;
  if (screen_point.x < client.left + border) return HTLEFT;
  if (screen_point.x >= client.right - border) return HTRIGHT;
  return HTCLIENT;
}

void ApplyDwmFrame(HWND window) {
  if (!window) return;
  // One pixel of frame keeps the system shadow without drawing a caption.
  const MARGINS margins{1, 1, 1, 1};
  DwmExtendFrameIntoClientArea(window, &margins);
  // Round the window corners on Windows 11; older versions ignore the call.
  const DWORD preference = 2;  // DWMWCP_ROUND
  DwmSetWindowAttribute(window, 33 /* DWMWA_WINDOW_CORNER_PREFERENCE */,
                        &preference, sizeof(preference));
}

LRESULT CALLBACK FrameSubclassProc(HWND window, UINT message, WPARAM wparam,
                                   LPARAM lparam, UINT_PTR subclass_id,
                                   DWORD_PTR /*reference_data*/) {
  switch (message) {
    case WM_NCCALCSIZE: {
      if (!wparam) break;
      // Keep the entire window rectangle as client area. Returning 0 without
      // adjusting the rectangles removes the caption and border while leaving
      // the native frame available for resizing and DWM effects.
      // Returning 0 makes the whole window rectangle the client area, which
      // removes the caption and border. WM_GETMINMAXINFO already expands the
      // maximized rect by the invisible frame, so no per-side adjustment is
      // needed here (adjusting it would leave an uncovered strip).
      (void)lparam;
      return 0;
    }
    case WM_NCHITTEST: {
      const LRESULT result = HitTest(window, POINT{GET_X_LPARAM(lparam),
                                                   GET_Y_LPARAM(lparam)});
      if (result != HTCLIENT) return result;
      // Inside the client area the default handling reports the caption, which
      // would let the system drag the window from any point. Report client.
      return HTCLIENT;
    }
    case WM_GETMINMAXINFO: {
      auto* info = reinterpret_cast<MINMAXINFO*>(lparam);
      MONITORINFO monitor{};
      monitor.cbSize = sizeof(monitor);
      if (GetMonitorInfo(MonitorFromWindow(window, MONITOR_DEFAULTTONEAREST),
                         &monitor)) {
        // Without a caption the default maximize rect shrinks by the caption
        // height, leaving a gap at the top. Use the full work area.
        info->ptMaxPosition.x = monitor.rcWork.left - monitor.rcMonitor.left;
        info->ptMaxPosition.y = monitor.rcWork.top - monitor.rcMonitor.top;
        info->ptMaxSize.x = monitor.rcWork.right - monitor.rcWork.left;
        info->ptMaxSize.y = monitor.rcWork.bottom - monitor.rcWork.top;
        info->ptMaxTrackSize.x = info->ptMaxSize.x;
        info->ptMaxTrackSize.y = info->ptMaxSize.y;
      }
      return 0;
    }
    case WM_DWMCOMPOSITIONCHANGED: {
      ApplyDwmFrame(window);
      break;
    }
    case WM_NCDESTROY: {
      RemoveWindowSubclass(window, FrameSubclassProc, subclass_id);
      break;
    }
    default:
      break;
  }
  return DefSubclassProc(window, message, wparam, lparam);
}

}  // namespace

bool ConfigureFramelessStreamWindow(void* native_window) {
  HWND window = static_cast<HWND>(native_window);
  if (!window || !IsWindow(window)) return false;
  DWORD_PTR existing = 0;
  if (GetWindowSubclass(window, FrameSubclassProc, kFrameSubclassId,
                        &existing)) {
    return true;
  }
  if (!SetWindowSubclass(window, FrameSubclassProc, kFrameSubclassId, 0)) {
    return false;
  }
  ApplyDwmFrame(window);
  // Re-run the non-client calculation so the caption disappears immediately.
  SetWindowPos(window, nullptr, 0, 0, 0, 0,
               SWP_FRAMECHANGED | SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER |
                   SWP_NOACTIVATE);
  return true;
}

}  // namespace crossdesk
