project "Game SA Modern Bridge SDK"
	language "C++"
	kind "StaticLib"
	targetname "game_sa_modern_bridge"
	targetdir(buildpath("mta"))

	vpaths {
		["Headers/*"] = { "*.h", "*.hpp" },
		["Sources/*"] = { "*.cpp" },
		["*"] = "premake5.lua"
	}

	files {
		"premake5.lua",
		"MtaSaModernApi.h",
		"MtaSaModernApiClient.h",
		"MtaSaModernApiClient.cpp",
		"MtaSaModernGameApi.h",
		"MtaSaModernGameApi.cpp",
		"MtaSaModernGameSession.h",
		"MtaSaModernGameSession.cpp",
		"MtaSaModernGameModuleApi.h",
		"MtaSaModernGameModuleClient.h",
		"MtaSaModernGameModuleClient.cpp",
		"MtaSaModernPadAdapter.h",
		"MtaSaModernPadAdapter.cpp",
		"MtaSaModernInputBridge.h",
		"MtaSaModernControlComposer.h",
		"MtaSaModernLocalPlayerContext.h",
		"MtaSaModernControlState.h",
		"MtaSaModernControlBindingState.h",
		"MtaSaModernKeyEventPolicy.h",
		"MtaSaModernKeyEventRouter.h",
		"MtaSaModernCoreKeyBindAdapter.h",
		"MtaSaModernInputController.h",
		"MtaSaModernInputBridge.cpp"
	}

	includedirs {
		"."
	}

	filter "platforms:not x64"
		flags { "ExcludeFromBuild" }

	filter "system:not windows"
		flags { "ExcludeFromBuild" }

	filter {}
