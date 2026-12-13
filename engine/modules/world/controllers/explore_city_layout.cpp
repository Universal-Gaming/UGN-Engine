#include "explore_city_layout.h"

#include "core/object/class_registry.h"

void ExploreCityLayout::set_bounds(const Rect2 &p_bounds) {
	ERR_FAIL_COND(!p_bounds.is_finite() || p_bounds.size.x <= 0 || p_bounds.size.y <= 0);
	bounds = p_bounds;
	emit_changed();
}

void ExploreCityLayout::set_ground_height(real_t p_height) {
	ERR_FAIL_COND(!Math::is_finite(p_height));
	ground_height = p_height;
	emit_changed();
}

Vector2 ExploreCityLayout::project(const Vector2 &p_world, const Vector2 &p_center, real_t p_zoom, const Rect2 &p_view) {
	return p_view.get_center() + (p_world - p_center) * MAX(p_zoom, real_t(0.001));
}

Vector2 ExploreCityLayout::unproject(const Vector2 &p_screen, const Vector2 &p_center, real_t p_zoom, const Rect2 &p_view) {
	return p_center + (p_screen - p_view.get_center()) / MAX(p_zoom, real_t(0.001));
}

void ExploreCityLayout::register_members() {
	ClassRegistry::bind_method(D_METHOD("set_bounds", "bounds"), &ExploreCityLayout::set_bounds);
	ClassRegistry::bind_method(D_METHOD("get_bounds"), &ExploreCityLayout::get_bounds);
	ClassRegistry::bind_method(D_METHOD("set_roads", "roads"), &ExploreCityLayout::set_roads);
	ClassRegistry::bind_method(D_METHOD("get_roads"), &ExploreCityLayout::get_roads);
	ClassRegistry::bind_method(D_METHOD("set_buildings", "buildings"), &ExploreCityLayout::set_buildings);
	ClassRegistry::bind_method(D_METHOD("get_buildings"), &ExploreCityLayout::get_buildings);
	ClassRegistry::bind_method(D_METHOD("set_landmarks", "landmarks"), &ExploreCityLayout::set_landmarks);
	ClassRegistry::bind_method(D_METHOD("get_landmarks"), &ExploreCityLayout::get_landmarks);
	ClassRegistry::bind_method(D_METHOD("set_ground_height", "height"), &ExploreCityLayout::set_ground_height);
	ClassRegistry::bind_method(D_METHOD("get_ground_height"), &ExploreCityLayout::get_ground_height);
	ADD_PROPERTY(PropertyInfo(Variant::RECT2, "bounds"), "set_bounds", "get_bounds");
	ADD_PROPERTY(PropertyInfo(Variant::ARRAY, "roads"), "set_roads", "get_roads");
	ADD_PROPERTY(PropertyInfo(Variant::ARRAY, "buildings"), "set_buildings", "get_buildings");
	ADD_PROPERTY(PropertyInfo(Variant::ARRAY, "landmarks"), "set_landmarks", "get_landmarks");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "ground_height"), "set_ground_height", "get_ground_height");
}
