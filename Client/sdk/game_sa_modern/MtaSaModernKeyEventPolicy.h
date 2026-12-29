#pragma once

#include <cstdint>

/*
 * Pure policy for the GTA_CONTROL branch of CKeyBinds::ProcessKeyStroke.
 * The caller supplies already-evaluated GUI, cursor and key-hook flags.
 */
struct MtaSaModernKeyEventPolicy
{
    struct Context
    {
        bool allowed = true;
        bool keyDown = false;
        bool menuVisible = false;
        bool guiInputVisible = false;
        bool ignoredByGui = false;
        bool cursorForcedVisible = false;
        bool cursorControlsToggled = false;
        bool mouseWheel = false;
        bool zoomControl = false;
    };

    // Mirrors the legacy GTA_CONTROL gate. Key-up passes GUI/cursor capture
    // so held controls can be released. Mouse-wheel zoom never enters pad state.
    static bool ShouldApplyGtaControlEvent(const Context& context) noexcept
    {
        if (!context.allowed)
            return false;
        if (context.mouseWheel && context.zoomControl)
            return false;
        if (!context.keyDown)
            return true;
        if (context.menuVisible || (context.guiInputVisible && !context.ignoredByGui))
            return false;
        if (context.cursorForcedVisible && context.cursorControlsToggled)
            return false;
        return true;
    }

    // ProcessKeyStroke clears all logical GTA control states only on the
    // transition into forced-cursor mode, and only when cursor controls are on.
    static bool ShouldClearControlsOnCursorTransition(
        bool wasForcedVisible,
        bool isForcedVisible,
        bool cursorControlsToggled) noexcept
    {
        return !wasForcedVisible && isForcedVisible && cursorControlsToggled;
    }

    // Legacy TriggerKeyStrokeHandler classifies F1-F12 and mouse buttons as
    // non-console-input keys. Values are Win32 virtual-key codes.
    static bool IsConsoleInputKey(uint32_t virtualKey) noexcept
    {
        constexpr uint32_t VK_LBUTTON_VALUE = 0x01;
        constexpr uint32_t VK_MBUTTON_VALUE = 0x04;
        constexpr uint32_t VK_F1_VALUE = 0x70;
        constexpr uint32_t VK_F12_VALUE = 0x7B;
        return !((virtualKey >= VK_F1_VALUE && virtualKey <= VK_F12_VALUE) ||
                 (virtualKey <= VK_MBUTTON_VALUE));
    }
};
