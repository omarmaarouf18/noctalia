#include "compositors/hyprland/hyprland_keyboard_backend.h"

#include "compositors/hyprland/hyprland_runtime.h"

#include <algorithm>
#include <string>
#include <string_view>

HyprlandKeyboardBackend::HyprlandKeyboardBackend(compositors::hyprland::HyprlandRuntime& runtime)
    : compositors::hyprland::HyprlandEventHandler(runtime) {}

HyprlandKeyboardBackend::~HyprlandKeyboardBackend() { cleanup(); }

bool HyprlandKeyboardBackend::isAvailable() const noexcept { return m_runtime.available(); }

std::optional<HyprlandKeyboardBackend::MainKeyboard> HyprlandKeyboardBackend::readMainKeyboard() const {
  const auto json = m_runtime.requestJson("j/devices");
  if (!json.has_value() || !json->contains("keyboards") || !(*json)["keyboards"].is_array()) {
    return std::nullopt;
  }
  const auto& keyboards = (*json)["keyboards"];
  const nlohmann::json* main = nullptr;
  for (const auto& kb : keyboards) {
    if (kb.value("main", false)) {
      main = &kb;
      break;
    }
  }
  if (main == nullptr) {
    return std::nullopt;
  }
  MainKeyboard out;
  out.name = main->value("name", std::string{});
  out.keymap = main->value("active_keymap", std::string{});
  out.index = main->value("active_layout_index", 0);
  const std::string layouts = main->value("layout", std::string{});
  out.count = layouts.empty() ? 1 : static_cast<int>(std::ranges::count(layouts, ',')) + 1;
  return out;
}

// One switch for every keyboard, always to the layout after the main keyboard's. "next" on
// every device would flip each one from its own state, so keyboards that had drifted apart
// (Alt+Shift only switches the keyboard it was typed on) stayed apart and the bar seemed to
// need two clicks. Setting an index brings them all back in step.
bool HyprlandKeyboardBackend::cycleLayout() const {
  const auto main = readMainKeyboard();
  if (!main.has_value() || main->count < 2) {
    return m_runtime.request("switchxkblayout all next").has_value();
  }
  m_mainKeyboardName = main->name;
  const int next = (main->index + 1) % main->count;
  return m_runtime.request("switchxkblayout all " + std::to_string(next)).has_value();
}

std::optional<KeyboardLayoutState> HyprlandKeyboardBackend::layoutState() const {
  const auto current = currentLayoutName();
  if (!current.has_value()) {
    return std::nullopt;
  }
  return KeyboardLayoutState{{*current}, 0};
}

std::optional<std::string> HyprlandKeyboardBackend::currentLayoutName() const {
  if (m_currentLayoutName.empty() || m_mainKeyboardName.empty()) {
    // Start from the main keyboard, so the bar shows what you type with before any event.
    if (const auto main = readMainKeyboard(); main.has_value()) {
      m_mainKeyboardName = main->name;
      if (m_currentLayoutName.empty()) {
        m_currentLayoutName = main->keymap;
      }
    }
  }
  if (m_currentLayoutName.empty()) {
    return std::nullopt;
  }
  return m_currentLayoutName;
}

void HyprlandKeyboardBackend::setChangeCallback(ChangeCallback callback) { m_changeCallback = std::move(callback); }

void HyprlandKeyboardBackend::notifyChanged() {
  if (m_changeCallback) {
    m_changeCallback();
  }
}

void HyprlandKeyboardBackend::notifyCleanup() {
  m_currentLayoutName.clear();
  m_mainKeyboardName.clear();
}

void HyprlandKeyboardBackend::cleanup() { m_runtime.cleanup(); }

void HyprlandKeyboardBackend::handleEvent(std::string_view event, std::string_view data) {

  if (event != "activelayout") {
    return;
  }

  const auto comma = data.find(',');
  if (comma == std::string_view::npos || comma + 1 >= data.size()) {
    return;
  }

  // Show the layout of the keyboard you type on ("main" in hyprctl devices). Other devices
  // (power buttons, hotkey devices, virtual keyboards) also report layouts and would make the
  // bar lie, so read the main keyboard's state rather than trusting whichever event came last.
  if (const auto main = readMainKeyboard(); main.has_value()) {
    m_mainKeyboardName = main->name;
    if (!main->keymap.empty()) {
      m_currentLayoutName = main->keymap;
      notifyChanged();
      return;
    }
  }
  const std::string_view keyboardName = data.substr(0, comma);
  const std::string_view layoutName = data.substr(comma + 1);
  if (!m_mainKeyboardName.empty() && keyboardName != m_mainKeyboardName) {
    return;
  }

  m_currentLayoutName = std::string(layoutName);
  notifyChanged();
}
