#pragma once

#include "scene/ui/control.h"

class ExploreCityController3D;

// Native canvas map and touch overlay. Screen coordinates are local to this
// Control, so viewport stretching and Android display scaling stay aligned.
class ExploreCityMap : public Control {
	ORBLIT_CLASS(ExploreCityMap, Control);

	EntityPath controller_path = EntityPath("../../Player");
	Vector2 center;
	real_t zoom = 1.7;
	bool was_open = false;
	bool touch_visible = false;
	bool has_waypoint = false;
	Vector2 waypoint;
	String status;
	int map_pointer = -1;
	int move_pointer = -1;
	int look_pointer = -1;
	int up_pointer = -1;
	int down_pointer = -1;
	Vector2 press_position;
	Vector2 last_position;
	Vector2 stick_origin;
	Vector2 stick_value;
	bool dragged = false;
	Vector2 second_position;
	int pinch_pointer = -1;
	real_t pinch_distance = 0;

	ExploreCityController3D *_controller() const;
	Rect2 _view(bool p_full) const;
	Rect2 _mode_button(int p_mode) const;
	Rect2 _map_button() const;
	Rect2 _zoom_button(bool p_in) const;
	Rect2 _up_button() const;
	Rect2 _down_button() const;
	void _text(const Vector2 &p_at, const String &p_text, int p_size = 16, const Color &p_color = Color(0.89, 0.94, 1));
	void _button(const Rect2 &p_rect, const String &p_text, bool p_active = false);
	void _draw_map(bool p_full);
	void _zoom_at(real_t p_factor, const Vector2 &p_at);
	void _pointer(const Vector2 &p_at, int p_index, bool p_pressed, bool p_canceled = false);
	void _drag(const Vector2 &p_at, int p_index, const Vector2 &p_relative);
	void _reset_touches();
	void _select_destination(const Vector2 &p_at);

protected:
	static void register_members();
	void _notification(int p_what);
	void gui_input(const Ref<InputEvent> &p_event) override;

public:
	ExploreCityMap();
	void set_controller_path(const EntityPath &p_path) { controller_path = p_path; }
	EntityPath get_controller_path() const { return controller_path; }
	void set_touch_visible(bool p_visible) {
		touch_visible = p_visible;
		queue_redraw();
	}
	bool is_touch_visible() const { return touch_visible; }
};
