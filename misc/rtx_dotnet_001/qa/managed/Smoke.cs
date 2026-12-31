using Godot;
using System;
using System.Linq;

// Typed binding and live scene smoke. This does not replace module-specific QA.
public partial class Smoke : Node3D
{
    private double elapsed;
    private bool passed;
    private MeshInstance3D? subject;
    private string? capture;
    public override void _Ready()
    {
        var names = new[] { "MinamoOcean", "MinamoOptics", "BotanicalSimulator",
            "BotanicalWorld3D", "NTIslandStore", "VoxelLodTerrain", "VoxelStreamSQLite",
            "AtmosphereClock", "AtmosphereWeather", "MaterialPhysicsWorld" };
        var absent = names.Where(name => !ClassDB.ClassExists(name)).ToArray();
        var managedNames = typeof(Node).Assembly.GetTypes().Select(t => t.Name).ToHashSet(StringComparer.OrdinalIgnoreCase);
        var missingBindings = names.Where(name => !managedNames.Contains(name)).ToArray();
        GD.Print("RTXQA_MANAGED_BINDINGS_MISSING=", string.Join(",", missingBindings));
        foreach (var arg in OS.GetCmdlineUserArgs())
            if (arg.StartsWith("--capture=")) capture = arg.Substring(10);
        using var world = new MaterialPhysicsWorld();
        var d = world.GetDiagnostics();
        passed = absent.Length == 0 && missingBindings.Length == 0 && d["conserved"].AsBool() && d["leased_cells"].AsInt64() == 0;
        GD.Print("RTXQA_MANAGED_CLASSES_MISSING=", string.Join(",", absent));
        GD.Print("RTXQA_TYPED_MATERIAL_PHYSICS=", passed);
        var camera = new Camera3D { Position = new Vector3(0, 1.5f, 4) };
        AddChild(camera);
        camera.LookAt(Vector3.Zero);
        camera.Current = true;
        var light = new DirectionalLight3D { RotationDegrees = new Vector3(-40, -30, 0), LightEnergy = 1.8f };
        AddChild(light);
        subject = new MeshInstance3D { Mesh = new BoxMesh() };
        subject.MaterialOverride = new StandardMaterial3D { AlbedoColor = new Color(0.16f, 0.75f, 0.38f), Metallic = 0.15f };
        AddChild(subject);
        var label = new Label { Text = passed ? "Assignment 001 | C# + native registration PASS" : "Assignment 001 | FAIL", Position = new Vector2(20, 20) };
        AddChild(label);
    }
    public override void _Process(double delta)
    {
        elapsed += delta;
        if (subject != null) subject.RotateY((float)delta);
        if (elapsed >= 6)
        {
            if (capture != null)
            {
                var image = GetViewport().GetTexture().GetImage();
                var saved = image != null && !image.IsEmpty() && image.SavePng(capture) == Error.Ok;
                passed &= saved;
                GD.Print("RTXQA_MANAGED_CAPTURE=", saved);
            }
            GD.Print("RTXQA_MANAGED_COMPLETE=", passed);
            GetTree().Quit(passed ? 0 : 2);
        }
    }
}
