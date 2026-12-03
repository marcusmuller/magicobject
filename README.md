# MagicObject Desktop

**Optimize and prepare 3D models for architectural libraries and visualization. Free for Windows x64.** Version **v0.1.8.2-beta**.

English · [Português (Brasil)](README.pt-BR.md) · [Downloads](https://github.com/marcusmuller/magicobject/releases) · [Support the project](SUPPORT.md#english)

Open a model, compare its original and optimized meshes, and refine materials, measurements, and 2D symbols before you export. Use **GSM/LCF** for **Archicad** libraries, **GLB** for **Twinmotion** and other GLB-compatible apps, or **FBX** for the **Enscape** Custom Asset Editor, Twinmotion, Blender, and other tools that support FBX. [Enscape supported formats](https://documentation.chaos.com/space/ENSCAPE/840597529/Custom%2BAsset%2BLibrary)

![MagicObject editor showing the Twinmotion tab](docs/media/en/twinmotion.png)

Configure PBR channels by material and export GLB with embedded textures or separate maps. [Twinmotion](docs/GUIDE.en.md#twinmotion-and-glb)

> **Experimental Twinmotion tab.** Some models or maps may fail to import as expected. Results can vary with the Twinmotion version. Use **GLB + maps** to export separate PNGs when needed.

## Features

- Compare meshes side by side and inspect them in Clay, wireframe or X-ray views.
- Adjust dimensions, units, origin, pivot and placement. Work with whole objects, parts, groups or a box selection.
- Find missing textures, check UVs and export texture images used in the scene.
- Build and edit top, front, side and parallel 2D drawings. Export them to DXF with optional colored 3D faces.
- Ask a local Ollama model to suggest 2D improvements, names and texture mapping changes. Review suggestions before applying them.
- Process files in batches, save editable .magicob projects, and make GSM/LCF packages with authorship and product imagery.

## Try the example

1. Download the installer or portable ZIP from [Releases](https://github.com/marcusmuller/magicobject/releases). Extract the entire portable archive.
2. Open [banco.obj](examples/banco/banco.obj) and keep its MTL and two maps in the same directory. The project’s original example is available under CC0.
3. Compare the two viewports, inspect dimensions under **Transform** and check UVs under **Mapping**.
4. Use **Edit drawing** and **Save DXF**. Use **Save project** if you want to edit the model again later.

![Automatic viewport orbit around the example model](docs/media/en/auto-orbit.gif)

[Gallery and walkthroughs](docs/GUIDE.en.md) · [Full illustrated manual](docs/manual/README.md#english) · [Formats and requirements](docs/REQUIREMENTS.en.md) · [Building from source](docs/BUILD.md)

## Updates

At startup, MagicObject checks public GitHub releases. When it finds a newer version with a compatible installer, **Update available** appears in the footer. Open it to read the release notes and choose **Update**, **Skip this version**, or **Remind me later**.

When you download a newer installer manually, it detects the installation registered in Windows and offers **Update** or **Cancel**. Run the installer for the same version to repair or remove the installation.

## Requirements

MagicObject runs on Windows x64 and imports FBX, GLB/glTF, OBJ, STL, and DAE without a separate 3D editor. GSM/LCF export uses Graphisoft's local converter. BLEND import uses Blender. RFA import requires a working Revit 2026 session with the bridge. See the [format and requirements table](docs/REQUIREMENTS.en.md) for details.

## SketchUp (experimental SKP import)

The script path below applies to v0.1.8.2-beta and later. In earlier releases, open an SKP file in MagicObject to start the setup.

After installing MagicObject, open `Tools\SKP\Configure-SKP.cmd` or accept the prompt when opening an SKP with missing components. Setup requires the official Trimble ZIP and internet access and builds the reader locally. Allow about 2 GB or more if the C++ tools are missing. To skip this setup, export as DAE from SketchUp. [Setup guide](docs/GUIDE.en.md#open-skp-files-directly)

## Support MagicObject

MagicObject is free and open source. Donations help cover maintenance time, compatibility testing with different architectural tools, and better documentation. If it saves you time and you have room in your budget, please consider contributing an amount that feels right to you. Sharing a reproducible example, translating a screen, or submitting a fix also helps.

[Donation options](SUPPORT.md#english) · [Contributing](CONTRIBUTING.md#english) · [Report an issue](https://github.com/marcusmuller/magicobject/issues/new/choose)

The app is available in Brazilian Portuguese, English and Spanish. The project’s own code is licensed under [GPL-3.0-only](LICENSE). See the [notices](NOTICE.md) for dependencies, examples and branding.
