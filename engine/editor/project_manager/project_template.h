/**************************************************************************/
/*  project_template.h                                                    */

#pragma once

#include "core/config/project_settings.h"
#include "core/error/error_list.h"
#include "core/string/ustring.h"

// The starting points on the New project page. Templates build a native scene
// or copy a complete project embedded in the editor, ready to edit and run.
class ProjectTemplates {
public:
	enum Tone {
		TONE_ACCENT,
		TONE_INFO,
		TONE_SUCCESS,
		TONE_WARNING,
	};

	struct Entry {
		const char *id;
		const char *title;
		const char *blurb;
		const char *icon;
		Tone tone;
	};

	// The template that is a finished scene to explore, not a blank start.
	static constexpr const char *SAMPLE_ID = "lantern_cove";
	static constexpr const char *COSMIC_COLLECTOR_ID = "cosmic_collector";
	static constexpr const char *ORBITAL_COURSE_ID = "orbital_course";
	static constexpr const char *NEON_DISTRICT_ID = "neon_district";
	static constexpr const char *AFTERLIGHT_DISTRICT_ID = "afterlight_district";
	static constexpr const char *EXPLORE_CITY_ID = "explore_city";

	static int get_count();
	static const Entry &get_entry(int p_index);
	// Returns -1 for an id that no template has.
	static int find_index(const String &p_id);

	// Writes the template files into the project folder and adds required
	// settings. Bundled projects preserve the wizard's name and renderer, and
	// refuse to replace existing project files.
	static Error apply(const String &p_id, const String &p_dir, ProjectSettings::CustomMap &r_settings);
};
