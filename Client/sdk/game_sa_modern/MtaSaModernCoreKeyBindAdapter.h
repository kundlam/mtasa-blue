#pragma once

#include "MtaSaModernKeyEventRouter.h"

#include <cstddef>
#include <cstdint>

/*
 * Core-side lifetime adapter for CGTAControlBind objects.
 *
 * The Core passes each live bind's address as an identity token. The address
 * is used only inside this process to locate its generated 32-bit binding ID;
 * it is never passed into the game-module ABI. The stable numeric ID is what
 * the modern input controller stores.
 *
 * The Core adapter must provide a stable key-table token and the current
 * g_bcControls[] logical index when registering a bind. It must unregister
 * before deleting a bind. All methods are game-thread-only.
 */
class MtaSaModernCoreKeyBindAdapter
{
public:
    static constexpr std::size_t MAX_BINDINGS = MtaSaModernKeyEventRouter::MAX_BINDINGS;

    explicit MtaSaModernCoreKeyBindAdapter(
        MtaSaModernInputController* controller = nullptr) noexcept
        : m_router(controller)
    {
    }

    MtaSaModernCoreKeyBindAdapter(const MtaSaModernCoreKeyBindAdapter&) = delete;
    MtaSaModernCoreKeyBindAdapter& operator=(const MtaSaModernCoreKeyBindAdapter&) = delete;
    MtaSaModernCoreKeyBindAdapter(MtaSaModernCoreKeyBindAdapter&&) = delete;
    MtaSaModernCoreKeyBindAdapter& operator=(MtaSaModernCoreKeyBindAdapter&&) = delete;

    bool Attach(MtaSaModernInputController* controller) noexcept
    {
        if (m_bindingCount != 0)
            return false;
        return m_router.Attach(controller);
    }

    bool RegisterBind(
        const void* bindIdentity,
        uint32_t keyToken,
        uint32_t control,
        bool keyIgnoredByGui = false,
        bool active = true) noexcept
    {
        if (!bindIdentity)
            return false;

        Entry* existing = FindByIdentity(bindIdentity);
        if (existing)
        {
            return existing->keyToken == keyToken &&
                   existing->control == control &&
                   existing->keyIgnoredByGui == keyIgnoredByGui &&
                   existing->active == active;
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

        const uint32_t bindingId = AllocateBindingId();
        if (bindingId == MtaSaModernControlBindingState::INVALID_BINDING)
            return false;

        if (!m_router.RegisterBinding(
                bindingId, keyToken, control, keyIgnoredByGui, active))
            return false;

        freeEntry->bindIdentity = bindIdentity;
        freeEntry->bindingId = bindingId;
        freeEntry->keyToken = keyToken;
        freeEntry->control = control;
        freeEntry->keyIgnoredByGui = keyIgnoredByGui;
        freeEntry->active = active;
        freeEntry->occupied = true;
        ++m_bindingCount;
        return true;
    }

    bool UnregisterBind(const void* bindIdentity) noexcept
    {
        Entry* entry = FindByIdentity(bindIdentity);
        if (!entry || !m_router.UnregisterBinding(entry->bindingId))
            return false;
        *entry = {};
        --m_bindingCount;
        return true;
    }

    bool SetBindActive(const void* bindIdentity, bool active) noexcept
    {
        Entry* entry = FindByIdentity(bindIdentity);
        if (!entry || !m_router.SetBindingActive(entry->bindingId, active))
            return false;
        entry->active = active;
        return true;
    }

    bool GetBindingId(const void* bindIdentity, uint32_t& bindingIdOut) const noexcept
    {
        for (const Entry& entry : m_entries)
        {
            if (entry.occupied && entry.bindIdentity == bindIdentity)
            {
                bindingIdOut = entry.bindingId;
                return true;
            }
        }
        return false;
    }

    bool ProcessKeyEvent(
        uint32_t keyToken,
        bool keyDown,
        const MtaSaModernKeyEventPolicy::Context& context,
        std::size_t* processedCount = nullptr) noexcept
    {
        return m_router.ProcessKeyEvent(keyToken, keyDown, context, processedCount);
    }

    bool SetBindPressed(const void* bindIdentity, bool pressed) noexcept
    {
        Entry* entry = FindByIdentity(bindIdentity);
        return entry && m_router.SetBindingPressed(entry->bindingId, pressed);
    }

    bool SetControlState(uint32_t control, bool pressed) noexcept
    {
        return m_router.SetControlState(control, pressed);
    }

    bool HandleCursorVisibilityTransition(
        bool wasForcedVisible,
        bool isForcedVisible,
        bool cursorControlsToggled) noexcept
    {
        return m_router.HandleCursorVisibilityTransition(
            wasForcedVisible, isForcedVisible, cursorControlsToggled);
    }

    bool SetGameplayControlEnabled(uint32_t control, bool enabled) noexcept
    {
        return m_router.SetGameplayControlEnabled(control, enabled);
    }

    void SetAllGameplayControlsEnabled(bool enabled) noexcept
    {
        m_router.SetAllGameplayControlsEnabled(enabled);
    }

    void OnLoseFocus() noexcept
    {
        m_router.OnLoseFocus();
    }

    void SetAllBindsActive(bool active) noexcept
    {
        m_router.SetAllBindingsActive(active);
        for (Entry& entry : m_entries)
        {
            if (entry.occupied)
                entry.active = active;
        }
    }

    void Clear() noexcept
    {
        m_router.Clear();
        for (Entry& entry : m_entries)
            entry = {};
        m_bindingCount = 0;
    }

    std::size_t GetBindingCount() const noexcept { return m_bindingCount; }

private:
    struct Entry
    {
        const void* bindIdentity = nullptr;
        uint32_t bindingId = MtaSaModernControlBindingState::INVALID_BINDING;
        uint32_t keyToken = MtaSaModernKeyEventRouter::INVALID_KEY_TOKEN;
        uint32_t control = 0;
        bool keyIgnoredByGui = false;
        bool active = false;
        bool occupied = false;
    };

    Entry* FindByIdentity(const void* bindIdentity) noexcept
    {
        for (Entry& entry : m_entries)
        {
            if (entry.occupied && entry.bindIdentity == bindIdentity)
                return &entry;
        }
        return nullptr;
    }

    uint32_t AllocateBindingId() noexcept
    {
        for (std::size_t attempt = 0; attempt <= MAX_BINDINGS; ++attempt)
        {
            uint32_t candidate = m_nextBindingId++;
            if (m_nextBindingId == 0 ||
                m_nextBindingId == MtaSaModernControlBindingState::INVALID_BINDING)
                m_nextBindingId = 1;

            if (candidate == 0 ||
                candidate == MtaSaModernControlBindingState::INVALID_BINDING)
                continue;

            bool inUse = false;
            for (const Entry& entry : m_entries)
            {
                if (entry.occupied && entry.bindingId == candidate)
                {
                    inUse = true;
                    break;
                }
            }
            if (!inUse)
                return candidate;
        }
        return MtaSaModernControlBindingState::INVALID_BINDING;
    }

    MtaSaModernKeyEventRouter m_router;
    Entry m_entries[MAX_BINDINGS]{};
    uint32_t m_nextBindingId = 1;
    std::size_t m_bindingCount = 0;
};
