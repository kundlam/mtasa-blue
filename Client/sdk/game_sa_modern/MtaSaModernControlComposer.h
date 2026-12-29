#pragma once

#include "MtaSaModernApi.h"

/*
 * Pure GTA-control to pad-state composition for the modern x64 backend.
 * No CGame, CPad, CPed, task-manager or controller-config objects are used.
 *
 * Control indices intentionally match g_bcControls[] in CKeyBinds.cpp.
 * The caller owns control-state collection and player-context acquisition.
 */
class MtaSaModernControlComposer
{
public:
    enum : uint32_t
    {
        CONTROL_COUNT = 44,
        CONTROL_FIRE = 0,
        CONTROL_NEXT_WEAPON = 1,
        CONTROL_PREVIOUS_WEAPON = 2,
        CONTROL_FORWARD = 3,
        CONTROL_BACKWARD = 4,
        CONTROL_LEFT = 5,
        CONTROL_RIGHT = 6,
        CONTROL_ZOOM_IN = 7,
        CONTROL_ZOOM_OUT = 8,
        CONTROL_ENTER_EXIT = 9,
        CONTROL_CHANGE_VIEW = 10,
        CONTROL_JUMP = 11,
        CONTROL_SPRINT = 12,
        CONTROL_LOOK_BEHIND = 13,
        CONTROL_CROUCH = 14,
        CONTROL_ACTION = 15,
        CONTROL_WALK = 16,
        CONTROL_VEHICLE_FIRE = 17,
        CONTROL_VEHICLE_SECONDARY_FIRE = 18,
        CONTROL_VEHICLE_LEFT = 19,
        CONTROL_VEHICLE_RIGHT = 20,
        CONTROL_VEHICLE_FORWARD = 21,
        CONTROL_VEHICLE_BACKWARD = 22,
        CONTROL_ACCELERATE = 23,
        CONTROL_REVERSE = 24,
        CONTROL_RADIO_NEXT = 25,
        CONTROL_RADIO_PREVIOUS = 26,
        CONTROL_RADIO_SKIP = 27,
        CONTROL_HORN = 28,
        CONTROL_SUBMISSION = 29,
        CONTROL_HANDBRAKE = 30,
        CONTROL_LOOK_LEFT = 31,
        CONTROL_LOOK_RIGHT = 32,
        CONTROL_LOOK_BEHIND_BOTH = 33,
        CONTROL_MOUSE_LOOK_LEFT = 35,
        CONTROL_MOUSE_LOOK_RIGHT = 36,
        CONTROL_MOUSE_LOOK_UP = 37,
        CONTROL_MOUSE_LOOK_DOWN = 38,
        CONTROL_AIM = 39,
        CONTROL_CONVERSATION_YES = 40,
        CONTROL_CONVERSATION_NO = 41,
        CONTROL_GROUP_FORWARD = 42,
        CONTROL_GROUP_BACKWARD = 43
    };

    struct Context
    {
        bool gameplayActive = false;
        bool hasLocalPlayer = false;
        uint32_t entityFlags = 0;
    };

    bool Compose(
        const bool (&controls)[CONTROL_COUNT],
        const Context& context,
        MtaSaModernControllerState& output) noexcept
    {
        if (!context.gameplayActive || !context.hasLocalPlayer)
            return false;

        output = {};
        if ((context.entityFlags & MTA_SAMODERN_ENTITY_FLAG_DEAD) != 0)
            return true;

        const bool inVehicle =
            (context.entityFlags & MTA_SAMODERN_ENTITY_FLAG_IN_VEHICLE) != 0;
        const bool detonator =
            (context.entityFlags & MTA_SAMODERN_ENTITY_FLAG_DETONATOR_EQUIPPED) != 0;
        const bool enteringVehicle =
            (context.entityFlags & MTA_SAMODERN_ENTITY_FLAG_ENTERING_VEHICLE) != 0;
        const bool aimingWeapon =
            (context.entityFlags & MTA_SAMODERN_ENTITY_FLAG_AIMING_GUN) != 0 &&
            controls[CONTROL_AIM];

        if (!m_hasVehicleState || inVehicle != m_wasInVehicle)
        {
            m_wasInVehicle = inVehicle;
            m_hasVehicleState = true;
            ResetOpposingDirectionHistory();
        }

        if (!inVehicle)
        {
            output.button_circle = controls[CONTROL_FIRE] && !detonator ? 255 : 0;
            if (aimingWeapon)
            {
                output.right_shoulder2 = controls[CONTROL_ZOOM_OUT] ? 255 : 0;
                output.left_shoulder2 = controls[CONTROL_ZOOM_IN] ? 255 : 0;
            }
            else
            {
                bool next = controls[CONTROL_NEXT_WEAPON];
                bool previous = controls[CONTROL_PREVIOUS_WEAPON];
                if (next && previous)
                    next = previous = false;
                output.right_shoulder2 = next ? 255 : 0;
                output.left_shoulder2 = previous ? 255 : 0;
            }

            output.left_stick_y = ResolveOpposing(
                controls[CONTROL_FORWARD], controls[CONTROL_BACKWARD],
                m_lastForward, m_lastBackward, m_moveForward, -128, 128);
            output.left_stick_x = ResolveOpposing(
                controls[CONTROL_LEFT], controls[CONTROL_RIGHT],
                m_lastLeft, m_lastRight, m_moveLeft, -128, 128);

            output.button_square = (!enteringVehicle && !aimingWeapon && controls[CONTROL_JUMP]) ? 255 : 0;
            output.button_cross = controls[CONTROL_SPRINT] ? 255 : 0;
            output.shock_button_r = controls[CONTROL_LOOK_BEHIND] ? 255 : 0;
            output.shock_button_l = controls[CONTROL_CROUCH] ? 255 : 0;
            output.left_shoulder1 = controls[CONTROL_ACTION] ? 255 : 0;
            output.ped_walk = controls[CONTROL_WALK] ? 255 : 0;
            output.right_shoulder1 = controls[CONTROL_AIM] ? 255 : 0;
            output.dpad_right = controls[CONTROL_CONVERSATION_YES] ? 255 : 0;
            output.dpad_left = controls[CONTROL_CONVERSATION_NO] ? 255 : 0;
            output.dpad_up = controls[CONTROL_GROUP_FORWARD] ? 255 : 0;
            output.dpad_down = controls[CONTROL_GROUP_BACKWARD] ? 255 : 0;
        }
        else
        {
            output.button_circle = controls[CONTROL_VEHICLE_FIRE] ? 255 : 0;
            output.left_shoulder1 = controls[CONTROL_VEHICLE_SECONDARY_FIRE] ? 255 : 0;
            output.left_stick_x = AxisPair(controls[CONTROL_VEHICLE_LEFT], controls[CONTROL_VEHICLE_RIGHT], -128, 128);
            output.left_stick_y = AxisPair(controls[CONTROL_VEHICLE_FORWARD], controls[CONTROL_VEHICLE_BACKWARD], -128, 128);
            output.button_cross = controls[CONTROL_ACCELERATE] ? 255 : 0;
            output.button_square = controls[CONTROL_REVERSE] ? 255 : 0;
            output.dpad_up = controls[CONTROL_RADIO_NEXT] ? 255 : 0;
            output.dpad_down = controls[CONTROL_RADIO_PREVIOUS] ? 255 : 0;
            output.radio_track_skip = controls[CONTROL_RADIO_SKIP] ? 255 : 0;
            output.shock_button_l = controls[CONTROL_HORN] ? 255 : 0;
            output.shock_button_r = controls[CONTROL_SUBMISSION] ? 255 : 0;
            output.right_shoulder1 = controls[CONTROL_HANDBRAKE] ? 255 : 0;
            output.left_shoulder2 = (controls[CONTROL_LOOK_LEFT] || controls[CONTROL_LOOK_BEHIND_BOTH]) ? 255 : 0;
            output.right_shoulder2 = (controls[CONTROL_LOOK_RIGHT] || controls[CONTROL_LOOK_BEHIND_BOTH]) ? 255 : 0;
            output.right_stick_x = AxisPair(controls[CONTROL_MOUSE_LOOK_LEFT], controls[CONTROL_MOUSE_LOOK_RIGHT], 128, -128);
            output.right_stick_y = AxisPair(controls[CONTROL_MOUSE_LOOK_UP], controls[CONTROL_MOUSE_LOOK_DOWN], 128, -128);
        }

        output.button_triangle = controls[CONTROL_ENTER_EXIT] ? 255 : 0;
        output.select = controls[CONTROL_CHANGE_VIEW] ? 255 : 0;
        return true;
    }

private:
    static int16_t AxisPair(bool negative, bool positive, int16_t negativeValue, int16_t positiveValue) noexcept
    {
        return negative == positive ? 0 : (negative ? negativeValue : positiveValue);
    }

    static int16_t ResolveOpposing(
        bool negative, bool positive, bool& lastNegative, bool& lastPositive,
        bool& preferNegative, int16_t negativeValue, int16_t positiveValue) noexcept
    {
        if (negative && !positive)
        {
            lastNegative = true;
            lastPositive = false;
        }
        else if (!negative && positive)
        {
            lastNegative = false;
            lastPositive = true;
        }

        if (!negative && !positive)
            return 0;
        if (negative && !positive)
            return negativeValue;
        if (!negative && positive)
            return positiveValue;

        if (!lastNegative && lastPositive)
            preferNegative = true;
        else if (lastNegative && !lastPositive)
            preferNegative = false;
        return preferNegative ? negativeValue : positiveValue;
    }

    void ResetOpposingDirectionHistory() noexcept
    {
        m_lastForward = m_lastBackward = false;
        m_lastLeft = m_lastRight = false;
        m_moveForward = m_moveLeft = false;
    }

    bool m_hasVehicleState = false;
    bool m_wasInVehicle = false;
    bool m_lastForward = false;
    bool m_lastBackward = false;
    bool m_lastLeft = false;
    bool m_lastRight = false;
    bool m_moveForward = false;
    bool m_moveLeft = false;
};
