// Copyright (c) 2026 Pioneer. Licensed under the MIT License.

#pragma once
#include "tx/math.h"
#include "tx/grid.h"
#include "tx/graphics.h"

namespace tx {

inline Coord getWindowSize(GLFWwindow* window) {
	int x, y;
	glfwGetWindowSize(window, &x, &y);
	return Coord{ x, y };
}

template <class T, void (T::*Callback)(GLFWwindow*, int, int, int, int)>
void glfwSetKeyCallback(GLFWwindow* window, T* _this) {
	glfwSetWindowUserPointer(window, _this);

	glfwSetKeyCallback(
	    window,
	    [](GLFWwindow* window, int key, int scancode, int action, int mods) {
		    T* obj = static_cast<T*>(glfwGetWindowUserPointer(window));
		    if (obj) {
			    (obj->*Callback)(window, key, scancode, action, mods);
		    }
	    });
}
inline void glEnableTransparent() {
	gl::enable(gl::enums::BLEND);
	gl::blendFunc(gl::enums::SRC_ALPHA, gl::enums::ONE_MINUS_SRC_ALPHA);
}
inline void glDisableDepthTest() {
	gl::disable(gl::enums::DEPTH_TEST);
}
inline void glBasicSettings() {
	glEnableTransparent();
	glDisableDepthTest();
}

} // namespace tx