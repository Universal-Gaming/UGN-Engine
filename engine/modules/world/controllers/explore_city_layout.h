#pragma once

#include "core/io/resource.h"
#include "core/math/rect2.h"
#include "core/variant/array.h"

// Meters in world X/Z. Both map views and the generated district share this
// resource; no independent map artwork needs aligning when a district changes.
class ExploreCityLayout : public Resource {
	ORBLIT_CLASS(ExploreCityLayout, Resource);

	Rect2 bounds = Rect2(-150, -150, 300, 300);
	Array roads;
	Array buildings;
	Array landmarks;
	real_t ground_height = 0;

protected:
	static void register_members();

public:
	void set_bounds(const Rect2 &p_bounds);
	Rect2 get_bounds() const { return bounds; }
	void set_roads(const Array &p_roads) {
		roads = p_roads;
		emit_changed();
	}
	Array get_roads() const { return roads; }
	void set_buildings(const Array &p_buildings) {
		buildings = p_buildings;
		emit_changed();
	}
	Array get_buildings() const { return buildings; }
	void set_landmarks(const Array &p_landmarks) {
		landmarks = p_landmarks;
		emit_changed();
	}
	Array get_landmarks() const { return landmarks; }
	void set_ground_height(real_t p_height);
	real_t get_ground_height() const { return ground_height; }

	static Vector2 project(const Vector2 &p_world, const Vector2 &p_center, real_t p_zoom, const Rect2 &p_view);
	static Vector2 unproject(const Vector2 &p_screen, const Vector2 &p_center, real_t p_zoom, const Rect2 &p_view);
};
