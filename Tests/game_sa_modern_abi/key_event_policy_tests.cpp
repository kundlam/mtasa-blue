#include "MtaSaModernKeyEventPolicy.h"

int main()
{
    using Policy = MtaSaModernKeyEventPolicy;
    Policy::Context context{};

    context.keyDown = true;
    if (!Policy::ShouldApplyGtaControlEvent(context))
        return 1;
    context.keyDown = false;
    if (!Policy::ShouldApplyGtaControlEvent(context))
        return 2;

    context.allowed = false;
    if (Policy::ShouldApplyGtaControlEvent(context))
        return 3;
    context.allowed = true;

    context.keyDown = true;
    context.guiInputVisible = true;
    if (Policy::ShouldApplyGtaControlEvent(context))
        return 4;
    context.ignoredByGui = true;
    if (!Policy::ShouldApplyGtaControlEvent(context))
        return 5;
    context.guiInputVisible = false;
    context.menuVisible = true;
    if (Policy::ShouldApplyGtaControlEvent(context))
        return 13;
    context.menuVisible = false;

    context.keyDown = false;
    context.ignoredByGui = false;
    if (!Policy::ShouldApplyGtaControlEvent(context))
        return 6;

    context.keyDown = true;
    context.cursorForcedVisible = true;
    context.cursorControlsToggled = true;
    if (Policy::ShouldApplyGtaControlEvent(context))
        return 7;
    context.keyDown = false;
    if (!Policy::ShouldApplyGtaControlEvent(context))
        return 8;

    context.keyDown = true;
    context.cursorControlsToggled = false;
    if (!Policy::ShouldApplyGtaControlEvent(context))
        return 9;

    context.cursorForcedVisible = false;
    context.mouseWheel = true;
    context.zoomControl = true;
    // The policy permits the key event; the input controller marks wheel zoom
    // transient so it does not contribute to the sampled pad snapshot.
    if (!Policy::ShouldApplyGtaControlEvent(context))
        return 10;
    context.zoomControl = false;
    if (!Policy::ShouldApplyGtaControlEvent(context))
        return 11;

    if (!Policy::ShouldClearControlsOnCursorTransition(false, true, true) ||
        Policy::ShouldClearControlsOnCursorTransition(true, true, true) ||
        Policy::ShouldClearControlsOnCursorTransition(false, true, false) ||
        Policy::ShouldClearControlsOnCursorTransition(false, false, true))
        return 14;

    if (Policy::IsConsoleInputKey(0x70) ||
        Policy::IsConsoleInputKey(0x7B) ||
        Policy::IsConsoleInputKey(0x01) ||
        Policy::IsConsoleInputKey(0x04) ||
        !Policy::IsConsoleInputKey(0x41))
        return 12;

    return 0;
}
