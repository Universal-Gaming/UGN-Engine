/**************************************************************************/
/*  explore_city_controller.cpp                                            */

#include "explore_city_controller.h"

#include "core/config/engine.h"
#include "core/input/input.h"
#include "core/input/input_map.h"
#include "core/object/class_registry.h"
#include "scene/resources/spatial/box_shape_spatial.h"
#include "scene/resources/spatial/capsule_shape_spatial.h"
#include "scene/spatial/camera_spatial.h"
#include "scene/spatial/physics/collision_shape_spatial.h"
#include "scene/stage/viewport.h"
#include "systems/physics_spatial/direct_states/physics_direct_space_state_spatial.h"

namespace {
constexpr float GRAVITY = 20.0f;
constexpr float ARRIVAL_LIFT = 0.08f;
constexpr float MAX_ALTITUDE = 180.0f;
constexpr float TELEPORT_SEARCH_RADIUS = 24.0f;

Entity3D *visual_part(Entity3D *p_visual, const char *p_path) {
	return p_visual == nullptr ? nullptr : Object::cast_to<Entity3D>(p_visual->get_entity_or_null(EntityPath(p_path)));
}
} // namespace

ExploreCityController3D::ExploreCityController3D() {
	camera_probe.instantiate();
	camera_probe->set_radius(0.23f);
	for (int i = WALK; i <= HELICOPTER; i++) {
		hulls[i] = _make_hull(TravelMode(i));
	}
	set_floor_snap_length(0.32f);
	set_safe_margin(0.02f);
	set_collision_mask(3);
}

bool ExploreCityController3D::_held(const StringName &p_action) {
	return InputMap::get_singleton()->has_action(p_action) && Input::get_singleton()->is_action_pressed(p_action);
}

float ExploreCityController3D::_hull_center(TravelMode p_mode) {
	return p_mode == HELICOPTER ? 1.8f : (p_mode == CAR ? 0.8f : 0.95f);
}

float ExploreCityController3D::_clearance(TravelMode p_mode) {
	// Circumscribed footprint also clears corners when a vehicle turns.
	return p_mode == HELICOPTER ? 6.05f : (p_mode == CAR ? 2.6f : (p_mode == BICYCLE ? 1.2f : 0.4f));
}

Ref<Shape3D> ExploreCityController3D::_make_hull(TravelMode p_mode) {
	if (p_mode == WALK) {
		Ref<CapsuleShape3D> shape;
		shape.instantiate();
		shape->set_height(1.9f);
		shape->set_radius(0.35f);
		return shape;
	}
	Ref<BoxShape3D> shape;
	shape.instantiate();
	shape->set_size(p_mode == CAR ? Vector3(2.1f, 1.6f, 4.7f) : (p_mode == BICYCLE ? Vector3(0.9f, 1.9f, 2.2f) : Vector3(8.5f, 3.6f, 8.5f)));
	return shape;
}

CollisionShape3D *ExploreCityController3D::_get_holder() const {
	return Object::cast_to<CollisionShape3D>(get_entity_or_null(EntityPath("Shape")));
}

Camera3D *ExploreCityController3D::_get_camera() const {
	return Object::cast_to<Camera3D>(get_entity_or_null(camera_path));
}

Entity3D *ExploreCityController3D::_get_visual(TravelMode p_mode) const {
	return Object::cast_to<Entity3D>(get_entity_or_null(visual_paths[p_mode]));
}

void ExploreCityController3D::_apply_hull() {
	if (CollisionShape3D *holder = _get_holder()) {
		holder->set_shape(hulls[travel_mode]);
		holder->set_position(Vector3(0, _hull_center(travel_mode), 0));
	}
	set_motion_mode(travel_mode == HELICOPTER ? MOTION_MODE_FLOATING : MOTION_MODE_GROUNDED);
}

void ExploreCityController3D::_show_mode() {
	for (int i = WALK; i <= HELICOPTER; i++) {
		if (Entity3D *visual = _get_visual(TravelMode(i))) {
			visual->set_visible(i == travel_mode);
		}
	}
}

void ExploreCityController3D::_clear_input() {
	touch_move = Vector2();
	touch_ascend = false;
	touch_jump_latched = false;
	touch_descend = false;
	jump_was_held = false;
	look_pointer = -1;
}

void ExploreCityController3D::_notification(int p_what) {
	switch (p_what) {
		case NOTIFICATION_ENTER_STAGE: {
			if (!Engine::get_singleton()->is_editor_hint()) {
				set_step_enabled(true);
				set_frame_enabled(true);
				set_unhandled_input_enabled(true);
			}
		} break;
		case NOTIFICATION_START: {
			if (Engine::get_singleton()->is_editor_hint()) {
				break;
			}
			last_safe_position = get_global_position();
			camera_yaw = get_global_rotation().y;
			_apply_hull();
			_show_mode();
			camera_reset = true;
			if (Camera3D *camera = _get_camera()) {
				camera->set_as_top_level(true);
				camera->make_current();
			}
		} break;
		case NOTIFICATION_STEP: {
			tick(get_step_delta());
		} break;
		case NOTIFICATION_FRAME: {
			if (!Engine::get_singleton()->is_editor_hint()) {
				_update_camera(CLAMP(float(get_frame_delta()), 0.0f, 0.1f));
			}
		} break;
		case NOTIFICATION_WM_WINDOW_FOCUS_OUT:
		case NOTIFICATION_APPLICATION_FOCUS_OUT: {
			_clear_input();
			set_velocity(Vector3());
			signed_speed = 0;
			Input::get_singleton()->set_mouse_mode(Input::MouseMode::MOUSE_MODE_VISIBLE);
		} break;
		case NOTIFICATION_EXIT_STAGE: {
			_clear_input();
		} break;
	}
}

void ExploreCityController3D::unhandled_input(const Ref<InputEvent> &p_event) {
	if (Engine::get_singleton()->is_editor_hint()) {
		return;
	}
	if (p_event->is_action_pressed("city_map")) {
		set_map_open(!map_open);
		get_viewport()->set_input_as_handled();
		return;
	}
	if (p_event->is_action_pressed("ui_cancel")) {
		set_map_open(false);
		Input::get_singleton()->set_mouse_mode(Input::MouseMode::MOUSE_MODE_VISIBLE);
		return;
	}
	if (map_open) {
		return;
	}
	const char *mode_actions[] = { "city_walk", "city_car", "city_bicycle", "city_fly" };
	for (int i = WALK; i <= HELICOPTER; i++) {
		if (p_event->is_action_pressed(mode_actions[i])) {
			set_travel_mode(i);
			return;
		}
	}
	const Ref<InputEventMouseButton> button = p_event;
	if (button.is_valid() && button->get_button_index() == MouseButton::RIGHT) {
		Input::get_singleton()->set_mouse_mode(button->is_pressed() ? Input::MouseMode::MOUSE_MODE_CAPTURED : Input::MouseMode::MOUSE_MODE_VISIBLE);
	}
	const Ref<InputEventMouseMotion> motion = p_event;
	if (motion.is_valid() && Input::get_singleton()->get_mouse_mode() == Input::MouseMode::MOUSE_MODE_CAPTURED) {
		apply_look(motion->get_relative());
	}
	const Ref<InputEventScreenTouch> touch = p_event;
	if (touch.is_valid()) {
		if (!touch->is_pressed() || touch->is_canceled()) {
			if (touch->get_index() == look_pointer) {
				look_pointer = -1;
			}
		} else if (look_pointer < 0 && touch->get_position().x > get_viewport()->get_visible_rect().size.x * 0.5f) {
			look_pointer = touch->get_index();
		}
	}
	const Ref<InputEventScreenDrag> drag = p_event;
	if (drag.is_valid() && drag->get_index() == look_pointer) {
		apply_look(drag->get_relative());
	}
}

bool ExploreCityController3D::_clear_at(const Vector3 &p_position, TravelMode p_mode, float p_yaw) const {
	if (!is_inside_stage() || get_world_3d().is_null() || !p_position.is_finite()) {
		return false;
	}
	PhysicsDirectSpaceState3D *space = get_world_3d()->get_direct_space_state();
	if (space == nullptr) {
		return false;
	}
	PS3DT::ShapeParameters query;
	query.shape_rid = hulls[p_mode]->get_rid();
	query.transform = Transform3D(Basis(Vector3(0, 1, 0), p_yaw), p_position + Vector3(0, _hull_center(p_mode), 0));
	query.collision_mask = get_collision_mask();
	query.exclude.insert(get_rid());
	query.margin = 0.015f;
	PS3DT::ShapeResult hit;
	return space->intersect_shape(query, &hit, 1) == 0;
}

bool ExploreCityController3D::_arrival_at(const Vector2 &p_point, TravelMode p_mode, Vector3 &r_position) const {
	if (layout.is_null() || !p_point.is_finite() || !is_inside_stage() || get_world_3d().is_null()) {
		return false;
	}
	const float clearance = _clearance(p_mode);
	if (!layout->get_bounds().grow(-clearance).has_point(p_point)) {
		return false;
	}
	const Array buildings = layout->get_buildings();
	for (int i = 0; i < buildings.size(); i++) {
		if (buildings[i].get_type() == Variant::RECT2 && Rect2(buildings[i]).grow(clearance).has_point(p_point)) {
			return false;
		}
	}
	PhysicsDirectSpaceState3D *space = get_world_3d()->get_direct_space_state();
	if (space == nullptr) {
		return false;
	}
	PS3DT::RayParameters ray;
	ray.from = Vector3(p_point.x, layout->get_ground_height() + 256.0f, p_point.y);
	ray.to = Vector3(p_point.x, layout->get_ground_height() - 32.0f, p_point.y);
	// Terrain/roads are layer 1, obstacles layer 2. A ray hitting a parked car
	// or a bench must not turn its roof or seat into a teleport landing surface.
	ray.collision_mask = ground_collision_mask & get_collision_mask();
	ray.exclude.insert(get_rid());
	PS3DT::RayResult hit;
	if (!space->intersect_ray(ray, hit) || hit.normal.y < 0.85f) {
		return false;
	}
	const Vector3 candidate = hit.position + Vector3(0, ARRIVAL_LIFT, 0);
	if (!_clear_at(candidate, p_mode, get_global_rotation().y)) {
		return false;
	}
	r_position = candidate;
	return true;
}

bool ExploreCityController3D::_find_arrival(const Vector2 &p_point, TravelMode p_mode, Vector3 &r_position) const {
	if (layout.is_null() || !p_point.is_finite() || !layout->get_bounds().has_point(p_point)) {
		return false;
	}
	if (_arrival_at(p_point, p_mode, r_position)) {
		return true;
	}
	// A small bounded search preserves the selected neighbourhood. Never silently
	// teleport to a remote default when a destination has no safe clearance.
	for (float radius = 2.0f; radius <= TELEPORT_SEARCH_RADIUS; radius += 2.0f) {
		for (int i = 0; i < 16; i++) {
			const float angle = float(Math::TAU) * float(i) / 16.0f;
			if (_arrival_at(p_point + Vector2(Math::cos(angle), Math::sin(angle)) * radius, p_mode, r_position)) {
				return true;
			}
		}
	}
	return false;
}

bool ExploreCityController3D::teleport_to(const Vector2 &p_point) {
	Vector3 arrival;
	if (Engine::get_singleton()->is_editor_hint() || !_find_arrival(p_point, travel_mode, arrival)) {
		return false;
	}
	set_global_position(arrival);
	set_velocity(Vector3());
	signed_speed = 0;
	steering = 0;
	_clear_input();
	last_safe_position = arrival;
	camera_reset = true;
	return true;
}

void ExploreCityController3D::set_travel_mode(int p_mode) {
	if (p_mode < WALK || p_mode > HELICOPTER) {
		return;
	}
	if (!is_inside_stage() || Engine::get_singleton()->is_editor_hint()) {
		travel_mode = TravelMode(p_mode);
		return;
	}
	// Input and GUI callbacks only request a switch. Shape changes and placement
	// run together during the physics step, outside input dispatch.
	pending_mode = p_mode;
}

void ExploreCityController3D::_change_mode(TravelMode p_mode) {
	if (p_mode == travel_mode) {
		return;
	}
	Vector3 arrival;
	const Vector3 here = get_global_position();
	if (!_find_arrival(Vector2(here.x, here.z), p_mode, arrival)) {
		emit_signal(SNAME("travel_mode_rejected"), int(p_mode));
		return;
	}
	travel_mode = p_mode;
	_apply_hull();
	_show_mode();
	set_global_position(arrival);
	set_velocity(Vector3());
	signed_speed = 0;
	steering = 0;
	_clear_input();
	last_safe_position = arrival;
	camera_reset = true;
	emit_signal(SNAME("travel_mode_changed"), int(travel_mode));
}

void ExploreCityController3D::set_map_open(bool p_open) {
	if (map_open == p_open) {
		return;
	}
	map_open = p_open;
	_clear_input();
	set_velocity(Vector3());
	signed_speed = 0;
	if (map_open) {
		Input::get_singleton()->set_mouse_mode(Input::MouseMode::MOUSE_MODE_VISIBLE);
	}
	emit_signal(SNAME("map_toggled"), map_open);
}

void ExploreCityController3D::set_touch_move(const Vector2 &p_move) {
	touch_move = p_move.is_finite() && !map_open ? p_move.limit_length() : Vector2();
}

void ExploreCityController3D::set_touch_action(bool p_ascend, bool p_descend) {
	if (!map_open && p_ascend && !touch_ascend) {
		touch_jump_latched = true;
	}
	touch_ascend = !map_open && p_ascend;
	touch_descend = !map_open && p_descend;
}

void ExploreCityController3D::apply_look(const Vector2 &p_pixels) {
	if (map_open || !p_pixels.is_finite()) {
		return;
	}
	camera_yaw = Math::fposmod(camera_yaw - p_pixels.x * look_sensitivity, float(Math::TAU));
	camera_pitch = CLAMP(camera_pitch - p_pixels.y * look_sensitivity, -1.05f, 0.35f);
	look_idle = 0;
}

void ExploreCityController3D::_step_walk(const Vector2 &p_move, bool p_jump, bool p_run, float p_delta) {
	const Vector3 wish = Basis(Vector3(0, 1, 0), camera_yaw).xform(Vector3(p_move.x, 0, p_move.y));
	const Vector3 desired = wish * (p_run ? run_speed : walk_speed);
	Vector3 motion_velocity = get_velocity();
	const float acceleration = is_on_floor() ? 24.0f : 7.0f;
	motion_velocity.x = Math::move_toward(motion_velocity.x, desired.x, acceleration * p_delta);
	motion_velocity.z = Math::move_toward(motion_velocity.z, desired.z, acceleration * p_delta);
	motion_velocity.y = is_on_floor() ? -0.5f : motion_velocity.y - GRAVITY * p_delta;
	if (p_jump && !jump_was_held && is_on_floor()) {
		motion_velocity.y = 7.0f;
	}
	if (wish.length_squared() > 0.01f) {
		const float yaw = Math::atan2(-wish.x, -wish.z);
		set_global_rotation(Vector3(0, Math::lerp_angle(get_global_rotation().y, yaw, 1.0f - Math::exp(-12.0f * p_delta)), 0));
	}
	set_velocity(motion_velocity);
	move_and_slide();
}

void ExploreCityController3D::_step_wheels(const Vector2 &p_move, bool p_brake, float p_delta) {
	const bool bike = travel_mode == BICYCLE;
	const float throttle = -p_move.y;
	const float top_speed = bike ? bicycle_speed : car_speed;
	const float acceleration = bike ? 3.2f : 6.5f;
	const float braking = bike ? 9.0f : 18.0f;
	const bool opposite = throttle * signed_speed < -0.1f;
	if (p_brake || opposite) {
		signed_speed = Math::move_toward(signed_speed, 0.0f, braking * p_delta);
	} else if (Math::abs(throttle) > 0.05f) {
		// A bicycle pedals forward; backing up is a slow foot-assisted roll.
		const float reverse = bike ? 1.4f : 7.0f;
		signed_speed = Math::move_toward(signed_speed, throttle * (throttle > 0 ? top_speed : reverse), acceleration * p_delta);
	} else {
		const float drag = bike ? 0.18f + signed_speed * signed_speed * 0.008f : 0.55f + signed_speed * signed_speed * 0.004f;
		signed_speed = Math::move_toward(signed_speed, 0.0f, drag * p_delta);
	}
	// The bicycle has a short wheelbase and direct handlebar steering, while
	// the car eases its steering rack and reduces lock as speed rises.
	const float lock = bike ? 0.55f / (1.0f + Math::abs(signed_speed) * 0.06f) : 0.58f / (1.0f + Math::abs(signed_speed) * 0.07f);
	steering = Math::move_toward(steering, -p_move.x * lock, (bike ? 3.6f : 1.7f) * p_delta);
	const float yaw = get_global_rotation().y;
	const float yaw_step = signed_speed / (bike ? 1.15f : 2.75f) * Math::tan(steering) * p_delta;
	if (_clear_at(get_global_position() + Vector3(0, ARRIVAL_LIFT, 0), travel_mode, yaw + yaw_step)) {
		set_global_rotation(Vector3(0, yaw + yaw_step, 0));
	}
	const Vector3 forward = -get_global_basis().get_column(2);
	Vector3 motion_velocity = get_velocity();
	const Vector3 desired = forward * signed_speed;
	const float grip = 1.0f - Math::exp(-(bike ? 16.0f : 8.0f) * p_delta);
	motion_velocity.x = Math::lerp(motion_velocity.x, desired.x, grip);
	motion_velocity.z = Math::lerp(motion_velocity.z, desired.z, grip);
	motion_velocity.y = is_on_floor() ? -0.5f : motion_velocity.y - GRAVITY * p_delta;
	set_velocity(motion_velocity);
	move_and_slide();
	// A wall consumes forward speed, so steering cannot store acceleration
	// against a facade and launch the vehicle when it is freed.
	if (is_on_wall()) {
		signed_speed = get_velocity().dot(forward);
	}
}

void ExploreCityController3D::_step_flight(const Vector2 &p_move, bool p_up, bool p_down, float p_delta) {
	steering = Math::move_toward(steering, -p_move.x * 0.5f, 2.0f * p_delta);
	const float yaw = get_global_rotation().y - p_move.x * 1.0f * p_delta;
	if (_clear_at(get_global_position() + Vector3(0, ARRIVAL_LIFT, 0), travel_mode, yaw)) {
		set_global_rotation(Vector3(0, yaw, 0));
	}
	const Vector3 forward = -get_global_basis().get_column(2);
	Vector3 desired = forward * (-p_move.y * flight_speed);
	desired.y = float(int(p_up) - int(p_down)) * 8.0f;
	Vector3 motion_velocity = get_velocity();
	const float inertia = 1.0f - Math::exp(-2.3f * p_delta);
	motion_velocity = motion_velocity.lerp(desired, inertia);
	const float ground = layout.is_valid() ? float(layout->get_ground_height()) : 0.0f;
	// Vertical inertia and native collisions allow controlled takeoff/landing.
	// A small downward speed is stopped at the deck, with no camera teleport.
	if (get_global_position().y >= ground + MAX_ALTITUDE && motion_velocity.y > 0) {
		motion_velocity.y = 0;
	}
	set_velocity(motion_velocity);
	move_and_slide();
	if (get_global_position().y < ground + ARRIVAL_LIFT) {
		Vector3 position = get_global_position();
		position.y = ground + ARRIVAL_LIFT;
		set_global_position(position);
		motion_velocity = get_velocity();
		motion_velocity.y = MAX(motion_velocity.y, 0.0f);
		set_velocity(motion_velocity);
	}
}

void ExploreCityController3D::tick(double p_delta) {
	if (!is_inside_stage() || Engine::get_singleton()->is_editor_hint() || !Math::is_finite(p_delta) || p_delta <= 0) {
		return;
	}
	if (pending_mode >= 0) {
		const TravelMode requested = TravelMode(pending_mode);
		pending_mode = -1;
		_change_mode(requested);
	}
	if (map_open) {
		return;
	}
	const float delta = MIN(float(p_delta), 0.1f);
	Vector2 move(float(_held("move_right")) - float(_held("move_left")), float(_held("move_back")) - float(_held("move_forward")));
	move = (move + touch_move).limit_length();
	const bool jump = _held("jump") || touch_ascend || touch_jump_latched;
	const bool descend = _held("descend") || touch_descend;
	const bool brake = _held("brake") || jump || touch_descend;
	const bool run = _held("sprint") || touch_descend || touch_move.length_squared() > 0.85f;
	look_idle += delta;
	if (travel_mode == WALK) {
		_step_walk(move, jump, run, delta);
	} else if (travel_mode == HELICOPTER) {
		_step_flight(move, jump, descend, delta);
	} else {
		_step_wheels(move, brake, delta);
	}
	jump_was_held = jump;
	touch_jump_latched = false;
	if (layout.is_valid()) {
		const Rect2 bounds = layout->get_bounds().grow(-_clearance(travel_mode));
		Vector3 position = get_global_position();
		if (!position.is_finite() || position.y < layout->get_ground_height() - 12.0f) {
			set_global_position(last_safe_position);
			set_velocity(Vector3());
			signed_speed = 0;
			camera_reset = true;
		} else {
			const Vector3 bounded(CLAMP(position.x, bounds.position.x, bounds.get_end().x), position.y, CLAMP(position.z, bounds.position.y, bounds.get_end().y));
			if (bounded != position) {
				set_global_position(bounded);
				set_velocity(Vector3());
				signed_speed = 0;
			}
			if (is_on_floor()) {
				last_safe_position = get_global_position();
			}
		}
	}
	_animate(delta);
}

void ExploreCityController3D::_animate(float p_delta) {
	const Vector3 motion_velocity = get_velocity();
	const float speed = Vector2(motion_velocity.x, motion_velocity.z).length();
	gait = Math::fposmod(gait + speed * p_delta * 2.6f, float(Math::TAU));
	wheel_phase = Math::fposmod(wheel_phase - signed_speed * p_delta / (travel_mode == CAR ? 0.34f : 0.35f), float(Math::TAU));
	pedal_phase = Math::fposmod(pedal_phase - signed_speed * p_delta * 1.1f, float(Math::TAU));
	if (travel_mode == WALK) {
		Entity3D *visual = _get_visual(WALK);
		const float swing = is_on_floor() ? Math::sin(gait) * MIN(speed / 8.0f, 0.65f) : 0.1f;
		for (const char *part : { "LeftLeg", "RightArm", "RightLeg", "LeftArm" }) {
			if (Entity3D *limb = visual_part(visual, part)) {
				const bool left_leg_or_right_arm = String(part) == "LeftLeg" || String(part) == "RightArm";
				limb->set_rotation(Vector3(left_leg_or_right_arm ? swing : -swing, 0, 0));
			}
		}
	} else if (travel_mode == BICYCLE) {
		Entity3D *visual = _get_visual(BICYCLE);
		if (visual != nullptr) {
			const float lean = CLAMP(signed_speed * signed_speed * Math::tan(steering) / (1.15f * GRAVITY), -0.48f, 0.48f);
			visual->set_rotation(Vector3(0, 0, Math::lerp(visual->get_rotation().z, lean, 1.0f - Math::exp(-8.0f * p_delta))));
		}
		if (Entity3D *pedals = visual_part(visual, "Pedals")) {
			pedals->set_rotation(Vector3(pedal_phase, 0, 0));
		}
		if (Entity3D *wheel = visual_part(visual, "FrontWheel")) {
			wheel->set_rotation(Vector3(wheel_phase, steering, 0));
		}
		if (Entity3D *wheel = visual_part(visual, "RearWheel")) {
			wheel->set_rotation(Vector3(wheel_phase, 0, 0));
		}
	} else if (travel_mode == CAR) {
		Entity3D *visual = _get_visual(CAR);
		for (const char *part : { "FrontLeftWheel", "FrontRightWheel", "RearLeftWheel", "RearRightWheel" }) {
			if (Entity3D *wheel = visual_part(visual, part)) {
				wheel->set_rotation(Vector3(wheel_phase, String(part).begins_with("Front") ? steering : 0, 0));
			}
		}
	} else {
		Entity3D *visual = _get_visual(HELICOPTER);
		rotor_phase = Math::fposmod(rotor_phase + p_delta * 38.0f, float(Math::TAU));
		if (Entity3D *rotor = visual_part(visual, "Rotor")) {
			rotor->set_rotation(Vector3(0, rotor_phase, 0));
		}
		if (visual != nullptr) {
			const Vector3 local_velocity = get_global_basis().xform_inv(motion_velocity);
			visual->set_rotation(Vector3(CLAMP(local_velocity.z * 0.008f, -0.18f, 0.18f), 0, CLAMP(steering * 0.25f, -0.15f, 0.15f)));
		}
	}
}

void ExploreCityController3D::_update_camera(float p_delta) {
	Camera3D *camera = _get_camera();
	if (camera == nullptr || get_world_3d().is_null()) {
		return;
	}
	if (travel_mode != WALK && look_idle > 1.2f && !map_open) {
		camera_yaw = Math::lerp_angle(camera_yaw, float(get_global_rotation().y), 1.0f - Math::exp(-2.2f * p_delta));
	}
	const float distance = travel_mode == HELICOPTER ? 17.0f : (travel_mode == CAR ? 8.5f : (travel_mode == BICYCLE ? 6.0f : 4.8f));
	const Vector3 pivot = get_global_position() + Vector3(0, travel_mode == HELICOPTER ? 2.7f : 1.55f, 0);
	const Basis orientation = Basis(Vector3(0, 1, 0), camera_yaw) * Basis(Vector3(1, 0, 0), camera_pitch);
	const Vector3 desired = pivot + orientation.xform(Vector3(0.5f, 0.25f, distance));
	const Vector3 previous = camera_reset ? desired : camera->get_global_position();
	const Vector3 eased = previous.lerp(desired, 1.0f - Math::exp(-8.0f * p_delta));
	Vector3 target = eased;
	// Sweep the smoothed position every frame. It retracts immediately, avoiding
	// a smoothing path through a building after turning or teleporting.
	PhysicsDirectSpaceState3D *space = get_world_3d()->get_direct_space_state();
	if (space != nullptr) {
		PS3DT::ShapeParameters query;
		query.shape_rid = camera_probe->get_rid();
		query.transform = Transform3D(Basis(), pivot);
		query.motion = eased - pivot;
		query.collision_mask = get_collision_mask();
		query.exclude.insert(get_rid());
		real_t safe = 1;
		real_t unsafe = 1;
		space->cast_motion(query, safe, unsafe);
		target = pivot + query.motion * MAX(float(safe) - 0.025f, 0.0f);
	}
	if (target.distance_squared_to(pivot) > 0.01f) {
		camera->look_at_from_position(target, pivot);
	}
	camera_reset = false;
}

void ExploreCityController3D::set_visual_path(int p_mode, const EntityPath &p_path) {
	ERR_FAIL_INDEX(p_mode, 4);
	visual_paths[p_mode] = p_path;
	if (is_inside_stage() && !Engine::get_singleton()->is_editor_hint()) {
		_show_mode();
	}
}

EntityPath ExploreCityController3D::get_visual_path(int p_mode) const {
	ERR_FAIL_INDEX_V(p_mode, 4, EntityPath());
	return visual_paths[p_mode];
}

void ExploreCityController3D::set_walk_speed(float p_speed) {
	if (Math::is_finite(p_speed)) {
		walk_speed = CLAMP(p_speed, 0.1f, 30.0f);
	}
}

void ExploreCityController3D::set_run_speed(float p_speed) {
	if (Math::is_finite(p_speed)) {
		run_speed = CLAMP(p_speed, 0.1f, 40.0f);
	}
}

void ExploreCityController3D::set_car_speed(float p_speed) {
	if (Math::is_finite(p_speed)) {
		car_speed = CLAMP(p_speed, 0.1f, 60.0f);
	}
}

void ExploreCityController3D::set_bicycle_speed(float p_speed) {
	if (Math::is_finite(p_speed)) {
		bicycle_speed = CLAMP(p_speed, 0.1f, 25.0f);
	}
}

void ExploreCityController3D::set_flight_speed(float p_speed) {
	if (Math::is_finite(p_speed)) {
		flight_speed = CLAMP(p_speed, 0.1f, 60.0f);
	}
}

void ExploreCityController3D::set_look_sensitivity(float p_sensitivity) {
	if (Math::is_finite(p_sensitivity)) {
		look_sensitivity = CLAMP(p_sensitivity, 0.0001f, 0.02f);
	}
}

void ExploreCityController3D::register_members() {
	ClassRegistry::bind_method(D_METHOD("tick", "delta"), &ExploreCityController3D::tick);
	ClassRegistry::bind_method(D_METHOD("set_layout", "layout"), &ExploreCityController3D::set_layout);
	ClassRegistry::bind_method(D_METHOD("get_layout"), &ExploreCityController3D::get_layout);
	ClassRegistry::bind_method(D_METHOD("set_travel_mode", "mode"), &ExploreCityController3D::set_travel_mode);
	ClassRegistry::bind_method(D_METHOD("get_travel_mode"), &ExploreCityController3D::get_travel_mode);
	ClassRegistry::bind_method(D_METHOD("teleport_to", "point"), &ExploreCityController3D::teleport_to);
	ClassRegistry::bind_method(D_METHOD("set_map_open", "open"), &ExploreCityController3D::set_map_open);
	ClassRegistry::bind_method(D_METHOD("is_map_open"), &ExploreCityController3D::is_map_open);
	ClassRegistry::bind_method(D_METHOD("set_touch_move", "move"), &ExploreCityController3D::set_touch_move);
	ClassRegistry::bind_method(D_METHOD("set_touch_action", "ascend", "descend"), &ExploreCityController3D::set_touch_action);
	ClassRegistry::bind_method(D_METHOD("apply_look", "pixels"), &ExploreCityController3D::apply_look);
	ClassRegistry::bind_method(D_METHOD("set_camera_path", "path"), &ExploreCityController3D::set_camera_path);
	ClassRegistry::bind_method(D_METHOD("get_camera_path"), &ExploreCityController3D::get_camera_path);
	ClassRegistry::bind_method(D_METHOD("set_visual_path", "mode", "path"), &ExploreCityController3D::set_visual_path);
	ClassRegistry::bind_method(D_METHOD("get_visual_path", "mode"), &ExploreCityController3D::get_visual_path);
	ClassRegistry::bind_method(D_METHOD("set_walk_speed", "speed"), &ExploreCityController3D::set_walk_speed);
	ClassRegistry::bind_method(D_METHOD("get_walk_speed"), &ExploreCityController3D::get_walk_speed);
	ClassRegistry::bind_method(D_METHOD("set_run_speed", "speed"), &ExploreCityController3D::set_run_speed);
	ClassRegistry::bind_method(D_METHOD("get_run_speed"), &ExploreCityController3D::get_run_speed);
	ClassRegistry::bind_method(D_METHOD("set_car_speed", "speed"), &ExploreCityController3D::set_car_speed);
	ClassRegistry::bind_method(D_METHOD("get_car_speed"), &ExploreCityController3D::get_car_speed);
	ClassRegistry::bind_method(D_METHOD("set_bicycle_speed", "speed"), &ExploreCityController3D::set_bicycle_speed);
	ClassRegistry::bind_method(D_METHOD("get_bicycle_speed"), &ExploreCityController3D::get_bicycle_speed);
	ClassRegistry::bind_method(D_METHOD("set_flight_speed", "speed"), &ExploreCityController3D::set_flight_speed);
	ClassRegistry::bind_method(D_METHOD("get_flight_speed"), &ExploreCityController3D::get_flight_speed);
	ClassRegistry::bind_method(D_METHOD("set_look_sensitivity", "sensitivity"), &ExploreCityController3D::set_look_sensitivity);
	ClassRegistry::bind_method(D_METHOD("get_look_sensitivity"), &ExploreCityController3D::get_look_sensitivity);
	ClassRegistry::bind_method(D_METHOD("set_ground_collision_mask", "mask"), &ExploreCityController3D::set_ground_collision_mask);
	ClassRegistry::bind_method(D_METHOD("get_ground_collision_mask"), &ExploreCityController3D::get_ground_collision_mask);

	ADD_PROPERTY(PropertyInfo(Variant::OBJECT, "layout", PROPERTY_HINT_RESOURCE_TYPE, "ExploreCityLayout"), "set_layout", "get_layout");
	ADD_PROPERTY(PropertyInfo(Variant::INT, "travel_mode", PROPERTY_HINT_ENUM, "Walk,Car,Bicycle,Helicopter"), "set_travel_mode", "get_travel_mode");
	ADD_PROPERTY(PropertyInfo(Variant::ENTITY_PATH, "camera", PROPERTY_HINT_ENTITY_PATH_VALID_TYPES, "Camera3D"), "set_camera_path", "get_camera_path");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "walk_speed", PROPERTY_HINT_RANGE, "0.1,30,0.1,suffix:m/s"), "set_walk_speed", "get_walk_speed");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "run_speed", PROPERTY_HINT_RANGE, "0.1,40,0.1,suffix:m/s"), "set_run_speed", "get_run_speed");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "car_speed", PROPERTY_HINT_RANGE, "0.1,60,0.1,suffix:m/s"), "set_car_speed", "get_car_speed");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "bicycle_speed", PROPERTY_HINT_RANGE, "0.1,25,0.1,suffix:m/s"), "set_bicycle_speed", "get_bicycle_speed");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "flight_speed", PROPERTY_HINT_RANGE, "0.1,60,0.1,suffix:m/s"), "set_flight_speed", "get_flight_speed");
	ADD_PROPERTY(PropertyInfo(Variant::FLOAT, "look_sensitivity", PROPERTY_HINT_RANGE, "0.0001,0.02,0.0001,suffix:rad/px"), "set_look_sensitivity", "get_look_sensitivity");
	ADD_PROPERTY(PropertyInfo(Variant::INT, "ground_collision_mask", PROPERTY_HINT_LAYERS_3D_PHYSICS), "set_ground_collision_mask", "get_ground_collision_mask");

	ADD_SIGNAL(MethodInfo("map_toggled", PropertyInfo(Variant::BOOL, "open")));
	ADD_SIGNAL(MethodInfo("travel_mode_changed", PropertyInfo(Variant::INT, "mode")));
	ADD_SIGNAL(MethodInfo("travel_mode_rejected", PropertyInfo(Variant::INT, "mode")));
	BIND_ENUM_CONSTANT(WALK);
	BIND_ENUM_CONSTANT(CAR);
	BIND_ENUM_CONSTANT(BICYCLE);
	BIND_ENUM_CONSTANT(HELICOPTER);
}
