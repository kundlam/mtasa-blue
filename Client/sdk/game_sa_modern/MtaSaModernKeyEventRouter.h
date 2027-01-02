#pragma once

#include "MtaSaModernInputController.h"

#include <cstddef>
#include <cstdint>

/*
 * Maps physical key tokens to configured GTA control bindings and routes one
 * key transition to every matching active binding.
 *
 * A key token is an opaque, stable identifier supplied by the Core adapter.
 * For CKeyBinds this should be derived from the SBindableKey identity (or a
 * collision-free index), not from a raw pointer passed across the DLL ABI.
 *
 * GUI-ignore is a property of the bindable key itself in legacy CKeyBinds;
 * registrations sharing a key token must therefore agree on that property.
 * All methods are game-thread-only. This router never dispatches commands,
 * functions, Lua callbacks, or web input.
 */
class MtaSaModernKeyEventRouter
{
public:
    static constexpr std::size_t MAX_BINDINGS =
        MtaSaModernControlBindingState::MAX_BINDINGS;
    static constexpr uint32_t INVALID_KEY_TOKEN = UINT32_MAX;

    explicit MtaSaModernKeyEventRouter(
        MtaSaModernInputController* controller = nullptr) noexcept
        : m_controller(controller)
    {
    }

    MtaSaModernKeyEventRouter(const MtaSaModernKeyEventRouter&) = delete;
    MtaSaModernKeyEventRouter& operator=(const MtaSaModernKeyEventRouter&) = delete;
    MtaSaModernKeyEventRouter(MtaSaModernKeyEventRouter&&) = delete;
    MtaSaModernKeyEventRouter& operator=(MtaSaModernKeyEventRouter&&) = delete;

    bool Attach(MtaSaModernInputController* controller) noexcept
    {
        if (m_bindingCount != 0)
            return false;
        m_controller = controller;
        return controller != nullptr;
    }

    bool RegisterBinding(
        uint32_t bindingId,
        uint32_t keyToken,
        uint32_t control,
        bool keyIgnoredByGui = false,
        bool active = true) noexcept
    {
        if (!m_controller || bindingId == MtaSaModernControlBindingState::INVALID_BINDING ||
            keyToken == INVALID_KEY_TOKEN ||
            control >= MtaSaModernControlComposer::CONTROL_COUNT)
            return false;

        Entry* existing = Find(bindingId);
        if (existing)
        {
            return existing->keyToken == keyToken &&
                   existing->control == control &&
                   existing->keyIgnoredByGui == keyIgnoredByGui &&
                   existing->active == active;
        }

        // All bindings attached to the same SBindableKey share bIgnoredByGUI.
        for (const Entry& entry : m_entries)
        {
            if (entry.occupied && entry.keyToken == keyToken &&
                entry.keyIgnoredByGui != keyIgnoredByGui)
                return false;
        }

        Entry* freeEntry = nullptr;
        for (Entry& entry : m_entries)
        {
            if (!entry.occupied)
            {
                freeEntry = &entry;
                break;
            }
        }
        if (!freeEntry)
            return false;

        if (!m_controller->BindControl(bindingId, control))
            return false;
        if (!m_controller->SetBindingEnabled(bindingId, active))
        {
            m_controller->UnbindControl(bindingId);
            return false;
        }

        freeEntry->bindingId = bindingId;
        freeEntry->keyToken = keyToken;
        freeEntry->control = control;
        freeEntry->keyIgnoredByGui = keyIgnoredByGui;
        freeEntry->active = active;
        freeEntry->occupied = true;
        ++m_bindingCount;
        return true;
    }

    bool UnregisterBinding(uint32_t bindingId) noexcept
    {
        Entry* entry = Find(bindingId);
        if (!entry || !m_controller)
            return false;
        if (!m_controller->UnbindControl(bindingId))
            return false;
        *entry = {};
        --m_bindingCount;
        return true;
    }

    bool SetBindingActive(uint32_t bindingId, bool active) noexcept
    {
        Entry* entry = Find(bindingId);
        if (!entry || !m_controller ||
            !m_controller->SetBindingEnabled(bindingId, active))
            return false;
        entry->active = active;
        return true;
    }

    bool ProcessKeyEvent(
        uint32_t keyToken,
        bool keyDown,
        const MtaSaModernKeyEventPolicy::Context& baseContext,
        std::size_t* processedCount = nullptr) noexcept
    {
        if (processedCount)
            *processedCount = 0;
        if (!m_controller || keyToken == INVALID_KEY_TOKEN)
            return false;

        if (baseContext.mouseWheel)
            m_controller->NotifyMouseWheelEvent();

        std::size_t processed = 0;
        for (const Entry& entry : m_entries)
        {
            if (!entry.occupied || !entry.active || entry.keyToken != keyToken)
                continue;

            MtaSaModernKeyEventPolicy::Context context = baseContext;
            context.ignoredByGui = entry.keyIgnoredByGui;
            if (m_controller->ApplyBindingKeyEvent(
                    entry.bindingId, keyDown, context))
                ++processed;
        }

        if (processedCount)
            *processedCount = processed;
        return processed != 0;
    }

    bool SetBindingPressed(uint32_t bindingId, bool pressed) noexcept
    {
        return m_controller && m_controller->SetBindingPressed(bindingId, pressed);
    }

    bool SetControlState(uint32_t control, bool pressed) noexcept
    {
        return m_controller && m_controller->SetControlState(control, pressed);
    }

    bool HandleCursorVisibilityTransition(
        bool wasForcedVisible,
        bool isForcedVisible,
        bool cursorControlsToggled) noexcept
    {
        return m_controller && m_controller->HandleCursorVisibilityTransition(
            wasForcedVisible, isForcedVisible, cursorControlsToggled);
    }

    bool SetGameplayControlEnabled(uint32_t control, bool enabled) noexcept
    {
        return m_controller && m_controller->SetGameplayControlEnabled(control, enabled);
    }

    void SetAllGameplayControlsEnabled(bool enabled) noexcept
    {
        if (m_controller)
            m_controller->SetAllGameplayControlsEnabled(enabled);
    }

    void OnLoseFocus() noexcept
    {
        if (m_controller)
            m_controller->ResetControls();
    }

    void SetAllBindingsActive(bool active) noexcept
    {
        if (!m_controller)
            return;
        for (Entry& entry : m_entries)
        {
            if (!entry.occupied)
                continue;
            if (m_controller->SetBindingEnabled(entry.bindingId, active))
                entry.active = active;
        }
    }

    void Clear() noexcept
    {
        if (m_controller)
        {
            for (Entry& entry : m_entries)
            {
                if (entry.occupied)
                    m_controller->UnbindControl(entry.bindingId);
            }
        }
        for (Entry& entry : m_entries)
            entry = {};
        m_bindingCount = 0;
    }

    std::size_t GetBindingCount() const noexcept { return m_bindingCount; }

private:
    struct Entry
    {
        uint32_t bindingId = MtaSaModernControlBindingState::INVALID_BINDING;
        uint32_t keyToken = INVALID_KEY_TOKEN;
        uint32_t control = 0;
        bool keyIgnoredByGui = false;
        bool active = false;
        bool occupied = false;
    };

    Entry* Find(uint32_t bindingId) noexcept
    {
        for (Entry& entry : m_entries)
        {
            if (entry.occupied && entry.bindingId == bindingId)
                return &entry;
        }
        return nullptr;
    }

    Entry m_entries[MAX_BINDINGS]{};
    MtaSaModernInputController* m_controller = nullptr;
    std::size_t m_bindingCount = 0;
};
