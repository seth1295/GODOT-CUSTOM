#include "register_types.h"
#include "atmosphere_weather.h"
#include "core/object/class_db.h"

void initialize_native_atmosphere_module(ModuleInitializationLevel p_level) {
    if (p_level == MODULE_INITIALIZATION_LEVEL_SCENE) {
        GDREGISTER_CLASS(AtmosphereWeather);
        GDREGISTER_CLASS(AtmosphereClock);
    }
}

void uninitialize_native_atmosphere_module(ModuleInitializationLevel p_level) {}
