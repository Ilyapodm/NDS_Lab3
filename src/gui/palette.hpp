#pragma once

#include <imgui.h>

namespace palette {

inline constexpr ImVec4 background{0.055f, 0.086f, 0.145f, 1.0f};
inline constexpr ImVec4 panel{0.082f, 0.125f, 0.196f, 1.0f};
inline constexpr ImVec4 input{0.114f, 0.173f, 0.267f, 1.0f};
inline constexpr ImVec4 hover{0.155f, 0.239f, 0.345f, 1.0f};
inline constexpr ImVec4 border{0.184f, 0.259f, 0.365f, 1.0f};
inline constexpr ImVec4 text{0.925f, 0.953f, 0.988f, 1.0f};
inline constexpr ImVec4 muted{0.655f, 0.733f, 0.831f, 1.0f};
inline constexpr ImVec4 accent{0.424f, 0.902f, 0.812f, 1.0f};
inline constexpr ImVec4 accent_hover{0.570f, 0.961f, 0.882f, 1.0f};
inline constexpr ImVec4 error{1.0f, 0.608f, 0.612f, 1.0f};

} // namespace palette
