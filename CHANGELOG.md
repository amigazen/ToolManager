# Changelog

All notable changes to ToolManager and screennotify.library are documented in this file.

The format is based on [Keep a Changelog](https://keepachangelog.com/en/1.1.0/).  
ToolManager history is taken from the original documentation (Stefan Becker, 1990–1993); ScreenNotify and 2.1b from source and patch notes.

---

## [2.2] - 2026-12-16

### Added

- **workbench.library** Now uses the Workbench API to launch Tools if running v45 or later (from AmigaOS 3.2), instead of the WBStart-Handler (which is then no longer needed)
- **Multiple AppMenus** When using workbench.library v44+, ToolManager can now create multiple Tools AppMenus on the Workbench menu strip
- **ReAction preferences editor** New ReAction (ClassAct-style) version of the ToolManager preferences program, functionally complete with the original GadTools editor:
  - Editors for Exec, Image, Sound, Menu, Icon, Dock and Access objects, with the same gadget logic and keyboard shortcuts as the GadTools version
  - List requester for choosing objects, move window for positioning docks and icons
  - Double-click on a list entry opens its editor; the list selection is restored after editing
  - Save, Use and Test, with the same prefs file handling as the GadTools version
- **Official prefs paths** Preferences are now read from and written to `ENV:ToolManager/toolmanager.prefs` and `ENVARC:ToolManager/toolmanager.prefs`; the old flat `ENV:ToolManager.prefs` paths are still read as a fallback, and Save, Use and Test also mirror to the legacy file so older tools keep working
- **Dock Appear/Disappear** Docks can be hidden and shown again through the Commodities Exchange Show/Hide commands; and the busy pointer is shown while the docks are inactive
- **Datatypes images** Image objects can load any picture format with a datatype installed (PNG, JPEG, GIF, etc.); the picture is copied into the ILBM image data in memory (`dtimage.c`)
- **Datatypes sounds** Sound objects can load any sound format with a datatype installed (WAV, AIFF, MP3, etc.); the sample is converted to the 8SVX-style sound data (`dtsound.c`)
- **Remapped icons** With icon.library v44+, icons are loaded via `GetIconTagList` and remapped to the dock screen (`LayoutIconA`, `DrawIconStateA`), so palette-mapped (NewIcons/OS 3.5+) icons display correctly
- **TMOP_Screen tag** New `TMOP_Screen` tag (`TAG_USER+259`) for image objects so callers can pass the screen used for icon remapping; `AddLinkTMObject()` takes an optional fifth argument (`struct TagItem *`) for the tags used when it creates the image object
- **TM2Ascii** New tool that converts ToolManager preferences files to text and back, including multiple AppMenus
- **requester.class** The ToolManager starter (quit confirmation) and the ReAction preferences editor (About and file write error) use `requester.class` V47+ when it is installed, falling back to `EasyRequest()` otherwise
- **toolmanager.library autodoc** New `SDK/Autodocs/toolmanager.doc` documenting all public library functions and the `TMOP_*` tags

### Changed

- **Dock flag labels** Dock flags now have clearer names: Activated is "Open at Startup", Centered is "Mouse Relative", Frontmost is "Frontmost Screen", Backdrop is "Backdrop mode", Sticky is "Keep Position", Menu is "Add Menu", Pop Up is "Close on Click", Text is "Text only", Pattern is "Backfill Pattern" and Vertical is "Vertical Dragbar"; all locale catalogs are translated
- **Dock window layout** The dock editor in both prefs programs uses a two-column, font-sensitive checkbox layout (new `LabelWidth()` measures labels the way gtlayout does), so the window fits small screens
- **Dialog text** "OK" button is now "Ok"; the quit confirmation is shortened to a single question wrapped onto two lines, with Ok|Cancel buttons, in all locales
- **About text** The preferences About requester describes version 2.2
- **Prefs buffers** Reduced default buffer sizes in the prefs parser
- **Version metadata** Version strings in all components set to 2.2
- **ScreenNotify** `screennotify.library` is not supported by ToolManager 2.2 and its use is not recommended, because it can cause deadlocks; the documentation now says so

### Fixed

- **Dock crash** Fixed Docks crashing with an 8100 000F guru when opening icon images for display
- **Prefs parsing** Fixed `lists.h` so Exec lists are parsed correctly, and fixed memory safety of parsing prefs file content including strings
- **Saving prefs** Fixed saving of `ToolManager.prefs`
- **Test/Save/Use** Fixed memory list corruption and notify races when writing the ENV prefs (Test, Save and Use)
- **Empty prefs files** Fixed an empty or truncated official prefs file blocking the fallback to the legacy prefs file
- **Prefs notify** Reloads triggered by prefs notification are coalesced, and StartNotify stays armed across reloads
- **Handler teardown** Timer, AppMsg and broker ports are drained safely when the handler shuts down
- **QuitToolManager** Fixed `QuitToolManager()` not waking the handler when the library open count was already zero
- **ReAction event decoding** Fixed result decoding so gadgets and keys in the ReAction edit windows work reliably
- **ReAction windows and ports** Fixed `EnableWindow` clobbering the window.class IDCMP flags, `CloseWindowSafely` draining the ReAction main port, `GT_GetIMsg(NULL)` after a sub-window closed, and the move window stealing the sub-window port
- **List requester** Fixed the ReAction list requester result handling, and guarded against opening it twice
- **ReAction startup** Fixed missing icon.library open, utility.library version, and path resolution in the ReAction prefs program
- **Image editor** Fixed a leaked file string in the ReAction image editor
- **Move window** The GadTools move window uses a private message port with deferred open/close, avoiding crashes and lockups
- **Version strings** Fixed version strings in screennotify, prefs and wbstartup components, and library base mismatches

---

## [2.1b] – 1996-03-13

ToolManager 2.1b patch (from stefanb_src / Old_Projects/ToolManager). ScreenNotify support; SAS/C and NDK build retained.

### Added

- **ScreenNotify support:** Docks that specify a public screen name and are "Activated" automatically open when that screen opens and close when it closes. Allows changing Workbench screen mode without manually closing docks.
- **screennotify.library** built from `Source/screennotify`; optional at runtime (ToolManager runs without auto open/close if the library is absent).

### Changed

- Version metadata set to 2.1b (TMVERSION, TMREVISION, LibId, etc.).

### Known caveats

- ScreenNotify can cause deadlocks in some situations (e.g. other programs closing a public screen). Remove `screennotify.library` to disable.
- With MUI 2.3 or older, do not open docks automatically on MUI public screens or a deadlock may occur.

---

## [2.1] – 1993-05-16

### Added

- New Exec object types: Dock, Hot Key, Network.
- New Dock object flags: Backdrop, Sticky.
- New object type: Access.
- Network support.
- Editor main window is now an AppWindow.
- Gadget keyboard shortcuts in the preferences editor.
- New tooltypes for the preferences editor.

### Fixed

- Several bug fixes.

### Documentation

- Enhanced documentation.

---

## [2.0] – 1992-09-26 (Fish Disk #752)

Complete new concept (object oriented) and almost complete rewrite.

### Added

- ToolManager split into two parts: main handler in a shared library, configuration by a Preferences program.
- Configuration file format changed to IFF; config resides in ENV:.
- Multiple docks and multi-column docks; new window design.
- Dock automatically detects largest image size.
- Sound support.
- Direct ARexx support for Exec objects.
- Locale support.
- Path from Workbench used for CLI tools.
- Separate handler task for starting WB processes.

### Changed

- ToolManager can be used without the Workbench; if Workbench is not running, no App* features are used.

---

## [1.5] – 1991-10-10 (Fish Disk #551)

### Added

- Status Window: New/Open/Append/Save As menu items for config file.
- Edit Window: File requesters for file string gadgets.
- Dock Window (à la NeXT).
- DeleteTool.
- List of all active HotKeys can be shown.
- Icon positioning in the edit window; name of program icon can be set.
- CLI tools: output file and path list; UserShell; max command line 4096 bytes.
- AppIcons without a name supported.
- Workbench screen moved to front when popping up Status window or before starting a tool via HotKey.
- TM waits up to 20 seconds for workbench.library.
- DELAY switch: wait &lt;num&gt; seconds before adding any App* stuff.
- Tools can be moved around in the list.

### Changed

- Renamed some tooltypes/parameters; some visual cues; internal changes.

---

## [1.4] – 1991-07-09 (Fish Disk #527)

### Added

- Keyboard shortcuts for tools.
- AppIcons for tools.
- Menu item can be switched off.
- Safety check before program shutdown.
- Menu item "Open TM Window" only if program icon is disabled.
- WB startup method changed; supports project icons.

### Changed

- Configuration file format completely changed (hopefully the last time).
- CLI command line parsing now done by ReadArgs().
- Status & edit window updated to new features.
- Several internal changes.

---

## [1.3] – 1991-03-13 (Fish Disk #476)

### Added

- Different configuration files supported.
- Tool definitions changeable at runtime.
- CLI & Workbench startup method.
- Selected icons passed as parameters to tools.
- Startup icon used as program icon when started from Workbench.
- Icon position in config file; program icon can be disabled.
- New menu entry "Show TM Window".
- New started ToolManager passes startup parameters to the already running ToolManager process.

### Changed

- Configuration file format slightly changed.

---

## [1.2] – 1991-01-12 (Fish Disk #442)

### Added

- Status window gadget "Save Configuration": saves actual tool list in config file.
- Status window remembers its last position.

### Changed

- Status window: no-GZZ & simple refresh type (to save memory).
- Name of icon hard-wired to "ToolManager".

### Fixed

- Small bugs in ListView gadget handling.

---

## [1.1] – 1991-01-01

### Added

- Icons can be dropped on the status window.
- Status window contains a list of all tool names.
- Tools can be removed from the list.

---

## [1.0] – 1990-11-04

### Added

- Initial release.

---

## screennotify.library

### [1.0] – 1995-03-26

- Initial release (Stefan Becker).  
- Library notifies clients of screen close, public/private screen status, and Workbench open/close.  
- Used by ToolManager 2.1b for automatic dock open/close when public screens open/close.


