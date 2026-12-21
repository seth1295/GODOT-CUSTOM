#include "register_types.h"
#include "nt_store.h"
#include "core/object/class_db.h"
void initialize_native_terrain_module(ModuleInitializationLevel l){if(l==MODULE_INITIALIZATION_LEVEL_SCENE){GDREGISTER_CLASS(NTIslandStore);}}
void uninitialize_native_terrain_module(ModuleInitializationLevel l){}
