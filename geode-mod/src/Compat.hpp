#pragma once

// Geode v6 includes much less of the standard library for us, and its file APIs
// take asp::fs paths instead of std::filesystem ones. Every source file includes
// this first so the rest of the mod can keep using std::filesystem.

#include <algorithm>
#include <cctype>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <filesystem>
#include <fstream>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <random>
#include <regex>
#include <set>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

#include <asp/fs/std.hpp>

namespace spotidash {
    // Geode path -> std::filesystem path (Geode's paths are UTF-8)
    inline std::filesystem::path stdPath(asp::fs::PathView path) {
        return path.toStdPath().unwrapOrDefault();
    }

    // std::filesystem path -> Geode path, for Geode's file and web APIs
    inline asp::fs::Path aspPath(std::filesystem::path const& path) {
        return asp::fs::Path::fromStdPath(path);
    }
}
