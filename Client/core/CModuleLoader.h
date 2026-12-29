/*****************************************************************************
 *
 *  PROJECT:     Multi Theft Auto v1.0
 *  LICENSE:     See LICENSE in the top level directory
 *  FILE:        core/CModuleLoader.h
 *  PURPOSE:     Header file for module loader class
 *
 *  Multi Theft Auto is available from https://www.multitheftauto.com/
 *
 *****************************************************************************/

#pragma once

#include <windows.h>
#include <string>

class CModuleLoader
{
public:
    CModuleLoader(const std::string& ModuleName);
    CModuleLoader();
    ~CModuleLoader();

    bool LoadModule(const std::string& ModuleName);
    void UnloadModule();
    // Relinquish ownership without unloading code that may still have callbacks.
    void AbandonModule();

    bool           IsOk() const { return m_bStatus; }
    HMODULE        GetModuleHandle() const { return m_hLoadedModule; }
    const SString& GetLastErrorMessage() const;

    PVOID GetFunctionPointer(const std::string& FunctionName);

private:
    HMODULE m_hLoadedModule;
    bool    m_bStatus;
    SString m_strLastError;
};
