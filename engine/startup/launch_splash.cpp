/**************************************************************************/
/*  launch_splash.cpp                                                     */

#include "launch_splash.h"

#include "core/config/project_settings.h"
#include "core/input/input_event.h"
#include "core/io/resource_loader.h"
#include "core/os/os.h"
#include "scene/resources/image_texture.h"
#include "scene/resources/video_stream.h"
#include "scene/stage/stage.h"
#include "scene/stage/viewport.h"
#include "scene/ui/aspect_ratio_container.h"
#include "scene/ui/color_rect.h"
#include "scene/ui/texture_rect.h"
#include "scene/ui/video_stream_player.h"
#include "startup/launch_logo.gen.h"

namespace {

// Seconds a still screen spends on each part of its time.
constexpr double FADE_IN = 0.8;
constexpr double HOLD = 1.6;
constexpr double FADE_OUT = 0.5;
constexpr double STILL_TIME = FADE_IN + HOLD + FADE_OUT;

// A long frame, such as the first one while shaders build, must not skip time.
constexpr double LONGEST_STEP = 0.1;

// The last screen stays opaque until this many frames in a row are shorter than SLOW_STEP, or
// until WARM_LIMIT seconds have passed on a device that never gets there.
constexpr int QUIET_FRAMES = 4;
constexpr double SLOW_STEP = 0.05;
constexpr double WARM_LIMIT = 3.0;

const Color ORBLIT_BACKGROUND(0.0314, 0.0510, 0.1059);
const Color ENTRY_BACKGROUND(0, 0, 0);

bool is_button_press(const Ref<InputEvent> &p_event) {
	const InputEvent *event = p_event.ptr();
	// A tap also arrives as a made-up mouse click, which would skip a second screen.
	if (event->get_device() == InputEvent::DEVICE_ID_EMULATION) {
		return false;
	}
	// A scroll arrives as a run of button presses.
	const InputEventMouseButton *mouse = Object::cast_to<InputEventMouseButton>(event);
	if (mouse && mouse->get_button_index() >= MouseButton::WHEEL_UP && mouse->get_button_index() <= MouseButton::WHEEL_RIGHT) {
		return false;
	}
	const bool button = mouse || Object::cast_to<InputEventKey>(event) ||
			Object::cast_to<InputEventScreenTouch>(event) || Object::cast_to<InputEventJoypadButton>(event);
	return button && event->is_pressed() && !event->is_echo();
}

// Zero for a file without Theora video. It loads all the same, then never ends.
Size2 get_video_size(const Ref<VideoStream> &p_stream) {
	const Ref<VideoStreamPlayback> playback = p_stream->instantiate_playback();
	const Ref<Texture2D> picture = playback.is_valid() ? playback->get_texture() : Ref<Texture2D>();
	return picture.is_valid() ? picture->get_size() : Size2();
}

} // namespace

LaunchSplash::LaunchSplash(Entity *p_main_scene, const PackedStringArray &p_entries) :
		main_scene(p_main_scene), entries(p_entries) {
	set_layer(RSE::CANVAS_LAYER_MAX);
	set_run_mode(RUN_MODE_ALWAYS);
	set_internal_frame_enabled(true);
	set_input_enabled(true);

	backdrop = memnew(ColorRect);
	backdrop->set_anchors_and_offsets_preset(Control::PRESET_FULL_RECT);
	backdrop->set_color(GLOBAL_GET("application/boot_splash/bg_color"));
	add_child(backdrop);
}

LaunchSplash::~LaunchSplash() {
	if (main_scene) {
		memdelete(main_scene);
	}
	if (warming) {
		Stage::get_singleton()->set_pause(was_paused);
	}
}

void LaunchSplash::_notification(int p_what) {
	switch (p_what) {
		case NOTIFICATION_START: {
			last_ticks = OS::get_singleton()->get_ticks_usec();
			_show_orblit_screen();
		} break;

		case NOTIFICATION_INTERNAL_FRAME: {
			// Real time, so the project's time scale does not stretch the screens.
			const uint64_t now = OS::get_singleton()->get_ticks_usec();
			advance(MIN((now - last_ticks) / 1000000.0, LONGEST_STEP));
			last_ticks = now;
		} break;
	}
}

void LaunchSplash::input(const Ref<InputEvent> &p_event) {
	if (!_is_showing()) {
		return;
	}
	// Input events do not reach the game during the screens.
	Entity::get_viewport()->set_input_as_handled();
	if (!screen_entry.is_empty() && is_button_press(p_event)) {
		_show_next();
	}
}

void LaunchSplash::advance(double p_seconds) {
	if (!_is_showing()) {
		return;
	}
	screen_time += p_seconds;
	if (video ? !video->is_playing() : screen_time >= STILL_TIME) {
		_show_next();
		return;
	}
	if (video) {
		return;
	}
	if (warming) {
		_hold_until_quiet(p_seconds);
	}
	const double opacity = CLAMP(MIN(screen_time / FADE_IN, (STILL_TIME - screen_time) / FADE_OUT), 0.0, 1.0);
	screen->set_modulate(Color(1, 1, 1, opacity));
	if (screen_time >= FADE_IN) {
		// The first screen has covered the boot color, so later fades go to black.
		backdrop->set_color(ENTRY_BACKGROUND);
		_warm_up();
	}
}

float LaunchSplash::get_opacity() const {
	return screen->get_modulate().a;
}

void LaunchSplash::_add_screen(const Color &p_color) {
	screen = memnew(ColorRect);
	screen->set_anchors_and_offsets_preset(Control::PRESET_FULL_RECT);
	screen->set_color(p_color);
	screen->set_modulate(Color(1, 1, 1, 0));
	add_child(screen);
	screen_time = 0.0;
}

void LaunchSplash::_add_picture(const Ref<Texture2D> &p_texture, const Rect2 &p_area) {
	TextureRect *picture = memnew(TextureRect);
	picture->set_texture(p_texture);
	picture->set_texture_filter(CanvasItem::TEXTURE_FILTER_LINEAR_WITH_MIPMAPS);
	picture->set_expand_mode(TextureRect::EXPAND_IGNORE_SIZE);
	picture->set_stretch_mode(TextureRect::STRETCH_KEEP_ASPECT_CENTERED);
	picture->set_anchor(SIDE_LEFT, p_area.position.x);
	picture->set_anchor(SIDE_TOP, p_area.position.y);
	picture->set_anchor(SIDE_RIGHT, p_area.get_end().x);
	picture->set_anchor(SIDE_BOTTOM, p_area.get_end().y);
	screen->add_child(picture);
}

void LaunchSplash::_show_orblit_screen() {
	_add_screen(ORBLIT_BACKGROUND);
	const Ref<Image> logo = memnew(Image(launch_logo_png, sizeof(launch_logo_png)));
	logo->generate_mipmaps();
	_add_picture(ImageTexture::create_from_image(logo), Rect2(0.2, 0.31, 0.6, 0.38));
}

bool LaunchSplash::_show_entry(const String &p_entry) {
	const Ref<Resource> resource = ResourceLoader::load(p_entry);
	const Ref<VideoStream> stream = resource;
	const Ref<Texture2D> picture = resource;
	const Size2 video_size = stream.is_valid() ? get_video_size(stream) : Size2();
	if (video_size.y == 0 && picture.is_null()) {
		WARN_PRINT(vformat("Startup screen \"%s\" is not a video or an image that can be opened.", p_entry));
		return false;
	}
	screen_entry = p_entry;
	_add_screen(ENTRY_BACKGROUND);
	if (stream.is_valid()) {
		_play_video(stream, video_size.aspect());
	} else {
		_add_picture(picture, Rect2(0, 0, 1, 1));
	}
	return true;
}

void LaunchSplash::_play_video(const Ref<VideoStream> &p_stream, float p_ratio) {
	screen->set_modulate(Color(1, 1, 1, 1));

	AspectRatioContainer *frame = memnew(AspectRatioContainer);
	frame->set_anchors_and_offsets_preset(Control::PRESET_FULL_RECT);
	frame->set_ratio(p_ratio);
	screen->add_child(frame);

	video = memnew(VideoStreamPlayer);
	video->set_expand(true);
	video->set_stream(p_stream);
	frame->add_child(video);
	video->play();
}

void LaunchSplash::_show_next() {
	// Freed later, because a key press can end a screen while input is passed on.
	screen->hide();
	screen->queue_destroy();
	video = nullptr;
	while (next_entry < entries.size()) {
		if (_show_entry(entries[next_entry++])) {
			return;
		}
	}
	_enter_main_scene();
}

void LaunchSplash::_warm_up() {
	Stage *stage = get_stage();
	const bool last_screen = next_entry >= entries.size();
	// A game that chose a scene of its own is handled when the screens end.
	if (warming || !last_screen || stage->get_current_scene() || stage->is_scene_change_pending()) {
		return;
	}
	was_paused = stage->is_paused();
	stage->set_pause(true);
	stage->add_current_scene(main_scene);
	main_scene = nullptr;
	warming = true;
	// The screen is opaque here, so the scene can only show through the fade out.
	backdrop->hide();
}

void LaunchSplash::_hold_until_quiet(double p_seconds) {
	warm_time += p_seconds;
	quiet_frames = p_seconds < SLOW_STEP ? quiet_frames + 1 : 0;
	if (quiet_frames < QUIET_FRAMES && warm_time < WARM_LIMIT) {
		screen_time = MIN(screen_time, FADE_IN + HOLD);
	}
}

void LaunchSplash::_enter_main_scene() {
	Stage *stage = get_stage();
	if (warming) {
		stage->set_pause(was_paused);
		warming = false;
	} else if (stage->get_current_scene() || stage->is_scene_change_pending()) {
		// The game changed to a scene of its own while the screens played.
		memdelete(main_scene);
	} else {
		stage->add_current_scene(main_scene);
	}
	main_scene = nullptr;
	queue_destroy();
}
