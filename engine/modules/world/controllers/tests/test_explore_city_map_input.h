#pragma once

#include "../explore_city_map.h"
#include "test_explore_city_controller.h"

#include "core/input/input_event.h"

#ifndef PHYSICS_SPATIAL_DISABLED
namespace TestExploreCityMapInput {

class MapInputProbe : public ExploreCityMap {
public:
	void send(const Ref<InputEvent> &p_event) { gui_input(p_event); }
};

struct Rig : TestExploreCityController::Rig {
	MapInputProbe *map = memnew(MapInputProbe);

	Rig() {
		map->set_controller_path(EntityPath("../Player"));
		root->add_child(map);
		map->set_size(Vector2(960, 640));
		player->set_map_open(true);
		Stage::get_singleton()->process(1.0 / 60.0);
	}

	void mouse(const Vector2 &p_at, bool p_pressed, MouseButton p_button = MouseButton::LEFT) {
		Ref<InputEventMouseButton> event;
		event.instantiate();
		event->set_button_index(p_button);
		event->set_position(p_at);
		event->set_pressed(p_pressed);
		map->send(event);
	}

	void touch(const Vector2 &p_at, bool p_pressed, bool p_canceled = false, int p_index = 0) {
		Ref<InputEventScreenTouch> event;
		event.instantiate();
		event->set_index(p_index);
		event->set_position(p_at);
		event->set_pressed(p_pressed);
		event->set_canceled(p_canceled);
		map->send(event);
	}

	void drag(const Vector2 &p_at, const Vector2 &p_relative, int p_index = 0) {
		Ref<InputEventScreenDrag> event;
		event.instantiate();
		event->set_index(p_index);
		event->set_position(p_at);
		event->set_relative(p_relative);
		map->send(event);
	}
};

TEST_CASE("[Stage][ExploreCity][MapInput] A native mouse click teleports and clears motion") {
	Rig rig;
	rig.player->set_velocity(Vector3(12, -3, 4));
	const Vector2 destination_pixel(514, 301); // Twenty meters east and north.
	rig.mouse(destination_pixel, true);
	CHECK(rig.player->get_global_position().is_equal_approx(Vector3(0, 0.08f, 0)));
	rig.mouse(destination_pixel, false);
	const Vector3 arrived = rig.player->get_global_position();
	CHECK(Vector2(arrived.x, arrived.z).distance_to(Vector2(20, -20)) < 0.01f);
	CHECK(arrived.y == doctest::Approx(0.08f).epsilon(0.01));
	CHECK(rig.player->get_velocity() == Vector3());
}

TEST_CASE("[Stage][ExploreCity][MapInput] Touch panning preserves the actor until a later tap") {
	Rig rig;
	const Vector3 before = rig.player->get_global_position();
	rig.touch(Vector2(480, 335), true);
	rig.drag(Vector2(514, 335), Vector2(34, 0));
	rig.touch(Vector2(514, 335), false);
	CHECK(rig.player->get_global_position() == before);
	CHECK(rig.player->get_velocity() == Vector3());
	// The dragged map places the world point twenty meters west at its center.
	rig.touch(Vector2(480, 335), true);
	rig.touch(Vector2(480, 335), false);
	const Vector3 arrived = rig.player->get_global_position();
	CHECK(Vector2(arrived.x, arrived.z).distance_to(Vector2(-20, 0)) < 0.01f);
}

TEST_CASE("[Stage][ExploreCity][MapInput] A canceled native touch cannot teleport") {
	Rig rig;
	const Vector3 before = rig.player->get_global_position();
	rig.player->set_velocity(Vector3(2, 0, -1));
	rig.touch(Vector2(514, 301), true);
	rig.touch(Vector2(514, 301), false, true);
	CHECK(rig.player->get_global_position() == before);
	CHECK(rig.player->get_velocity() == Vector3(2, 0, -1));
	// A fresh pointer remains usable after cancellation.
	rig.touch(Vector2(514, 301), true, false, 1);
	rig.touch(Vector2(514, 301), false, false, 1);
	const Vector3 arrived = rig.player->get_global_position();
	CHECK(Vector2(arrived.x, arrived.z).distance_to(Vector2(20, -20)) < 0.01f);
}

TEST_CASE("[Stage][ExploreCity][MapInput] Native wheel zoom changes the clicked world destination") {
	Rig rig;
	const Vector3 before = rig.player->get_global_position();
	rig.mouse(Vector2(480, 335), true, MouseButton::WHEEL_UP);
	CHECK(rig.player->get_global_position() == before);
	rig.mouse(Vector2(514, 301), true);
	rig.mouse(Vector2(514, 301), false);
	const Vector3 arrived = rig.player->get_global_position();
	CHECK(Vector2(arrived.x, arrived.z).distance_to(Vector2(20, -20) / 1.15f) < 0.01f);
	CHECK(Vector2(arrived.x, arrived.z).distance_to(Vector2(20, -20)) > 1.0f);
}

} // namespace TestExploreCityMapInput
#endif // PHYSICS_SPATIAL_DISABLED
