/*
 * @Author: DI JUNKUN
 * @Date: 2026-12-03
 * Copyright (c) 2026 by DI JUNKUN, All Rights Reserved.
 */

#include "crossdesk_ui.h"
#include "slint_render_test_platform.h"
#include "ui/model_update.h"
#include "ui/ui_localization.h"

#include <algorithm>
#include <cstdlib>
#include <iostream>
#include <memory>
#include <string>
#include <vector>

using namespace std::chrono_literals;

namespace {

bool Check(bool value, const char* message) {
  if (!value) std::cerr << message << '\n';
  return value;
}

// Counts the lit bars of the title-bar network indicator. The four bars use the
// same fill when lit and a fixed grey when empty, so a colour test separates
// them without depending on exact pixels.
// Scans the titlebar strip for coloured bar pixels. Coloured bars have a
// saturated channel; the empty bar is neutral grey and the background light.
int LitBars(const RenderTestWindow& screen, int from_x, int to_x, int bar_top,
            int baseline_y) {
  int lit_columns = 0;
  for (int x = from_x; x < to_x; ++x) {
    for (int y = bar_top; y < baseline_y; ++y) {
      const auto p = screen.pixels.at(y * screen.extent.width + x);
      const int max_channel = std::max({p.r, p.g, p.b});
      const int min_channel = std::min({p.r, p.g, p.b});
      if (max_channel - min_channel > 25 && max_channel < 235) {
        ++lit_columns;
        break;
      }
    }
  }
  return lit_columns;
}

bool VerifySessionBar(RenderTestPlatform& platform) {
  auto& screen = *platform.adapter;
  auto stream = crossdesk::ui::StreamWindow::create();
  crossdesk::ui_localization::ApplyStreamWindowStrings(stream, 0);
  stream->set_custom_titlebar(true);
  stream->set_frameless_window(true);
  stream->set_native_video_enabled(false);
  stream->set_fullscreen_enabled(false);
  stream->set_control_capsule_enabled(false);
  stream->window().set_size(slint::LogicalSize({1280, 752}));
  stream->set_session_title("Remote host (123456789)");
  stream->set_displays(std::make_shared<slint::VectorModel<slint::SharedString>>(
      std::vector<slint::SharedString>{"Display 1", "Display 2"}));
  stream->show();
  screen.Settle();

  // The capsule must be gone in a windowed session that has a session bar.
  if (!Check(!stream->get_control_capsule_visible(),
             "Windowed sessions with a session bar must hide the capsule")) {
    return false;
  }
  // A click where the logo used to sit must not reach the peer.
  int remote_presses = 0;
  stream->on_pointer_input([&](auto, auto kind, float, float) {
    if (kind == slint::PointerEventKind::Down) ++remote_presses;
  });
  const float top = stream->get_video_area_top();
  if (!Check(top >= 31.0f && top <= 33.0f,
             "The session bar must reserve a 32px titlebar")) {
    return false;
  }
  screen.Click(19, 19);
  if (!Check(remote_presses == 0,
             "A click in the session bar must not reach the peer")) {
    return false;
  }

  // The network indicator starts unknown: no bar is lit. Locate it from the
  // trailing edge: window controls (120) + control center label (64) + its
  // padding (38) + gap (6) + network width (34) + gap (2).
  const int network_left = 1280 - 120 - (64 + 38) - 6 - 34 - 2;
  const int baseline = 32 - 5;
  stream->set_network_level(0);
  screen.Settle();
  if (!Check(LitBars(screen, network_left, network_left + 34, 8, baseline) == 0,
             "Unknown network quality must light no bars")) {
    return false;
  }
  for (int level = 1; level <= 4; ++level) {
    stream->set_network_level(level);
    screen.Settle();
    if (!Check(LitBars(screen, network_left, network_left + 34, 8, baseline) == level,
               "Lit bar count must match the network level")) {
      return false;
    }
  }

  // The control center opens from the title bar and lists its sections.
  const int center_x = 1280 - 120 - 6 - (64 + 38) / 2;
  stream->set_network_level(3);
  screen.Settle();
  const auto closed = screen.Region(1040, 40, 220, 260);
  screen.Click(float(center_x), 16);
  if (!Check(stream->get_control_center_open(),
             "The control center must open from the title bar")) {
    return false;
  }
  if (!Check(screen.Region(1040, 40, 220, 260) != closed,
             "The control center must paint a panel below the session bar")) {
    return false;
  }

  // Selecting a display from the fly-out switches and closes the panel.
  int switched = -1;
  stream->on_switch_display([&](int index) { switched = index; });
  screen.Click(float(center_x), 46);
  screen.Settle();
  screen.Click(1020, 66, 4);
  if (!Check(switched == 1, "The display fly-out must switch to the chosen display")) {
    return false;
  }
  if (!Check(stream->get_selected_display() == 1,
             "The chosen display must become the selected row")) {
    return false;
  }
  screen.Settle();
  if (!Check(!stream->get_control_center_open(),
             "Choosing a display must close the control center")) {
    return false;
  }

  // The footer ends the session.
  bool disconnected = false;
  stream->on_disconnect([&] { disconnected = true; });
  screen.Click(float(center_x), 16);
  screen.Settle();
  screen.Click(float(center_x), 32 + 6 + stream->get_control_center_height() - 22, 4);
  if (!Check(disconnected, "The control center footer must end the session")) {
    return false;
  }

  // Fullscreen keeps the session bar out of the way and restores the capsule.
  stream->set_fullscreen_enabled(true);
  stream->set_control_capsule_enabled(true);
  screen.Settle();
  if (!Check(stream->get_control_capsule_visible(),
             "Fullscreen must restore the floating capsule")) {
    return false;
  }
  if (!Check(stream->get_video_area_top() == 0.0f,
             "Fullscreen must reclaim the titlebar height")) {
    return false;
  }
  stream->hide();
  return true;
}

// A platform without a session bar (native Wayland decorations) keeps the
// capsule so a windowed session can still reach its controls.
bool VerifyCapsuleWithoutSessionBar(RenderTestPlatform& platform) {
  auto& screen = *platform.adapter;
  auto stream = crossdesk::ui::StreamWindow::create();
  crossdesk::ui_localization::ApplyStreamWindowStrings(stream, 0);
  stream->set_custom_titlebar(false);
  stream->set_control_capsule_enabled(true);
  stream->set_fullscreen_enabled(false);
  stream->window().set_size(slint::LogicalSize({1280, 720}));
  stream->show();
  screen.Settle();
  if (!Check(stream->get_control_capsule_visible(),
             "A window without a session bar must keep the capsule")) {
    return false;
  }
  if (!Check(stream->get_video_area_top() == 0.0f,
             "A window without a session bar has no titlebar inset")) {
    return false;
  }
  stream->hide();
  return true;
}

}  // namespace

int main() {
  auto platform = std::make_unique<RenderTestPlatform>();
  auto* backend = platform.get();
  slint::platform::set_platform(std::move(platform));
  if (!VerifySessionBar(*backend)) {
    std::cerr << "session bar verification failed\n";
    return 1;
  }
  if (!VerifyCapsuleWithoutSessionBar(*backend)) {
    std::cerr << "capsule fallback verification failed\n";
    return 1;
  }
  std::cout << "Stream session bar test passed.\n";
  return 0;
}
