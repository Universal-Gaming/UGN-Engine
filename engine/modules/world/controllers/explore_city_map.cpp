#include "explore_city_map.h"

#include "explore_city_controller.h"
#include "explore_city_layout.h"

#include "core/config/engine.h"
#include "core/input/input_event.h"
#include "core/object/class_registry.h"
#include "core/os/os.h"
#include "scene/resources/font.h"

ExploreCityMap::ExploreCityMap() {
	set_mouse_filter(MOUSE_FILTER_PASS);
	set_clip_contents(true);
}

ExploreCityController3D *ExploreCityMap::_controller() const {
	return Object::cast_to<ExploreCityController3D>(get_entity_or_null(controller_path));
}

Rect2 ExploreCityMap::_view(bool p_full) const {
	const Vector2 size = get_size();
	return p_full ? Rect2(Vector2(18, 100), Vector2(MAX(1.0f, size.x - 36), MAX(1.0f, size.y - 170))) : Rect2(Vector2(MAX(8.0f, size.x - 236), 82), Vector2(218, 190));
}

Rect2 ExploreCityMap::_mode_button(int p_mode) const {
	const real_t width = MIN(real_t(126), (get_size().x - 36) / 4);
	return Rect2(Vector2(18 + p_mode * width, 18), Vector2(width - 5, 42));
}

Rect2 ExploreCityMap::_map_button() const {
	return Rect2(Vector2(get_size().x - 126, get_size().y - 58), Vector2(108, 42));
}

Rect2 ExploreCityMap::_zoom_button(bool p_in) const {
	return Rect2(Vector2(get_size().x - (p_in ? 70 : 126), 108), Vector2(48, 42));
}

Rect2 ExploreCityMap::_up_button() const {
	return Rect2(Vector2(get_size().x - 126, get_size().y - 172), Vector2(108, 46));
}

Rect2 ExploreCityMap::_down_button() const {
	return Rect2(Vector2(get_size().x - 126, get_size().y - 116), Vector2(108, 46));
}

void ExploreCityMap::_text(const Vector2 &p_at, const String &p_text, int p_size, const Color &p_color) {
	const Ref<Font> font = get_theme_default_font();
	if (font.is_valid()) {
		draw_string(font, p_at, p_text, HORIZONTAL_ALIGNMENT_LEFT, -1, p_size, p_color);
	}
}

void ExploreCityMap::_button(const Rect2 &p_rect, const String &p_text, bool p_active) {
	draw_rect(p_rect, p_active ? Color(0.08, 0.43, 0.47, 0.96) : Color(0.045, 0.075, 0.11, 0.93));
	draw_rect(p_rect, Color(0.32, 0.59, 0.62), false, 1);
	_text(p_rect.position + Vector2(10, 27), p_text, 15);
}

void ExploreCityMap::_draw_map(bool p_full) {
	ExploreCityController3D *actor = _controller();
	if (actor == nullptr || actor->get_layout().is_null()) {
		return;
	}
	const Ref<ExploreCityLayout> layout = actor->get_layout();
	const Rect2 view = _view(p_full);
	const Vector3 position = actor->get_global_position();
	const Vector2 player(position.x, position.z);
	const Vector2 origin = p_full ? center : player;
	const real_t scale = p_full ? zoom : 2.3;
	draw_rect(view, Color(0.065, 0.14, 0.145, 0.97));
	for (const Variant &item : layout->get_roads()) {
		if (item.get_type() != Variant::RECT2) {
			continue;
		}
		const Rect2 road = item;
		if (!road.is_finite()) {
			continue;
		}
		Rect2 rect(ExploreCityLayout::project(road.position, origin, scale, view), road.size * scale);
		rect = rect.intersection(view);
		if (rect.has_area()) {
			draw_rect(rect, Color(0.37, 0.43, 0.46));
		}
	}
	for (const Variant &item : layout->get_buildings()) {
		if (item.get_type() != Variant::RECT2) {
			continue;
		}
		const Rect2 building = item;
		if (!building.is_finite()) {
			continue;
		}
		Rect2 rect(ExploreCityLayout::project(building.position, origin, scale, view), building.size * scale);
		rect = rect.intersection(view);
		if (rect.has_area()) {
			draw_rect(rect, Color(0.62, 0.64, 0.60));
			draw_rect(rect, Color(0.81, 0.81, 0.70), false, 1);
		}
	}
	for (const Variant &item : layout->get_landmarks()) {
		if (item.get_type() != Variant::DICTIONARY) {
			continue;
		}
		const Dictionary mark = item;
		if (!mark.has("position") || mark["position"].get_type() != Variant::VECTOR2) {
			continue;
		}
		const Vector2 point = ExploreCityLayout::project(mark["position"], origin, scale, view);
		if (view.grow(-12).has_point(point)) {
			draw_circle(point, 4, Color(1, 0.77, 0.35));
			if (p_full) {
				_text(point + Vector2(9, -7), mark.get("name", "Landmark"), 14);
			}
		}
	}
	if (has_waypoint) {
		const Vector2 point = ExploreCityLayout::project(waypoint, origin, scale, view);
		if (view.grow(-9).has_point(point)) {
			draw_circle(point, 8, Color(1, 0.65, 0.20), false, 2);
		}
	}
	const Vector2 marker = ExploreCityLayout::project(player, origin, scale, view);
	if (view.grow(-9).has_point(marker)) {
		const real_t heading = actor->get_global_rotation().y;
		Vector<Vector2> arrow;
		for (const Vector2 &point : { Vector2(0, -11), Vector2(7, 8), Vector2(0, 4), Vector2(-7, 8) }) {
			arrow.push_back(marker + point.rotated(-heading));
		}
		draw_colored_polygon(arrow, Color(0.25, 1, 0.91));
	}
	draw_rect(view, Color(0.36, 0.61, 0.62), false, 2);
	_text(view.position + Vector2(10, 23), "N  /  MERIDIAN CITY", 13);
}

void ExploreCityMap::_zoom_at(real_t p_factor, const Vector2 &p_at) {
	if (!Math::is_finite(p_factor) || p_factor <= 0) {
		return;
	}
	const Vector2 before = ExploreCityLayout::unproject(p_at, center, zoom, _view(true));
	zoom = CLAMP(zoom * p_factor, real_t(0.5), real_t(12));
	center += before - ExploreCityLayout::unproject(p_at, center, zoom, _view(true));
}

void ExploreCityMap::_select_destination(const Vector2 &p_at) {
	ExploreCityController3D *actor = _controller();
	if (actor == nullptr || !_view(true).has_point(p_at)) {
		return;
	}
	const Vector2 destination = ExploreCityLayout::unproject(p_at, center, zoom, _view(true));
	if (actor->teleport_to(destination)) {
		const Vector3 arrived = actor->get_global_position();
		waypoint = Vector2(arrived.x, arrived.z);
		has_waypoint = true;
		status = "Destination reached. Safe arrival marked in amber.";
	} else {
		status = "No safe arrival here. Choose a street or open plaza.";
	}
}

void ExploreCityMap::_reset_touches() {
	map_pointer = move_pointer = look_pointer = up_pointer = down_pointer = pinch_pointer = -1;
	pinch_distance = 0;
	stick_value = Vector2();
	if (ExploreCityController3D *actor = _controller()) {
		actor->set_touch_move(Vector2());
		actor->set_touch_action(false, false);
	}
}

void ExploreCityMap::_pointer(const Vector2 &p_at, int p_index, bool p_pressed, bool p_canceled) {
	ExploreCityController3D *actor = _controller();
	if (actor == nullptr) {
		return;
	}
	if (!p_pressed) {
		if (p_index == pinch_pointer) {
			pinch_pointer = -1;
			dragged = true;
		}
		if (p_index == map_pointer) {
			if (!dragged && !p_canceled && actor->is_map_open()) {
				_select_destination(p_at);
			}
			map_pointer = pinch_pointer = -1;
		}
		if (p_index == move_pointer) {
			move_pointer = -1;
			stick_value = Vector2();
			actor->set_touch_move(Vector2());
		}
		if (p_index == look_pointer) {
			look_pointer = -1;
		}
		if (p_index == up_pointer) {
			up_pointer = -1;
		}
		if (p_index == down_pointer) {
			down_pointer = -1;
		}
		actor->set_touch_action(up_pointer != -1, down_pointer != -1);
		return;
	}
	for (int i = 0; i < 4; i++) {
		if (_mode_button(i).has_point(p_at)) {
			_reset_touches();
			actor->set_travel_mode(i);
			return;
		}
	}
	if (_map_button().has_point(p_at) || (!actor->is_map_open() && _view(false).has_point(p_at))) {
		_reset_touches();
		actor->set_map_open(!actor->is_map_open());
		return;
	}
	if (actor->is_map_open()) {
		if (_zoom_button(true).has_point(p_at) || _zoom_button(false).has_point(p_at)) {
			_zoom_at(_zoom_button(true).has_point(p_at) ? 1.35 : 1 / 1.35, _view(true).get_center());
		} else if (_view(true).has_point(p_at) && map_pointer == -1) {
			map_pointer = p_index;
			press_position = last_position = p_at;
			dragged = false;
		} else if (_view(true).has_point(p_at) && pinch_pointer == -1) {
			pinch_pointer = p_index;
			second_position = p_at;
			pinch_distance = p_at.distance_to(last_position);
			dragged = true;
		}
		return;
	}
	if (!touch_visible) {
		return;
	}
	if (_up_button().has_point(p_at)) {
		up_pointer = p_index;
	} else if (_down_button().has_point(p_at) && (actor->get_travel_mode() == 0 || actor->get_travel_mode() == 3)) {
		down_pointer = p_index;
	} else if (p_at.x < get_size().x * 0.42 && p_at.y > get_size().y * 0.45 && move_pointer == -1) {
		move_pointer = p_index;
		stick_origin = p_at;
	} else if (look_pointer == -1) {
		look_pointer = p_index;
	}
	actor->set_touch_action(up_pointer != -1, down_pointer != -1);
}

void ExploreCityMap::_drag(const Vector2 &p_at, int p_index, const Vector2 &p_relative) {
	ExploreCityController3D *actor = _controller();
	if (actor == nullptr) {
		return;
	}
	if (actor->is_map_open()) {
		if (p_index == map_pointer || p_index == pinch_pointer) {
			if (pinch_pointer != -1) {
				if (p_index == pinch_pointer) {
					second_position = p_at;
				} else {
					last_position = p_at;
				}
				const real_t distance = second_position.distance_to(last_position);
				if (pinch_distance > 8 && distance > 8) {
					_zoom_at(distance / pinch_distance, (second_position + last_position) * 0.5);
				}
				pinch_distance = distance;
			} else {
				dragged = dragged || press_position.distance_to(p_at) > 6;
				if (dragged) {
					center -= (p_at - last_position) / zoom;
				}
				last_position = p_at;
			}
		}
	} else if (p_index == move_pointer) {
		stick_value = ((p_at - stick_origin) / 64).limit_length();
		actor->set_touch_move(stick_value);
	} else if (p_index == look_pointer) {
		actor->apply_look(p_relative);
	}
}

void ExploreCityMap::gui_input(const Ref<InputEvent> &p_event) {
	if (Engine::get_singleton()->is_editor_hint()) {
		return;
	}
	ExploreCityController3D *actor = _controller();
	if (actor == nullptr) {
		return;
	}
	bool handled = false;
	const Ref<InputEventMouseButton> mouse = p_event;
	if (mouse.is_valid() && mouse->get_device() != InputEvent::DEVICE_ID_EMULATION) {
		if (mouse->get_button_index() == MouseButton::LEFT) {
			bool over_ui = _map_button().has_point(mouse->get_position()) || _view(false).has_point(mouse->get_position());
			for (int i = 0; i < 4; i++) {
				over_ui = over_ui || _mode_button(i).has_point(mouse->get_position());
			}
			if (actor->is_map_open() || over_ui || map_pointer == -2) {
				_pointer(mouse->get_position(), -2, mouse->is_pressed());
				handled = true;
			}
		} else if (mouse->is_pressed() && actor->is_map_open()) {
			if (mouse->get_button_index() == MouseButton::WHEEL_UP || mouse->get_button_index() == MouseButton::WHEEL_DOWN) {
				_zoom_at(mouse->get_button_index() == MouseButton::WHEEL_UP ? 1.15 : 1 / 1.15, mouse->get_position());
				handled = true;
			}
		}
	}
	const Ref<InputEventMouseMotion> motion = p_event;
	if (motion.is_valid() && motion->get_device() != InputEvent::DEVICE_ID_EMULATION && actor->is_map_open()) {
		_drag(motion->get_position(), -2, motion->get_relative());
		handled = true;
	}
	const Ref<InputEventScreenTouch> touch = p_event;
	if (touch.is_valid()) {
		touch_visible = true;
		_pointer(touch->get_position(), touch->get_index(), touch->is_pressed(), touch->is_canceled());
		handled = true;
	}
	const Ref<InputEventScreenDrag> drag = p_event;
	if (drag.is_valid()) {
		_drag(drag->get_position(), drag->get_index(), drag->get_relative());
		handled = true;
	}
	const Ref<InputEventMagnifyGesture> magnify = p_event;
	if (magnify.is_valid() && actor->is_map_open()) {
		_zoom_at(magnify->get_factor(), magnify->get_position());
		handled = true;
	}
	if (handled) {
		accept_event();
	}
}

void ExploreCityMap::_notification(int p_what) {
	switch (p_what) {
		case NOTIFICATION_ENTER_STAGE: {
			set_frame_enabled(!Engine::get_singleton()->is_editor_hint());
			touch_visible = touch_visible || OS::get_singleton()->has_feature("mobile");
		} break;
		case NOTIFICATION_FRAME: {
			if (ExploreCityController3D *actor = _controller()) {
				if (actor->is_map_open() != was_open) {
					_reset_touches();
					was_open = actor->is_map_open();
					if (was_open) {
						const Vector3 pos = actor->get_global_position();
						center = Vector2(pos.x, pos.z);
						status = "Tap to travel / drag to pan / scroll or pinch to zoom";
					}
				}
			}
			queue_redraw();
		} break;
		case NOTIFICATION_APPLICATION_FOCUS_OUT:
		case NOTIFICATION_WM_WINDOW_FOCUS_OUT:
		case NOTIFICATION_EXIT_STAGE:
		case NOTIFICATION_RESIZED: {
			_reset_touches();
		} break;
		case NOTIFICATION_DRAW: {
			if (Engine::get_singleton()->is_editor_hint()) {
				break;
			}
			ExploreCityController3D *actor = _controller();
			const bool full = actor && actor->is_map_open();
			if (full) {
				draw_rect(Rect2(Vector2(), get_size()), Color(0.015, 0.03, 0.05, 0.97));
			}
			_draw_map(full);
			static const char *names[] = { "1  WALK", "2  DRIVE", "3  CYCLE", "4  FLY" };
			for (int i = 0; i < 4; i++) {
				_button(_mode_button(i), names[i], actor && actor->get_travel_mode() == i);
			}
			_button(_map_button(), full ? "CLOSE / M" : "MAP / M");
			if (full) {
				_button(_zoom_button(true), "+");
				_button(_zoom_button(false), "-");
				_text(Vector2(20, get_size().y - 82), status, 15);
			} else {
				if (!touch_visible) {
					draw_rect(Rect2(18, 66, MIN(740.0f, MAX(1.0f, get_size().x - 272)), 50), Color(0.025, 0.05, 0.075, 0.9));
					_text(Vector2(28, 85), "WASD move   Shift run   Space jump / brake / rise   Ctrl descend", 14);
					_text(Vector2(28, 106), "Hold right mouse and drag to look   M opens the map", 14);
				}
				if (actor) {
					_text(Vector2(20, get_size().y - 26), vformat("MERIDIAN  /  %d km/h", int(actor->get_velocity().length() * 3.6)), 15);
				}
				if (touch_visible) {
					const Vector2 stick = move_pointer == -1 ? Vector2(100, get_size().y - 110) : stick_origin;
					draw_circle(stick, 65, Color(0.12, 0.27, 0.31, 0.65));
					draw_circle(stick + stick_value * 45, 25, Color(0.38, 0.8, 0.8, 0.85));
					const int mode = actor ? actor->get_travel_mode() : 0;
					_button(_up_button(), mode == 3 ? "RISE" : (mode == 0 ? "JUMP" : "BRAKE"));
					if (mode == 0 || mode == 3) {
						_button(_down_button(), mode == 3 ? "DESCEND" : "RUN");
					}
				}
			}
		} break;
	}
}

void ExploreCityMap::register_members() {
	ClassRegistry::bind_method(D_METHOD("set_controller_path", "path"), &ExploreCityMap::set_controller_path);
	ClassRegistry::bind_method(D_METHOD("get_controller_path"), &ExploreCityMap::get_controller_path);
	ClassRegistry::bind_method(D_METHOD("set_touch_visible", "visible"), &ExploreCityMap::set_touch_visible);
	ClassRegistry::bind_method(D_METHOD("is_touch_visible"), &ExploreCityMap::is_touch_visible);
	ADD_PROPERTY(PropertyInfo(Variant::ENTITY_PATH, "controller_path", PROPERTY_HINT_ENTITY_PATH_VALID_TYPES, "ExploreCityController3D"), "set_controller_path", "get_controller_path");
	ADD_PROPERTY(PropertyInfo(Variant::BOOL, "touch_visible"), "set_touch_visible", "is_touch_visible");
}
