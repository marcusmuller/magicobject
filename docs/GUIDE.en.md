# Gallery and quick start

## Twinmotion and GLB

1. Open the example OBJ and select **Twinmotion**. Compare the original and optimized meshes and choose which to export.
2. Open **Materials**. Pick a surface with the eyedropper or select a material from the list. Adjust base color, normal, roughness, and metallic while inspecting the sphere preview.
3. Choose **GLB** for one file with embedded textures or **GLB + maps** to also save the separate images. **Double-sided** is a material property and preserves the triangle count.
4. Click **Export**, select GLB, and import the result into Twinmotion. Check the channels there and use the separate images if you need to assign them manually.

The Twinmotion tab is experimental. In affected versions, roughness and metallic maps can be skipped on GLB import. The TM-22337 fix is listed for Twinmotion 2026.2 Preview. [Epic Games](https://dev.epicgames.com/documentation/twinmotion/twinmotion-2026-2-preview-release-notes)

![Twinmotion tab with mesh and PBR materials](media/en/twinmotion.png)

The gear menu groups environment, edge smoothing, orbit direction, renderer, and quality. The background follows the theme by default. Click the gizmo to orient the view or drag it to orbit. On the **Mapping** tab, hover over a material to see where it is used.

![UV mapping in the current English interface](media/en/mapping-current.png)


[Português (Brasil)](GUIDE.pt-BR.md)

## Open and inspect

![Light-mode MagicObject start screen](media/en/start.webp)

Open [banco.obj](../examples/banco/banco.obj) and keep the MTL and PNGs beside it. In Perspective, enable auto-orbit to inspect both meshes. Use the Quality menu to compare the original materials with a Clay preset.

![Auto-orbit in the model comparison view](media/en/auto-orbit.gif)

![Orbit with a Clay material](media/en/clay-orbit.gif)

## Transform and align

Use **Transform** to set uniform scale or final dimensions and move or rotate selected parts. Use **Alignment** to verify the exported pivot and insertion origin.

![Dark-mode Transform tab](media/en/transform.webp)

## UV maps

Select a material in **Mapping** and enable a UV Checker to inspect its scale and orientation. If maps are missing, use the texture search and point to the original asset folder. Use the arrow button to export loaded texture images.

![UV mapping tab](media/en/mapping.webp)

## Draw and export

Open **Edit drawing** in a symbol view. Use selection, polylines, and hatches to finish it. Save the project before trying major changes. If you use Ollama for suggestions, compare the proposal against the 3D view.

![2D symbol editor with a front view](media/en/drawing-editor.webp)

Export to DXF for CAD review. For Archicad libraries, complete the metadata and product photo, select GSM or LCF and load it in Library Manager. See [requirements](REQUIREMENTS.en.md). Use batch import for multiple files or group export when the scene already contains several groups. Verify units and textures before processing the whole batch.



## Open SKP files directly

The script path below applies to v0.1.8.2-beta and later. In earlier releases, open an SKP file in MagicObject to start the setup.

The installer sets up the reader. You supply the official Trimble ZIP under the SDK terms. Installing SketchUp alone does not configure direct import.

1. Download the **Windows x64 ZIP** from the [SketchUp Desktop SDK page](https://extensions.sketchup.com/sketchup-sdk). Sign in and accept the SDK terms if prompted. Keep the ZIP as downloaded.
2. Install MagicObject. If you select **Set up SKP import after installation**, the next screen offers **Open Trimble website**, **Select ZIP…** and **Skip SKP**. The script only runs after the app has been installed and the ZIP has been selected. If you skip, Setup reports the reader status.
3. This reader is experimental. Allow internet access and roughly 30 seconds to two minutes for the local build. The script reuses the x64 C++ compiler and Windows SDK if available. Otherwise, it requests just those components from the official Microsoft installer. Allow about 2 GB or more and extra time for the download and installation. Approve the installation if Windows prompts you. If a restart is required, restart and run the helper again.
4. When the helper displays **SKP is ready**, open MagicObject, click **Open model** and select the SKP file.

For an existing or portable installation, double-click **Tools\SKP\Configure-SKP.cmd** in the program folder. You can also try to open the SKP in the app and accept the experimental setup prompt. Open the file again after setup finishes. From Command Prompt in that folder, you can also pass the ZIP directly:

~~~cmd
"Tools\SKP\Configure-SKP.cmd" -SdkZip "C:\Downloads\SketchUp-SDK-Windows.zip"
~~~

[Integration terms](INTEGRATIONS.md#english) · [Microsoft C++ Build Tools](https://learn.microsoft.com/en-us/visualstudio/install/use-command-line-parameters-to-install-visual-studio)

## Bring in a SketchUp model as DAE

In SketchUp, open the model and use **File → Export → 3D Model**. Select **COLLADA File (.dae)** when available. Open the DAE in MagicObject and keep the exported texture folder beside it. [Official COLLADA export steps](https://help.sketchup.com/en/sketchup/importing-and-exporting-collada-files)

