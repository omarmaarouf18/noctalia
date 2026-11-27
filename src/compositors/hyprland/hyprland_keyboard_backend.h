#pragma once

#include "compositors/keyboard_backend.h"
#include "hyprland_event_handler.h"

#include <functional>
#include <nlohmann/json.hpp>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

class HyprlandKeyboardBackend : public compositors::hyprland::HyprlandEventHandler {
public:
  using ChangeCallback = std::function<void()>;

  explicit HyprlandKeyboardBackend(compositors::hyprland::HyprlandRuntime& runtime);
  ~HyprlandKeyboardBackend() override;

  HyprlandKeyboardBackend(const HyprlandKeyboardBackend&) = delete;
  HyprlandKeyboardBackend& operator=(const HyprlandKeyboardBackend&) = delete;

  bool isAvailable() const noexcept;
  bool cycleLayout() const;
  std::optional<KeyboardLayoutState> layoutState() const;
  std::optional<std::string> currentLayoutName() const;

  void setChangeCallback(ChangeCallback callback);
  void cleanup();
  void notifyCleanup() override;
  void notifyChanged() override;

private:
  void handleEvent(std::string_view event, std::string_view data) override;
  // Reads the main keyboard's name, active layout and layout count from `hyprctl devices`.
  struct MainKeyboard {
    std::string name;
    std::string keymap;
    int index = 0;
    int count = 1;
  };
  std::optional<MainKeyboard> readMainKeyboard() const;

  // Mutable: filled lazily from const queries the first time they need it.
  mutable std::string m_currentLayoutName;
  mutable std::string m_mainKeyboardName;
  ChangeCallback m_changeCallback;
};
