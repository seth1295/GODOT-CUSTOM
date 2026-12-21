using Godot;
public partial class BindingProbe : Node {
 public override void _Ready() { var world = new MaterialPhysicsWorld(); var result=world.GetDiagnostics(); bool ok=result["conserved"].AsBool() && result["leased_cells"].AsInt64()==0; GD.Print("MPL_TYPED_CSHARP=", ok); GetTree().Quit(ok?0:2); }
}
