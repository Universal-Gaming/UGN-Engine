#pragma once

#include "../explore_city_controller.h"

#include "scene/resources/spatial/box_shape_spatial.h"
#include "scene/spatial/physics/collision_shape_spatial.h"
#include "scene/spatial/physics/static_body_spatial.h"
#include "scene/stage/stage.h"
#include "scene/stage/window.h"
#include "systems/physics_spatial/physics_system_spatial_dummy.h"
#include "tests/test_macros.h"

#include <limits>

#ifndef PHYSICS_SPATIAL_DISABLED
namespace TestExploreCityController {

struct Rig {
	Entity3D *root = memnew(Entity3D);
	ExploreCityController3D *player = memnew(ExploreCityController3D);
	Ref<ExploreCityLayout> layout;

	static StaticBody3D *box(const Vector3 &p_size, const Vector3 &p_position) {
		StaticBody3D *body = memnew(StaticBody3D);
		Ref<BoxShape3D> resource;
		resource.instantiate();
		resource->set_size(p_size);
		CollisionShape3D *shape = memnew(CollisionShape3D);
		shape->set_shape(resource);
		body->add_child(shape);
		body->set_position(p_position);
		return body;
	}

	explicit Rig(int p_mode = ExploreCityController3D::WALK) {
		REQUIRE(PhysicsSystem3D::get_singleton() != nullptr);
		REQUIRE(Object::cast_to<PhysicsSystem3DDummy>(PhysicsSystem3D::get_singleton()) == nullptr);
		layout.instantiate();
		layout->set_bounds(Rect2(-90, -90, 180, 180));
		Array buildings;
		buildings.push_back(Rect2(16, -4, 8, 8));
		layout->set_buildings(buildings);
		root->add_child(box(Vector3(180, 1, 180), Vector3(0, -0.5f, 0)));
		StaticBody3D *building = box(Vector3(8, 12, 8), Vector3(20, 6, 0));
		building->set_collision_layer(2);
		root->add_child(building);
		player->set_name("Player");
		player->set_layout(layout);
		player->set_travel_mode(p_mode);
		player->set_collision_mask(3);
		CollisionShape3D *shape = memnew(CollisionShape3D);
		shape->set_name("Shape");
		player->add_child(shape);
		root->add_child(player);
		player->set_position(Vector3(0, 0.08f, 0));
		Stage::get_singleton()->get_root()->add_child(root);
		// CharacterBody3D reads the stage delta inside move_and_slide. Supplying
		// tick's delta alone would exercise acceleration with zero displacement.
		Stage::get_singleton()->process(1.0 / 60.0);
	}

	~Rig() { memdelete(root); }

	void tick(int p_count = 1) {
		for (int i = 0; i < p_count; i++) {
			player->tick(1.0 / 60.0);
		}
	}
};

TEST_CASE("[Stage][ExploreCity] Teleport searches around a building and resets vehicle motion") {
	Rig rig(ExploreCityController3D::CAR);
	rig.player->set_velocity(Vector3(12, -5, 4));
	REQUIRE(rig.player->teleport_to(Vector2(20, 0)));
	const Vector3 arrival = rig.player->get_global_position();
	CHECK_FALSE(Rect2(16, -4, 8, 8).grow(2.6f).has_point(Vector2(arrival.x, arrival.z)));
	CHECK(Vector2(arrival.x - 20, arrival.z).length() <= 24.01f);
	CHECK(arrival.y == doctest::Approx(0.08f).epsilon(0.01));
	CHECK(rig.player->get_velocity() == Vector3());
	CHECK(rig.player->get_travel_mode() == ExploreCityController3D::CAR);
}

TEST_CASE("[Stage][ExploreCity] Failed and nonfinite teleport leave actor state intact") {
	Rig rig;
	const Vector3 before = rig.player->get_global_position();
	rig.player->set_velocity(Vector3(1, 2, 3));
	CHECK_FALSE(rig.player->teleport_to(Vector2(std::numeric_limits<float>::infinity(), 0)));
	CHECK_FALSE(rig.player->teleport_to(Vector2(9000, 0)));
	Array occupied;
	occupied.push_back(Rect2(-90, -90, 180, 180));
	rig.layout->set_buildings(occupied);
	CHECK_FALSE(rig.player->teleport_to(Vector2(0, 0)));
	CHECK(rig.player->get_global_position() == before);
	CHECK(rig.player->get_velocity() == Vector3(1, 2, 3));
}

TEST_CASE("[Stage][ExploreCity] A vehicle footprint also rejects an unlisted physical obstruction") {
	Rig rig(ExploreCityController3D::CAR);
	StaticBody3D *obstacle = Rig::box(Vector3(2, 2, 2), Vector3(0, 1, -10));
	obstacle->set_collision_layer(2);
	rig.root->add_child(obstacle);
	REQUIRE(rig.player->teleport_to(Vector2(0, -10)));
	const Vector3 arrival = rig.player->get_global_position();
	// The authoritative map need not list every bench or temporary obstacle.
	CHECK(Vector2(arrival.x, arrival.z + 10).length() > 2.0f);
	CHECK(arrival.y < 0.2f);
}

TEST_CASE("[Stage][ExploreCity] Air to ground switching retains area and clears flight velocity") {
	Rig rig(ExploreCityController3D::HELICOPTER);
	rig.player->set_global_position(Vector3(-10, 75, -10));
	rig.player->set_velocity(Vector3(15, 8, 0));
	rig.player->set_travel_mode(ExploreCityController3D::WALK);
	rig.tick();
	CHECK(rig.player->get_travel_mode() == ExploreCityController3D::WALK);
	const Vector3 position = rig.player->get_global_position();
	CHECK(Vector2(position.x + 10, position.z + 10).length() < 0.1f);
	CHECK(position.y < 1.0f);
	CHECK(Math::abs(rig.player->get_velocity().x) < 0.01f);
	CHECK(Math::abs(rig.player->get_velocity().y) < 1.0f);
}

TEST_CASE("[Stage][ExploreCity] Map interaction freezes travel and releases touch input") {
	Rig rig;
	rig.player->set_touch_move(Vector2(1, 0));
	rig.tick(5);
	CHECK(rig.player->get_velocity().x > 0);
	rig.player->set_map_open(true);
	const Vector3 before = rig.player->get_global_position();
	rig.player->set_touch_move(Vector2(0, -1));
	rig.player->set_touch_action(true, true);
	rig.tick(5);
	CHECK(rig.player->get_global_position() == before);
	CHECK(rig.player->get_velocity() == Vector3());
	rig.player->set_map_open(false);
	rig.tick();
	CHECK(Math::abs(rig.player->get_velocity().x) < 0.01f);
	CHECK(Math::abs(rig.player->get_velocity().z) < 0.01f);
}

TEST_CASE("[Stage][ExploreCity] Car and bicycle have distinct acceleration and helicopter ascends") {
	float car_forward = 0;
	{
		Rig rig(ExploreCityController3D::CAR);
		rig.player->set_touch_move(Vector2(0, -1));
		rig.tick(30);
		car_forward = -rig.player->get_velocity().z;
		CHECK(car_forward > 1.0f);
	}
	{
		Rig rig(ExploreCityController3D::BICYCLE);
		rig.player->set_touch_move(Vector2(0, -1));
		rig.tick(30);
		CHECK(-rig.player->get_velocity().z > 0.5f);
		CHECK(-rig.player->get_velocity().z < car_forward);
	}
	{
		Rig rig(ExploreCityController3D::HELICOPTER);
		rig.player->set_touch_action(true, false);
		rig.tick(20);
		CHECK(rig.player->get_velocity().y > 0.5f);
	}
}

TEST_CASE("[Stage][ExploreCity] Walking moves through native physics, stops at walls and jumps") {
	Rig rig;
	StaticBody3D *wall = Rig::box(Vector3(20, 3, 1), Vector3(0, 1.5f, -8));
	wall->set_collision_layer(2);
	rig.root->add_child(wall);
	rig.player->set_touch_move(Vector2(0, -1));
	rig.tick(180);
	const Vector3 stopped = rig.player->get_global_position();
	CHECK(stopped.z < -5.0f);
	CHECK(stopped.z > -7.4f);
	CHECK(rig.player->is_on_floor());
	rig.player->set_touch_move(Vector2());
	rig.player->set_touch_action(true, false);
	rig.tick();
	CHECK(rig.player->get_velocity().y > 5.0f);
	CHECK(rig.player->get_global_position().y > stopped.y);
	rig.player->set_touch_action(false, false);
	rig.tick(90);
	CHECK(rig.player->is_on_floor());
}

} // namespace TestExploreCityController
#endif // PHYSICS_SPATIAL_DISABLED
