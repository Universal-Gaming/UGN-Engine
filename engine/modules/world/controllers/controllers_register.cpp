/**************************************************************************/
/*  controllers_register.cpp                                              */

#include "controllers_register.h"

#include "body_controller.h"
#include "camera_boom.h"
#include "camera_director.h"
#include "controller_switch.h"
#include "device_sampler.h"
#include "explore_city_controller.h"
#include "explore_city_layout.h"
#include "explore_city_map.h"
#include "first_person_controller.h"
#include "screen_sampler.h"
#include "third_person_controller.h"
#include "virtual_camera.h"

#include "core/object/class_registry.h"

void initialize_controllers_module(ModuleInitializationLevel p_level) {
	if (p_level != MODULE_INITIALIZATION_LEVEL_SCENE) {
		return;
	}
	ORBLIT_REGISTER_ABSTRACT_CLASS(BodyController3D);
	ORBLIT_REGISTER_CLASS(CameraBoom3D);
	ORBLIT_REGISTER_CLASS(CameraDirector3D);
	ORBLIT_REGISTER_CLASS(ControllerSwitch3D);
	ORBLIT_REGISTER_CLASS(FirstPersonController3D);
	ORBLIT_REGISTER_CLASS(DeviceSampler);
	ORBLIT_REGISTER_CLASS(ExploreCityLayout);
	ORBLIT_REGISTER_CLASS(ExploreCityController3D);
	ORBLIT_REGISTER_CLASS(ExploreCityMap);
	ORBLIT_REGISTER_CLASS(ScreenSampler);
	ORBLIT_REGISTER_CLASS(ThirdPersonController3D);
	ORBLIT_REGISTER_CLASS(VirtualCamera3D);
}

void uninitialize_controllers_module(ModuleInitializationLevel p_level) {
	if (p_level != MODULE_INITIALIZATION_LEVEL_SCENE) {
		return;
	}
}
