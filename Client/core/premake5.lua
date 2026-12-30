project "Client Core"
	language "C++"
	kind "SharedLib"
	targetname "core"
	targetdir(buildpath("mta"))
	clangtidy "On"

	-- Disable MSVC incremental linking for Debug.
	filter "configurations:Debug"
		flags { "NoIncrementalLink" }
	filter {}

	filter "system:windows"
		includedirs { "../../vendor/sparsehash/src/windows" }
		buildoptions { "-Zm130" }

	filter {}
		includedirs {
			"../../Shared/sdk",
			".",
			"../sdk",
			"../../vendor/cegui-0.4.0-custom/include",
			"../../vendor/tinygettext",
			"../../vendor/zlib",
			"../../vendor/jpeg-9f",
			"../../vendor/pthreads/include",
			"../../vendor/sparsehash/src/",
			"../../vendor/detours/4.0.1/src",
			"../../vendor/discord-rpc/discord/include",
		}

	pchheader "StdInc.h"
	pchsource "StdInc.cpp"

	filter { "files:FastFailCrashHandler/WerCrashHandler.cpp" }
		flags { "NoPCH" }

	filter {}

	-- The x64 Core consumes the versioned sa_modern module API through this
	-- SDK. Legacy CGame and multiplayer paths are guarded in modern mode;
	-- the x64 target remains under build and runtime validation.
	filter "platforms:x64"
		includedirs { "../sdk/game_sa_modern" }
		links { "game_sa_modern_bridge" }
		defines { "MTA_SAMODERN_CORE_INPUT" }
	filter {}

	vpaths {
		["Headers/*"] = {"**.h", "**.hpp"},
		["Sources/*"] = "**.cpp",
		["Resources/*"] = {"**.rc", "../launch/resource/mtaicon.ico"},
		["*"] = "premake5.lua"
	}

	links { "detours" }

	files {
		"premake5.lua",
		"../launch/resource/mtaicon.ico",
		"core.rc",
		"**.h",
		"**.hpp",
		"**.cpp"
	}

	links {
		"ws2_32", "d3dx9", "Userenv", "DbgHelp", "xinput", "Imagehlp", "dxguid", "dinput8",
		"strmiids",	"odbc32", "odbccp32", "shlwapi", "winmm", "gdi32", "Imm32", "Psapi", "dwmapi",
		"pthread", "libpng", "jpeg", "zlib", "tinygettext", "discord-rpc", "wintrust", "crypt32",
		"bcrypt",
	}

	defines {
		"INITGUID",
		"PNG_SETJMP_NOT_SUPPORTED",
	}

	prebuildcommands {
		"%[%{!wks.location}/../utils/gen_language_list.exe] %[%{!wks.location}/../Shared/data/MTA San Andreas/MTA/locale] %[languages.generated.h]"
	}

	-- The modern x64 Core no longer loads the retail x86 game or multiplayer
	-- modules. Keep non-Windows targets excluded; x86 remains the legacy path.
	filter "system:not windows"
		flags { "ExcludeFromBuild" }
