project "Loader"
	language "C++"
	kind "SharedLib"
	targetname "loader"
	targetdir(buildpath("mta"))
	disablewarnings {
		"4996", -- use of symbol with __declspec(deprecated)
	}
	clangtidy "On"

	includedirs {
		"../../Shared/sdk",
		"../sdk",
		"../../vendor",
		"../../vendor/detours/4.0.1/src",
	}

	links {
		"unrar", "d3d9",
		"detours", "Imagehlp",
		"DbgHelp", "Psapi",
		"cryptopp",
	}

	filter "architecture:x86"
		links { "../../vendor/nvapi/x86/nvapi.lib" }

	filter "architecture:x64"
		links { "../../vendor/nvapi/amd64/nvapi64.lib" }

	filter {}

	pchheader "StdInc.h"
	pchsource "StdInc.cpp"
	forceincludes { "StdInc.h" }

	vpaths {
		["Headers/*"] = "**.h",
		["Sources"] = "*.c",
		["Resources/*"] = {"*.rc", "**.bmp"},
		["*"] = "premake5.lua"
	}

	files {
		"premake5.lua",
		"*.h",
		"*.cpp",
		"../core/FastFailCrashHandler/WerCrashHandler.h",
		"../core/FastFailCrashHandler/WerCrashHandler.cpp"
	}

	filter "system:windows"
		files {
			"loader.rc",
			"resource/splash.bmp"
		}

	filter "system:not windows"
		flags { "ExcludeFromBuild" }
