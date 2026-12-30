// Copyright (c) 2026 Pioneer. Licensed under the MIT License.

#pragma once
#include "tx/txlib.h"
#include <print>

namespace pe {
inline bool checkHardwareSupportSingle(bool available, std::string_view name) {
	if (available) return true;
	std::println(
	    "[Warning]: Target machine missing {} support. "
	    "Some features or optimizations might be unavailable.",
	    name);
	return false;
}
inline void checkHardwareSupport() {
	if (!checkHardwareSupportSingle(tx::intrin::Available, "x86_64 intrinsics")) return;
	checkHardwareSupportSingle(tx::intrin::BMI2_Available, tx::intrin::BMI2_Name);
}
} // namespace pe