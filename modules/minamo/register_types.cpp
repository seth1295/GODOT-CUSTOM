#include "register_types.h"
#include "core/object/class_db.h"
#include "minamo_ocean.h"
void initialize_minamo_module(ModuleInitializationLevel p_level) {
  if (p_level == MODULE_INITIALIZATION_LEVEL_SCENE)
    GDREGISTER_CLASS(MinamoOcean);
}
void uninitialize_minamo_module(ModuleInitializationLevel p_level) {}
