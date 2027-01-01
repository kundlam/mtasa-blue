project "Game SA Modern"
	language "C++"
	kind "SharedLib"
	targetname "game_sa_modern"
	targetdir(buildpath("mta"))

	defines {
		"MTA_SAMODERN_GAME_MODULE_BUILD"
	}

	vpaths {
		["Headers/*"] = { "**.h", "**.hpp" },
		["Sources/*"] = "**.cpp",
		["*"] = "premake5.lua"
	}

	includedirs {
		"../sdk/game_sa_modern"
	}

	files {
		"premake5.lua",
		"**.h",
		"**.hpp",
		"**.cpp"
	}

	links {
		"game_sa_modern_bridge"
	}

	filter "platforms:not x64"
		flags { "ExcludeFromBuild" }

	filter "system:not windows"
		flags { "ExcludeFromBuild" }

	filter {}
