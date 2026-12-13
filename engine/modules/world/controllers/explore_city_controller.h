/**************************************************************************/
/*  explore_city_controller.h                                              */

#pragma once

#include "explore_city_layout.h"

#include "scene/resources/spatial/shape_spatial.h"
#include "scene/resources/spatial/sphere_shape_spatial.h"
#include "scene/spatial/physics/character_body_spatial.h"

class Camera3D;
class CollisionShape3D;

// A shared actor keeps geographical position while changing travel equipment.
// Every mode uses native physics; the helicopter is a vehicle, not a free camera.
class ExploreCityController3D : public CharacterBody3D {
	ORBLIT_CLASS(ExploreCityController3D, CharacterBody3D);

public:
	enum TravelMode {
		WALK,
		CAR,
		BICYCLE,
		HELICOPTER,
	};

private:
	Ref<ExploreCityLayout> layout;
	EntityPath camera_path = EntityPath("Camera");
	EntityPath visual_paths[4] = { EntityPath("WalkVisual"), EntityPath("CarVisual"), EntityPath("BicycleVisual"), EntityPath("HelicopterVisual") };
	TravelMode travel_mode = WALK;
	int pending_mode = -1;
	float walk_speed = 4.2f;
	float run_speed = 7.5f;
	float car_speed = 25.0f;
	float bicycle_speed = 11.0f;
	float flight_speed = 22.0f;
	float look_sensitivity = 0.003f;
	uint32_t ground_collision_mask = 1;
	float camera_yaw = 0.0f;
	float camera_pitch = -0.24f;
	float look_idle = 0.0f;
	float signed_speed = 0.0f;
	float steering = 0.0f;
	float gait = 0.0f;
	float wheel_phase = 0.0f;
	float pedal_phase = 0.0f;
	float rotor_phase = 0.0f;
	Vector2 touch_move;
	bool touch_ascend = false;
	bool touch_jump_latched = false;
	bool touch_descend = false;
	bool jump_was_held = false;
	bool map_open = false;
	bool camera_reset = true;
	int look_pointer = -1;
	Vector3 last_safe_position;
	Ref<SphereShape3D> camera_probe;
	Ref<Shape3D> hulls[4];

	static bool _held(const StringName &p_action);
	static Ref<Shape3D> _make_hull(TravelMode p_mode);
	static float _hull_center(TravelMode p_mode);
	static float _clearance(TravelMode p_mode);
	CollisionShape3D *_get_holder() const;
	Camera3D *_get_camera() const;
	Entity3D *_get_visual(TravelMode p_mode) const;
	void _apply_hull();
	void _show_mode();
	void _clear_input();
	bool _clear_at(const Vector3 &p_position, TravelMode p_mode, float p_yaw) const;
	bool _arrival_at(const Vector2 &p_point, TravelMode p_mode, Vector3 &r_position) const;
	bool _find_arrival(const Vector2 &p_point, TravelMode p_mode, Vector3 &r_position) const;
	void _change_mode(TravelMode p_mode);
	void _step_walk(const Vector2 &p_move, bool p_jump, bool p_run, float p_delta);
	void _step_wheels(const Vector2 &p_move, bool p_brake, float p_delta);
	void _step_flight(const Vector2 &p_move, bool p_up, bool p_down, float p_delta);
	void _animate(float p_delta);
	void _update_camera(float p_delta);

protected:
	void _notification(int p_what);
	static void register_members();
	void unhandled_input(const Ref<InputEvent> &p_event) override;

public:
	ExploreCityController3D();
	void tick(double p_delta);
	void set_layout(const Ref<ExploreCityLayout> &p_layout) { layout = p_layout; }
	Ref<ExploreCityLayout> get_layout() const { return layout; }
	void set_travel_mode(int p_mode);
	int get_travel_mode() const { return travel_mode; }
	bool teleport_to(const Vector2 &p_point);
	void set_map_open(bool p_open);
	bool is_map_open() const { return map_open; }
	void set_touch_move(const Vector2 &p_move);
	void set_touch_action(bool p_ascend, bool p_descend);
	void apply_look(const Vector2 &p_pixels);
	void set_camera_path(const EntityPath &p_path) {
		camera_path = p_path;
		camera_reset = true;
	}
	EntityPath get_camera_path() const { return camera_path; }
	void set_visual_path(int p_mode, const EntityPath &p_path);
	EntityPath get_visual_path(int p_mode) const;
	void set_walk_speed(float p_speed);
	float get_walk_speed() const { return walk_speed; }
	void set_run_speed(float p_speed);
	float get_run_speed() const { return run_speed; }
	void set_car_speed(float p_speed);
	float get_car_speed() const { return car_speed; }
	void set_bicycle_speed(float p_speed);
	float get_bicycle_speed() const { return bicycle_speed; }
	void set_flight_speed(float p_speed);
	float get_flight_speed() const { return flight_speed; }
	void set_look_sensitivity(float p_sensitivity);
	float get_look_sensitivity() const { return look_sensitivity; }
	void set_ground_collision_mask(uint32_t p_mask) { ground_collision_mask = p_mask; }
	uint32_t get_ground_collision_mask() const { return ground_collision_mask; }
};

VARIANT_ENUM_CAST(ExploreCityController3D::TravelMode);
