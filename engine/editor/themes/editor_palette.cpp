/**************************************************************************/
/*  editor_palette.cpp                                                    */

#include "editor_palette.h"

static Color _hex(uint32_t p_rgb) {
	return Color::hex((p_rgb << 8) | 0xff);
}

static const EditorPalette palettes[] = {
	{
			"UGN Cosmic",
			_hex(0x080D1B), // window
			_hex(0x0C1224), // field
			_hex(0x111A2F), // panel
			_hex(0x19243D), // raised
			_hex(0x24314E), // lifted
			_hex(0x304061), // lifted_lit
			_hex(0x233250), // line
			_hex(0x7486AC), // control_edge
			_hex(0x465B82), // control_edge_lit
			_hex(0xF1F5FF), // text
			_hex(0xC0CDEA), // text_soft
			_hex(0x95A7CC), // text_dim
			_hex(0xA78BFA), // accent
			_hex(0x6952AB), // accent_tint_edge
			_hex(0x252044), // accent_tint_fill
			_hex(0x67E8F9), // accent_text
	},
	{
			"Ember",
			_hex(0x0C0908), // window
			_hex(0x100C0A), // field
			_hex(0x17120F), // panel
			_hex(0x221B16), // raised
			_hex(0x2F251F), // lifted
			_hex(0x3A2E26), // lifted_lit
			_hex(0x261E19), // line
			_hex(0x807266), // control_edge
			_hex(0x44352A), // control_edge_lit
			_hex(0xF3EEEA), // text
			_hex(0xC4B8AE), // text_soft
			_hex(0xA89A90), // text_dim
			_hex(0xFF7A00), // accent
			_hex(0x6B3A10), // accent_tint_edge
			_hex(0x2B1A0C), // accent_tint_fill
			_hex(0xFF9A3D), // accent_text
	},
	{
			"Graphite",
			_hex(0x090A0A), // window
			_hex(0x0C0C0D), // field
			_hex(0x131314), // panel
			_hex(0x1C1D1E), // raised
			_hex(0x272729), // lifted
			_hex(0x2F3132), // lifted_lit
			_hex(0x1F2021), // line
			_hex(0x737477), // control_edge
			_hex(0x37383A), // control_edge_lit
			_hex(0xEEEFF0), // text
			_hex(0xB9BABC), // text_soft
			_hex(0x9B9D9F), // text_dim
			_hex(0xE4E7EC), // accent
			_hex(0x5A616C), // accent_tint_edge
			_hex(0x242830), // accent_tint_fill
			_hex(0xF1F3F6), // accent_text
	},
	{
			"Orchid",
			_hex(0x0B090C), // window
			_hex(0x0F0B12), // field
			_hex(0x16111A), // panel
			_hex(0x211A26), // raised
			_hex(0x2D2334), // lifted
			_hex(0x382B40), // lifted_lit
			_hex(0x241D2A), // line
			_hex(0x7E6F89), // control_edge
			_hex(0x42324C), // control_edge_lit
			_hex(0xF2EDF4), // text
			_hex(0xC1B7C8), // text_soft
			_hex(0xA598AD), // text_dim
			_hex(0xBE86FF), // accent
			_hex(0x5E279C), // accent_tint_edge
			_hex(0x291242), // accent_tint_fill
			_hex(0xCC9EFF), // accent_text
	},
	{
			"Tide",
			_hex(0x080A0C), // window
			_hex(0x0B0D11), // field
			_hex(0x101318), // panel
			_hex(0x171C23), // raised
			_hex(0x202830), // lifted
			_hex(0x28313D), // lifted_lit
			_hex(0x1A2128), // line
			_hex(0x697684), // control_edge
			_hex(0x2C3948), // control_edge_lit
			_hex(0xECEFF4), // text
			_hex(0xB1BBC7), // text_soft
			_hex(0x939DAA), // text_dim
			_hex(0x1BA7FF), // accent
			_hex(0x1A4A69), // accent_tint_edge
			_hex(0x0C202C), // accent_tint_fill
			_hex(0x4FBCFF), // accent_text
	},
};

const EditorPalette *EditorPalette::find(const String &p_name) {
	for (const EditorPalette &palette : palettes) {
		if (palette.name == p_name) {
			return &palette;
		}
	}
	return nullptr;
}
