using Godot;
public partial class LiveBindingProbe : Node {
 public bool CheckLease(MaterialPhysicsWorld world, Vector3I voxel) {
   var state=world.GetCellState(voxel);if(state.Count==0)return false;
   var d=world.GetDiagnostics();
   bool ok=d["conserved"].AsBool() && d["leased_cells"].AsInt64()>0 && world.SetMoisture(voxel,state["saturation"].AsDouble(),state["pore_pressure_pa"].AsDouble());
   GD.Print("MPL_TYPED_REAL_LEASE=",ok," id=",state["material_id"]," mass_mg=",state["mass_mg"]);return ok;
 }
}