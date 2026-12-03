using Autodesk.Revit.DB;
using Autodesk.Revit.DB.Visual;
using Autodesk.Revit.UI;
using System;
using System.Collections.Generic;
using System.IO;
using System.Text;

namespace MagicObejct.RevitBridge;

public sealed class Bridge : IExternalApplication, IExternalEventHandler
{
    private readonly string queue = Path.Combine(
        Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData),
        "MagicObejct", "Revit2026", Environment.ProcessId.ToString());
    private ExternalEvent? requestEvent;
    private FileSystemWatcher? watcher;

    public Result OnStartup(UIControlledApplication application)
    {
        try
        {
            Directory.CreateDirectory(queue);
            requestEvent = ExternalEvent.Create(this);
            watcher = new FileSystemWatcher(queue, "*.request") { NotifyFilter = NotifyFilters.FileName };
            watcher.Created += SignalRequest;
            watcher.Renamed += SignalRequest;
            watcher.EnableRaisingEvents = true;
            File.WriteAllText(Path.Combine(queue, "ready"), "");
            return Result.Succeeded;
        }
        catch
        {
            OnShutdown(application);
            return Result.Failed;
        }
    }

    public Result OnShutdown(UIControlledApplication application)
    {
        watcher?.Dispose();
        requestEvent?.Dispose();
        try { File.Delete(Path.Combine(queue, "ready")); }
        catch (IOException) { }
        return Result.Succeeded;
    }

    private void SignalRequest(object sender, FileSystemEventArgs args) => requestEvent?.Raise();
    public string GetName() => "MagicObejct Desktop";

    public void Execute(UIApplication application)
    {
        foreach (var request in Directory.EnumerateFiles(queue, "*.request"))
        {
            var key = Path.GetFileNameWithoutExtension(request);
            if (!Guid.TryParseExact(key, "B", out _)) continue;
            var job = Path.Combine(queue, key);
            if (!Directory.Exists(job)) continue;
            string failure = "";
            try
            {
                var file = File.ReadAllText(request, Encoding.UTF8);
                File.Delete(request);
                if (!Path.IsPathFullyQualified(file) || !File.Exists(file) ||
                    !Path.GetExtension(file).Equals(".rfa", StringComparison.OrdinalIgnoreCase))
                    throw new InvalidDataException("Selecione um arquivo de família .rfa válido.");
                Export(application, file, job);
            }
            catch (Exception error)
            {
                failure = error.Message.Replace('\r', ' ').Replace('\n', ' ');
            }
            try
            {
                var status = Path.Combine(job, "status");
                File.WriteAllText(status, failure, new UTF8Encoding(false));
                File.Move(status, Path.Combine(job, "finished"));
            }
            catch (IOException) { } // The Desktop may have stopped waiting.
        }
    }

    private static void Export(UIApplication application, string source, string destination)
    {
        using var document = application.Application.OpenDocumentFile(source);
        try
        {
            if (!document.IsFamilyDocument) throw new InvalidDataException("O arquivo não é uma família Revit.");
            using var output = new StreamWriter(Path.Combine(destination, "model.obj"), false, new UTF8Encoding(false));
            using var materials = new StreamWriter(Path.Combine(destination, "materials.mtl"), false, new UTF8Encoding(false));
            output.WriteLine("mtllib materials.mtl");
            var texturedMaterials = new Dictionary<long, bool>();
            using var options = new Options { DetailLevel = ViewDetailLevel.Fine, IncludeNonVisibleObjects = false };
            long vertex = 1;
            long texCoord = 1;
            foreach (var element in new FilteredElementCollector(document).WhereElementIsNotElementType())
            {
                if (element.Category?.CategoryType != CategoryType.Model ||
                    element is View or ReferencePlane or SketchPlane or ModelCurve)
                    continue;
                var geometry = element.get_Geometry(options);
                if (geometry == null) continue;
                output.WriteLine(FormattableString.Invariant($"o Elemento_{element.Id.Value}"));
                Process(geometry, Transform.Identity);
            }
            if (vertex == 1) throw new InvalidDataException("A família não contém faces 3D visíveis.");

            void Process(GeometryElement geometry, Transform transform)
            {
                foreach (var item in geometry)
                {
                    switch (item)
                    {
                        case GeometryInstance instance:
                            var symbol = instance.GetSymbolGeometry();
                            if (symbol != null) Process(symbol, transform.Multiply(instance.Transform));
                            break;
                        case Solid solid:
                            foreach (Face face in solid.Faces)
                                WriteMesh(face.Triangulate(), face.MaterialElementId, transform);
                            break;
                        case Mesh mesh:
                            WriteMesh(mesh, mesh.MaterialElementId, transform);
                            break;
                    }
                }
            }

            void WriteMesh(Mesh mesh, ElementId materialId, Transform transform)
            {
                if (mesh.NumTriangles == 0) return;
                var id = materialId.Value;
                if (!texturedMaterials.TryGetValue(id, out var textured))
                {
                    var material = materialId == ElementId.InvalidElementId ? null : document.GetElement(materialId) as Material;
                    var color = material?.Color;
                    materials.WriteLine(FormattableString.Invariant($"newmtl Revit_{id}"));
                    if (color is { IsValid: true })
                        materials.WriteLine(FormattableString.Invariant($"Kd {color.Red / 255.0:R} {color.Green / 255.0:R} {color.Blue / 255.0:R}"));
                    else
                        materials.WriteLine("Kd 0.7 0.7 0.7");
                    materials.WriteLine(FormattableString.Invariant($"d {1 - (material?.Transparency ?? 0) / 100.0:R}"));
                    var bitmap = FindBitmap(document, material);
                    textured = bitmap != null;
                    if (bitmap != null)
                    {
                        var name = Path.GetFileName(bitmap);
                        var path = FindBitmapFile(source, bitmap);
                        if (path != null)
                        {
                            var staged = FormattableString.Invariant($"revit-{id}{Path.GetExtension(path)}");
                            try
                            {
                                File.Copy(path, Path.Combine(destination, staged));
                                name = staged;
                            }
                            catch (IOException) { }
                            catch (UnauthorizedAccessException) { }
                        }
                        materials.WriteLine("map_Kd " + name.Replace('\r', ' ').Replace('\n', ' '));
                    }
                    texturedMaterials.Add(id, textured);
                }
                output.WriteLine(FormattableString.Invariant($"usemtl Revit_{id}"));
                var reflected = transform.Determinant < 0;
                for (var index = 0; index < mesh.NumTriangles; ++index)
                {
                    var triangle = mesh.get_Triangle(index);
                    const double meters = 0.3048;
                    var a = transform.OfPoint(triangle.get_Vertex(0));
                    var b = transform.OfPoint(triangle.get_Vertex(1));
                    var c = transform.OfPoint(triangle.get_Vertex(2));
                    WriteVertex(a);
                    WriteVertex(b);
                    WriteVertex(c);
                    var second = reflected ? 2 : 1;
                    var third = reflected ? 1 : 2;
                    if (textured)
                    {
                        var normal = (b - a).CrossProduct(c - a);
                        var x = Math.Abs(normal.X);
                        var y = Math.Abs(normal.Y);
                        var z = Math.Abs(normal.Z);
                        var axis = z >= x && z >= y ? 2 : x >= y ? 0 : 1;
                        WriteUv(a, axis);
                        WriteUv(b, axis);
                        WriteUv(c, axis);
                        output.WriteLine(FormattableString.Invariant(
                            $"f {vertex}/{texCoord} {vertex + second}/{texCoord + second} {vertex + third}/{texCoord + third}"));
                        texCoord += 3;
                    }
                    else
                        output.WriteLine(FormattableString.Invariant($"f {vertex} {vertex + second} {vertex + third}"));
                    vertex += 3;

                    void WriteVertex(XYZ point) =>
                        output.WriteLine(FormattableString.Invariant($"v {point.X * meters:R} {point.Z * meters:R} {-point.Y * meters:R}"));
                    void WriteUv(XYZ point, int axis)
                    {
                        var u = axis == 0 ? point.Y : point.X;
                        var v = axis == 2 ? point.Y : point.Z;
                        output.WriteLine(FormattableString.Invariant($"vt {u * meters:R} {v * meters:R}"));
                    }
                }
            }
        }
        finally { document.Close(false); }
    }

    private static string? FindBitmap(Document document, Material? material)
    {
        if (material == null || material.AppearanceAssetId == ElementId.InvalidElementId ||
            document.GetElement(material.AppearanceAssetId) is not AppearanceAssetElement appearance)
            return null;
        using var asset = appearance.GetRenderingAsset();
        var color = asset.FindByName(Generic.GenericDiffuse);
        if (color?.NumberOfConnectedProperties != 1 ||
            color.GetSingleConnectedAsset()?.FindByName(UnifiedBitmap.UnifiedbitmapBitmap) is not AssetPropertyString bitmap)
            return null;
        foreach (var option in bitmap.Value.Split('|', StringSplitOptions.RemoveEmptyEntries | StringSplitOptions.TrimEntries))
        {
            var extension = Path.GetExtension(option).ToLowerInvariant();
            if (extension is ".png" or ".jpg" or ".jpeg" or ".bmp" or ".tif" or ".tiff" or ".gif")
                return option;
        }
        return null;
    }

    private static string? FindBitmapFile(string family, string bitmap)
    {
        if (Path.IsPathFullyQualified(bitmap) && File.Exists(bitmap)) return bitmap;
        var folder = Path.GetDirectoryName(family)!;
        var name = Path.GetFileName(bitmap);
        var nearby = Path.Combine(folder, name);
        if (File.Exists(nearby)) return nearby;
        if (!Path.IsPathRooted(bitmap))
        {
            nearby = Path.Combine(folder, bitmap);
            if (File.Exists(nearby)) return nearby;
            var installed = Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.CommonProgramFilesX86),
                "Autodesk Shared", "Materials", "Textures", bitmap);
            if (File.Exists(installed)) return installed;
        }
        return null;
    }
}
