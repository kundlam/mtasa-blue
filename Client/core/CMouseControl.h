/*****************************************************************************
 *
 *  PROJECT:     Multi Theft Auto v1.0
 *  LICENSE:     See LICENSE in the top level directory
 *  FILE:        core/CMouseControl.h
 *  PURPOSE:     Simulates the 'Fly with mouse' and 'Steer with mouse' controls
 *
 *  Multi Theft Auto is available from https://www.multitheftauto.com/
 *
 *****************************************************************************/

#if !defined(MTA_SAMODERN_CORE_INPUT)
#include <game/CPad.h>
#endif

#pragma once

enum MouseControlVehicleType
{
    TYPE_CAR = 0,
    TYPE_BIKE,
    TYPE_PLANE,
    TYPE_NONE,
};

class CMouseControl
{
public:
    CMouseControl();
    ~CMouseControl();

    void Reset();
    bool ProcessMouseMove(UINT uMsg, WPARAM wParam, LPARAM lParam);
#if !defined(MTA_SAMODERN_CORE_INPUT)
    void ApplyAxes(CControllerState& cs);
#endif

protected:
    short m_usLeftStickX;
    short m_usLeftStickY;
};
