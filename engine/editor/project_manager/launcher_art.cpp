/**************************************************************************/
/*  launcher_art.cpp                                                      */

#include "launcher_art.h"

#include "editor/project_manager/launcher_art.gen.h"
#include "scene/resources/image_texture.h"

namespace {

const Color DUSK_TONE = Color(0.0314f, 0.0510f, 0.1059f);
const Color WASH_CLEAR = Color(0.03f, 0.03f, 0.04f, 0.0f);
const Color WASH_TOP = Color(0.03f, 0.03f, 0.04f, 0.5f);
const Color WASH_BOTTOM = Color(0.03f, 0.03f, 0.04f, 0.94f);

// The top wash keeps the wordmark clear of the sky. The bottom one carries the headline.
const float TOP_WASH_SHARE = 0.18f;
const float BOTTOM_WASH_SHARE = 0.4f;

// The part of the picture that fills a panel of this size without stretching, centered.
Rect2 cover_region(const Size2 &p_picture, const Size2 &p_panel) {
	const float scale = MIN(p_picture.x / p_panel.x, p_picture.y / p_panel.y);
	const Size2 region = p_panel * scale;
	return Rect2((p_picture - region) / 2, region);
}

} //namespace

void LauncherArt::_notification(int p_what) {
	if (p_what != NOTIFICATION_DRAW) {
		return;
	}
	const Size2 size = get_size();
	draw_rect(Rect2(Vector2(), size), DUSK_TONE);
	// The panel has no size while it is hidden.
	if (picture.is_valid() && size.x > 0 && size.y > 0) {
		draw_texture_rect_region(picture, Rect2(Vector2(), size), cover_region(picture->get_size(), size));
	}

	const float top = size.y * TOP_WASH_SHARE;
	const float bottom = size.y * BOTTOM_WASH_SHARE;
	draw_polygon({ Vector2(0, 0), Vector2(size.x, 0), Vector2(size.x, top), Vector2(0, top) }, { WASH_TOP, WASH_TOP, WASH_CLEAR, WASH_CLEAR });
	draw_polygon({ Vector2(0, size.y - bottom), Vector2(size.x, size.y - bottom), Vector2(size.x, size.y), Vector2(0, size.y) }, { WASH_CLEAR, WASH_CLEAR, WASH_BOTTOM, WASH_BOTTOM });
}

Ref<Image> LauncherArt::load_picture() {
	// The Image constructor that takes bytes tries PNG first and prints errors for a JPEG.
	Vector<uint8_t> bytes;
	bytes.resize(sizeof(launcher_art_jpg));
	memcpy(bytes.ptrw(), launcher_art_jpg, sizeof(launcher_art_jpg));
	Ref<Image> image;
	image.instantiate();
	image->load_jpg_from_buffer(bytes);
	return image;
}

LauncherArt::LauncherArt() {
	set_mouse_filter(MOUSE_FILTER_IGNORE);
	// The picture is larger than most panels, so it is drawn smaller and needs mipmaps to stay sharp.
	set_texture_filter(TEXTURE_FILTER_LINEAR_WITH_MIPMAPS);

	const Ref<Image> image = load_picture();
	ERR_FAIL_COND_MSG(image->is_empty(), "The launcher picture failed to decode.");
	image->generate_mipmaps();
	picture = ImageTexture::create_from_image(image);
}
