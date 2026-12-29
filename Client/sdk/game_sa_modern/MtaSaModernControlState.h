#pragma once

#include "MtaSaModernControlComposer.h"

#include <cstddef>

/*
 * Storage boundary for the 44 logical GTA controls consumed by the modern
 * composer. Input/event code updates this object; the frame callback takes
 * an immutable copy before composing the controller snapshot.
 */
class MtaSaModernControlState
{
public:
    bool Set(uint32_t control, bool pressed) noexcept
    {
        if (control >= MtaSaModernControlComposer::CONTROL_COUNT)
            return false;
        m_controls[control] = pressed;
        return true;
    }

    bool Get(uint32_t control, bool& pressedOut) const noexcept
    {
        if (control >= MtaSaModernControlComposer::CONTROL_COUNT)
            return false;
        pressedOut = m_controls[control];
        return true;
    }

    void Reset() noexcept
    {
        for (bool& pressed : m_controls)
            pressed = false;
    }

    void CopyTo(bool (&controlsOut)[MtaSaModernControlComposer::CONTROL_COUNT]) const noexcept
    {
        for (std::size_t i = 0; i < MtaSaModernControlComposer::CONTROL_COUNT; ++i)
            controlsOut[i] = m_controls[i];
    }

private:
    bool m_controls[MtaSaModernControlComposer::CONTROL_COUNT]{};
};
