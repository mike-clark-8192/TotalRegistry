# Total Registry

Replacement for the Windows built-in *Regedit.exe* tool. Improvements over that tool include:

* Show real Registry (not just the standard one)
* Sort list view by any column
* Key icons for hives, inaccessible keys, and links
* Key details: last write time and number of keys/values
* Displays MUI and REG_EXPAND_SZ expanded values
* Full search (Find All / Ctrl+Shift+F)
* Enhanced hex editor for binary values
* Undo/redo
* Copy/paste of keys/values
* Optionally replace RegEdit
* Connect to remote Registry
* View open key handles

## Build instructions

Build the solution file with Visual Studio (VS 2026 / MSVC v145 toolset).

This repo pulls some native dependencies (WTL/WIL/Detours) via NuGet into `WTLHelper\packages\`. Before your first build, restore them:

`pwsh -File scripts\restore-native-deps.ps1`

![](https://github.com/zodiacon/RegExp/blob/master/regexp1.png)

![](https://github.com/zodiacon/RegExp/blob/master/regexp2.png)

![](https://github.com/zodiacon/RegExp/blob/master/regexp3.png)
