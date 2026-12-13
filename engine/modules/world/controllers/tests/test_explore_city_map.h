#pragma once

#include "../explore_city_layout.h"

#include "tests/test_macros.h"

namespace TestExploreCityMap {

TEST_CASE("[ExploreCity][Map] World XZ and map coordinates round trip at every zoom") {
	const Rect2 view(21, 103, 900, 470);
	const Vector2 center(-43, 87);
	for (real_t zoom : { real_t(0.5), real_t(1.7), real_t(12) }) {
		for (const Vector2 &world : { Vector2(-149, 149), Vector2(), Vector2(53, -28) }) {
			const Vector2 screen = ExploreCityLayout::project(world, center, zoom, view);
			// Pixel transforms use real_t floats. At city scale, sub-millimetre
			// round-trip error is expected, including around the world origin.
			CHECK(ExploreCityLayout::unproject(screen, center, zoom, view).distance_to(world) < 0.001);
		}
		CHECK(ExploreCityLayout::project(center, center, zoom, view).is_equal_approx(view.get_center()));
	}
}

TEST_CASE("[ExploreCity][Map] Cursor anchored zoom preserves the selected world point") {
	const Rect2 view(18, 100, 600, 400);
	const Vector2 mouse(153, 216);
	Vector2 center(24, -17);
	const Vector2 before = ExploreCityLayout::unproject(mouse, center, 1.7, view);
	center += before - ExploreCityLayout::unproject(mouse, center, 3.4, view);
	CHECK(ExploreCityLayout::unproject(mouse, center, 3.4, view).is_equal_approx(before));
}

TEST_CASE("[ExploreCity][Layout] Invalid bounds cannot replace the authoritative district extent") {
	Ref<ExploreCityLayout> layout;
	layout.instantiate();
	layout->set_bounds(Rect2(-90, -60, 180, 120));
	ERR_PRINT_OFF;
	layout->set_bounds(Rect2(0, 0, -2, 100));
	layout->set_bounds(Rect2(0, 0, 100, 0));
	ERR_PRINT_ON;
	CHECK(layout->get_bounds() == Rect2(-90, -60, 180, 120));
}

} // namespace TestExploreCityMap
