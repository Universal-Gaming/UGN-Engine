/**************************************************************************/
/*  new_project_page.cpp                                                  */

#include "new_project_page.h"

#include "core/object/callable_mp.h"
#include "editor/project_manager/project_form.h"
#include "editor/project_manager/project_stepper.h"
#include "editor/themes/editor_scale.h"
#include "scene/ui/box_container.h"
#include "scene/ui/button.h"
#include "scene/ui/label.h"
#include "scene/ui/margin_container.h"
#include "scene/ui/panel_container.h"
#include "scene/ui/scroll_container.h"

// The column stays readable on a wide window, and the page keeps a margin on a narrow one.
static const int COLUMN_MAX_WIDTH = 860;
static const int PAGE_MARGIN = 32;
static const int BUTTON_HEIGHT = 32;

struct StepText {
	const char *heading;
	const char *lead;
	const char *action;
};

static const StepText step_texts[ProjectForm::STEP_COUNT] = {
	{ TTRC("Pick a template"), TTRC("Start close to your idea. You can change anything later."), TTRC("Next: Details") },
	{ TTRC("Name your project"), TTRC("Choose where it lives."), TTRC("Next: Renderer") },
	{ TTRC("Pick a renderer"), TTRC("You can change this later in Project settings."), TTRC("Next: Create") },
	{ TTRC("Check and create"), TTRC("One last look before UGN Engine makes the folder."), TTRC("Create project") },
};

void NewProjectPage::_update() {
	const int step = form->get_step();
	// The icons come from the editor theme, which the page does not have until it is in the stage.
	const bool themed = is_inside_stage();

	stepper->set_current(step);
	heading->set_text(step_texts[step].heading);
	lead->set_text(step_texts[step].lead);

	const bool first = step == ProjectForm::STEP_TEMPLATE;
	left_button->set_text(first ? TTRC("Cancel") : TTRC("Back"));
	left_button->set_button_icon(themed && !first ? get_editor_theme_icon(SNAME("ChevronLeft")) : Ref<Texture2D>());

	// Going on points forward. Making the project ends in a tick, before the words.
	const bool last = step == ProjectForm::STEP_CREATE;
	next_button->set_text(step_texts[step].action);
	next_button->set_icon_alignment(last ? HORIZONTAL_ALIGNMENT_LEFT : HORIZONTAL_ALIGNMENT_RIGHT);
	next_button->set_button_icon(themed ? get_editor_theme_icon(last ? SNAME("Check") : SNAME("ChevronRight")) : Ref<Texture2D>());
	// The templates and the renderers are cards of their own, so they sit straight on the page.
	const bool cards = step == ProjectForm::STEP_TEMPLATE || step == ProjectForm::STEP_RENDERER;
	form_card->set_theme_type_variation(cards ? "ProjectFormBare" : "ProjectFormCard");
	next_button->set_disabled(!form->is_ready());
}

void NewProjectPage::_update_side_margins() {
	const int side = MAX(EDSCALE_RND(PAGE_MARGIN), int((get_size().x - EDSCALE * COLUMN_MAX_WIDTH) / 2));
	for (MarginContainer *margins : { content, footer_bar }) {
		margins->add_theme_constant_override("margin_left", side);
		margins->add_theme_constant_override("margin_right", side);
	}
}

void NewProjectPage::_content_resized() {
	// The scroll area is as tall as its content, so a change in the content moves the footer.
	queue_sort();
}

void NewProjectPage::_left_pressed() {
	if (form->get_step() == ProjectForm::STEP_TEMPLATE) {
		close();
	} else {
		form->back();
	}
}

void NewProjectPage::_next_pressed() {
	form->next();
}

void NewProjectPage::shortcut_input(const Ref<InputEvent> &p_event) {
	// Escape does what the left button does, so it steps back before it leaves.
	if (is_visible_in_stage() && p_event->is_action_pressed(SNAME("ui_cancel"), false, true)) {
		_left_pressed();
		accept_event();
	}
}

void NewProjectPage::_notification(int p_what) {
	switch (p_what) {
		case NOTIFICATION_THEME_CHANGED: {
			wordmark->set_button_icon(get_editor_theme_icon(SNAME("OrblitWordmark")));
			_update();
		} break;
		case NOTIFICATION_RESIZED: {
			_update_side_margins();
		} break;
		case NOTIFICATION_SORT_CHILDREN: {
			const Size2 size = get_size();
			const float footer_height = footer_bar->get_combined_minimum_size().y;
			// The content takes the room it needs and the footer follows it. Rounding up keeps a
			// content that just fits from growing a scroll bar.
			const float content_height = Math::ceil(content->get_combined_minimum_size().y);
			const float scroll_height = MIN(MAX(0.0f, size.y - footer_height), content_height);
			// A scroll bar takes width from the content. The footer gives up the same width, so both
			// share one column.
			const float bar_width = content_height > scroll_height ? scroll->get_v_scroll_bar()->get_combined_minimum_size().x : 0.0f;
			fit_child_in_rect(scroll, Rect2(0, 0, size.x, scroll_height));
			fit_child_in_rect(footer_bar, Rect2(0, scroll_height, size.x - bar_width, footer_height));
		} break;
	}
}

void NewProjectPage::register_members() {
	ADD_SIGNAL(MethodInfo("closed"));
}

Size2 NewProjectPage::get_minimum_size() const {
	return _get_minimum_size();
}

ProjectForm *NewProjectPage::get_form() const {
	return form;
}

void NewProjectPage::open(const String &p_template_id) {
	form->set_mode(ProjectForm::MODE_NEW);
	form->prepare();
	if (!p_template_id.is_empty()) {
		form->choose_template(p_template_id);
	}
	show();
}

void NewProjectPage::close() {
	hide();
	emit_signal(SNAME("closed"));
}

NewProjectPage::NewProjectPage() {
	set_h_size_flags(SIZE_EXPAND_FILL);
	set_v_size_flags(SIZE_EXPAND_FILL);

	scroll = memnew(ScrollContainer);
	scroll->set_horizontal_scroll_mode(ScrollContainer::SCROLL_MODE_DISABLED);
	add_child(scroll);

	content = memnew(MarginContainer);
	content->set_h_size_flags(SIZE_EXPAND_FILL);
	content->add_theme_constant_override("margin_top", EDSCALE_RND(28));
	content->add_theme_constant_override("margin_bottom", 0);
	content->connect(SceneStringName(minimum_size_changed), callable_mp(this, &NewProjectPage::_content_resized));
	scroll->add_child(content);

	footer_bar = memnew(MarginContainer);
	footer_bar->add_theme_constant_override("margin_top", EDSCALE_RND(24));
	footer_bar->add_theme_constant_override("margin_bottom", EDSCALE_RND(28));
	add_child(footer_bar);

	VBoxContainer *column = memnew(VBoxContainer);
	column->add_theme_constant_override("separation", 0);
	content->add_child(column);

	// A picture in a button's clothes, so the wordmark matches the one on the start screen.
	wordmark = memnew(Button);
	wordmark->set_accessibility_name("UGN Engine");
	wordmark->set_theme_type_variation("LauncherWordmark");
	wordmark->set_h_size_flags(SIZE_SHRINK_BEGIN);
	wordmark->set_focus_mode(FOCUS_NONE);
	wordmark->set_mouse_filter(MOUSE_FILTER_IGNORE);
	column->add_child(wordmark);

	Control *gap = memnew(Control);
	gap->set_custom_minimum_size(Size2(0, 20) * EDSCALE);
	column->add_child(gap);

	PackedStringArray step_names;
	step_names.push_back(TTRC("Template"));
	step_names.push_back(TTRC("Details"));
	step_names.push_back(TTRC("Renderer"));
	step_names.push_back(TTRC("Create"));
	stepper = memnew(ProjectStepper(step_names));
	column->add_child(stepper);

	heading = memnew(Label);
	heading->set_theme_type_variation("ProjectStepHeading");
	column->add_child(heading);

	lead = memnew(Label);
	lead->set_theme_type_variation("ProjectStepLead");
	column->add_child(lead);

	form_card = memnew(PanelContainer);
	column->add_child(form_card);

	form = memnew(ProjectForm);
	form_card->add_child(form);

	HBoxContainer *footer = memnew(HBoxContainer);
	footer_bar->add_child(footer);

	left_button = memnew(Button);
	left_button->set_theme_type_variation("PageGhostButton");
	left_button->set_custom_minimum_size(Size2(0, BUTTON_HEIGHT) * EDSCALE);
	left_button->connect(SceneStringName(pressed), callable_mp(this, &NewProjectPage::_left_pressed));
	footer->add_child(left_button);

	Control *spacer = memnew(Control);
	spacer->set_h_size_flags(SIZE_EXPAND_FILL);
	footer->add_child(spacer);

	next_button = memnew(Button);
	next_button->set_theme_type_variation("LauncherAccentButton");
	next_button->set_custom_minimum_size(Size2(0, BUTTON_HEIGHT) * EDSCALE);
	next_button->set_icon_alignment(HORIZONTAL_ALIGNMENT_RIGHT);
	next_button->connect(SceneStringName(pressed), callable_mp(this, &NewProjectPage::_next_pressed));
	footer->add_child(next_button);

	form->connect("changed", callable_mp(this, &NewProjectPage::_update));
	form->connect("finished", callable_mp(this, &NewProjectPage::close));

	set_shortcut_input_enabled(true);
	hide();
}
