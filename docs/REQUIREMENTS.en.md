# Formats and requirements

[Português (Brasil)](REQUIREMENTS.pt-BR.md)

## Windows

Use Windows x64 and the [Microsoft Visual C++ Redistributable x64](https://learn.microsoft.com/en-us/cpp/windows/latest-supported-vc-redist). The public package targets Windows 10/11. The viewport can use Direct3D 11 or software rendering when needed. Complexity grows with face, part and texture counts.

| Import format | Installation and licensing |
| --- | --- |
| FBX, OBJ/MTL, GLB/glTF, STL, DAE | The core imports these formats independently. Keep companion material and texture files available. |
| ZIP | Supports archives containing compatible models and assets. Extract the desired model yourself if several are included. |
| BLEND | Requires a compatible Blender 4 or later. Blender is GPL-licensed and runs without a subscription. For portable Blender, set MAGICOBEJCT_BLENDER to its executable. [Blender downloads](https://www.blender.org/download/) |
| SKP | Direct import needs the optional reader and matching Trimble SDK runtime, built and obtained under applicable terms. The public release omits those binaries. Use the [setup helper](GUIDE.en.md#open-skp-files-directly) with the official SDK or convert to DAE, FBX or OBJ in the originating software. [Trimble SDK](https://extensions.sketchup.com/developers/sketchup_c_api/sketchup/index.html) |
| RFA | Requires a usable Revit 2026 session with the locally built connector. Opens Revit 2026 families and older files that this version can upgrade. Use valid Autodesk access through a subscription, trial or eligible educational license. [Revit trial](https://www.autodesk.com/products/revit/free-trial) |
| GSM/LCF | Requires Graphisoft's compatible LP_XMLConverter.exe. MagicObject invokes the utility without launching Archicad or checking its entitlement. Use the converter under Graphisoft's terms. Arbitrary scripts, macros and protected objects may need the original environment and the owner’s password. [Archicad trial](https://www.graphisoft.com/en-us/trial/archicad/) |
| .magicob | Native editable projects. Linked projects use saved resource paths. |

Use DXF for 2D symbols and optional 3D faces, GLB or FBX for common mesh exchange, and PNG for available textures or reference images. GSM and LCF export uses the Graphisoft converter. Library loading and validation inside Archicad requires a compatible and usable Archicad session. AutoCAD itself is optional for DXF export.

[Ollama](https://ollama.com/download/windows) is optional. Install a compatible local model, use a vision model for image-enabled workflows and check the model's individual license and requirements. The app queries GitHub's API for software updates. Core geometry features work without Ollama.

Keep a working copy of your library. Check units, pens, fills, and details after import and export. Complex library objects, missing maps and DXF display depend on the originating and receiving tools. Review generated AI suggestions before applying them.

[Licensing details for SKP and RFA integrations](INTEGRATIONS.md#english)


