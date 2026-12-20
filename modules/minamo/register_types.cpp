#include "register_types.h"
#include "core/object/class_db.h"
#include "minamo_ocean.h"
#include "minamo_optics.h"
void initialize_minamo_module(ModuleInitializationLevel p_level) {
  if (p_level == MODULE_INITIALIZATION_LEVEL_SCENE) {
    GDREGISTER_CLASS(MinamoOcean);
    GDREGISTER_CLASS(MinamoOptics);
  }
}
void uninitialize_minamo_module(ModuleInitializationLevel p_level) {}
