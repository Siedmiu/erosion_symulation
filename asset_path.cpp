#include "asset_path.h"
#include <filesystem>
#include <iostream>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

//searches for the working folder to avoid compatability issues.

namespace fs = std::filesystem;

namespace {
	const char* ASSET_ROOT_MARKER = "vertex_shader.glsl"; //file to search for
	const int MAX_SEARCH_DEPTH = 3;

	fs::path executableDirectory() {
#ifdef _WIN32
		wchar_t buffer[MAX_PATH];
		const DWORD length = GetModuleFileNameW(nullptr, buffer, MAX_PATH);
		if (length > 0 && length < MAX_PATH) return fs::path(buffer).parent_path();
#endif
		return fs::current_path();
	}

	fs::path findAssetRoot() {
		fs::path dir = executableDirectory();
		std::error_code error;
		for (int i = 0; i <= MAX_SEARCH_DEPTH; i++) {
			if (fs::exists(dir / ASSET_ROOT_MARKER, error)) {
				std::cout << "Asset root: " << dir.string() << std::endl;
				return dir;
			}
			if (dir == dir.parent_path()) break;
			dir = dir.parent_path();
		}
		std::cerr << "Asset root not found near the executable, using working directory" << std::endl;
		return fs::current_path();
	}
}

std::string assetPath(const std::string& relativePath) {
	static const fs::path root = findAssetRoot();
	return (root / relativePath).string();
}
