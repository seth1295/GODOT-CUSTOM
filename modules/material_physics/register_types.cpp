// MaterialPhysicsLab: original in-house implementation.
#include "register_types.h"
#include "material_physics_world.h"
#include "core/object/class_db.h"
void initialize_material_physics_module(ModuleInitializationLevel l){if(l==MODULE_INITIALIZATION_LEVEL_SCENE){GDREGISTER_CLASS(MaterialPhysicsWorld);}}
void uninitialize_material_physics_module(ModuleInitializationLevel){}
