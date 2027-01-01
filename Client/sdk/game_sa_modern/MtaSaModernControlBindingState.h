#pragma once

#include "MtaSaModernControlComposer.h"

#include <cstddef>
#include <cstdint>

/*
 * Engine-independent key-bind state tracker.
 *
 * A logical GTA control is active while at least one enabled binding assigned
 * to it is pressed. Binding IDs identify individual configured binds, not keys:
 * two binds may use the same physical key or target the same control.
 *
 * All methods are intended for the game/input thread. The fixed capacity keeps
 * this small component allocation-free and deterministic.
 */
class MtaSaModernControlBindingState
{
public:
    MtaSaModernControlBindingState() noexcept
    {
        for (bool& enabled : m_controlEnabled)
            enabled = true;
    }

    static constexpr std::size_t MAX_BINDINGS = 256;
    static constexpr uint32_t INVALID_BINDING = UINT32_MAX;

    bool Bind(uint32_t bindingId, uint32_t control) noexcept
    {
        if (bindingId == INVALID_BINDING ||
            control >= MtaSaModernControlComposer::CONTROL_COUNT)
            return false;

        Binding* existing = Find(bindingId);
        if (existing)
            return existing->control == control;

        for (Binding& binding : m_bindings)
        {
            if (!binding.occupied)
            {
                binding.bindingId = bindingId;
                binding.control = control;
                binding.pressed = false;
                binding.suppressedUntilFrameEnd = false;
                binding.enabled = true;
                binding.occupied = true;
                ++m_bindingCount;
                return true;
            }
        }
        return false;
    }

    bool Unbind(uint32_t bindingId) noexcept
    {
        Binding* binding = Find(bindingId);
        if (!binding)
            return false;
        *binding = {};
        --m_bindingCount;
        return true;
    }

    bool GetControl(uint32_t bindingId, uint32_t& controlOut) const noexcept
    {
        for (const Binding& binding : m_bindings)
        {
            if (binding.occupied && binding.bindingId == bindingId)
            {
                controlOut = binding.control;
                return true;
            }
        }
        return false;
    }

    bool SetPressed(uint32_t bindingId, bool pressed) noexcept
    {
        Binding* binding = Find(bindingId);
        if (!binding)
            return false;
        binding->pressed = pressed;
        binding->suppressedUntilFrameEnd = false;
        return true;
    }

    bool SetTransientPressed(uint32_t bindingId) noexcept
    {
        Binding* binding = Find(bindingId);
        if (!binding)
            return false;
        binding->pressed = true;
        binding->suppressedUntilFrameEnd = true;
        return true;
    }

    void ReleaseTransientBindings() noexcept
    {
        for (Binding& binding : m_bindings)
        {
            if (binding.occupied && binding.suppressedUntilFrameEnd)
            {
                binding.pressed = false;
                binding.suppressedUntilFrameEnd = false;
            }
        }
    }

    bool SetEnabled(uint32_t bindingId, bool enabled) noexcept
    {
        Binding* binding = Find(bindingId);
        if (!binding)
            return false;
        binding->enabled = enabled;
        return true;
    }

    bool SetControlEnabled(uint32_t control, bool enabled) noexcept
    {
        if (control >= MtaSaModernControlComposer::CONTROL_COUNT)
            return false;
        m_controlEnabled[control] = enabled;
        return true;
    }

    void SetAllControlsEnabled(bool enabled) noexcept
    {
        for (bool& controlEnabled : m_controlEnabled)
            controlEnabled = enabled;
    }

    void SetAllEnabled(bool enabled) noexcept
    {
        for (Binding& binding : m_bindings)
        {
            if (binding.occupied)
                binding.enabled = enabled;
        }
    }

    bool ResetControlState(uint32_t control) noexcept
    {
        if (control >= MtaSaModernControlComposer::CONTROL_COUNT)
            return false;
        for (Binding& binding : m_bindings)
        {
            if (binding.occupied && binding.control == control)
            {
                binding.pressed = false;
                binding.suppressedUntilFrameEnd = false;
            }
        }
        return true;
    }

    void ResetPressedStates() noexcept
    {
        for (Binding& binding : m_bindings)
        {
            if (binding.occupied)
            {
                binding.pressed = false;
                binding.suppressedUntilFrameEnd = false;
            }
        }
    }

    void Clear() noexcept
    {
        for (Binding& binding : m_bindings)
            binding = {};
        m_bindingCount = 0;
    }

    bool GetControlState(uint32_t control, bool& pressedOut) const noexcept
    {
        if (control >= MtaSaModernControlComposer::CONTROL_COUNT)
            return false;

        pressedOut = false;
        if (!m_controlEnabled[control])
            return true;
        for (const Binding& binding : m_bindings)
        {
            if (binding.occupied && binding.enabled &&
                binding.control == control && binding.pressed &&
                !binding.suppressedUntilFrameEnd)
            {
                pressedOut = true;
                break;
            }
        }
        return true;
    }

    void MergeInto(bool (&controls)[MtaSaModernControlComposer::CONTROL_COUNT]) const noexcept
    {
        // The control-level enabled flag gates every producer, including
        // already-aggregated logical states supplied by the Core.
        for (std::size_t i = 0; i < MtaSaModernControlComposer::CONTROL_COUNT; ++i)
        {
            if (!m_controlEnabled[i])
                controls[i] = false;
        }

        for (const Binding& binding : m_bindings)
        {
            if (binding.occupied && binding.enabled && binding.pressed &&
                !binding.suppressedUntilFrameEnd && m_controlEnabled[binding.control])
                controls[binding.control] = true;
        }
    }

    std::size_t GetBindingCount() const noexcept { return m_bindingCount; }

private:
    struct Binding
    {
        uint32_t bindingId = INVALID_BINDING;
        uint32_t control = 0;
        bool pressed = false;
        bool suppressedUntilFrameEnd = false;
        bool enabled = false;
        bool occupied = false;
    };

    Binding* Find(uint32_t bindingId) noexcept
    {
        for (Binding& binding : m_bindings)
        {
            if (binding.occupied && binding.bindingId == bindingId)
                return &binding;
        }
        return nullptr;
    }

    Binding m_bindings[MAX_BINDINGS]{};
    bool m_controlEnabled[MtaSaModernControlComposer::CONTROL_COUNT]{};
    std::size_t m_bindingCount = 0;
};
