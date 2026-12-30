# Liquid Glass Shell

A demo desktop shell for Windows 10 and 11: a refracting dock, menu bar, search, Control Center, widgets and a tabbed file browser, all drawn by one Direct3D 11 glass shader. It is separate from THE WHOLE CD and shares no code with it.

![Light](docs/light.jpg)
![Dark, Prism look, over moving content](docs/dark.jpg)

## Try it

- **In a browser:** open `web/index.html`. Move the mouse to drag the lens, click to change look, press `1`–`5` for a look or `/` to search. *Your own* loads a video or picture from your computer (it stays there).
- **On Windows, in a window:** `LiquidGlassShell.exe --demo`. Nothing on your desktop changes.
- **On Windows, for real:** `LiquidGlassShell.exe`. The taskbar hides and the shell takes over.

| | |
|---|---|
| Search | `Ctrl+Space` (`Ctrl+Alt+Space` if another app has it) |
| Quit and bring the taskbar back | `Ctrl+Alt+Q`, or the drop menu > Quit |
| Taskbar missing for any reason | `LiquidGlassShell.exe --restore` |
| Files | `Ctrl+T` / `Ctrl+W` / `Ctrl+Tab` for tabs, `Alt+arrows` to move, type to filter |
| Dock | Click to open, switch or minimise; right-click to pin, unpin or close |

Settings are in the dock's gear: five looks, light / dark / match Windows, and sliders for refraction, edge depth, blur, colour fringe, tint, saturation, highlights, shadow, corner radius, dock size and magnify. They are saved in `%APPDATA%\LiquidGlassShell\settings.ini`.

## Build

- **Windows:** `build.bat` from an *x64 Native Tools Command Prompt* (Visual Studio 2019+, Windows 10 SDK).
- **Linux, macOS, WSL:** `./build.sh` with MinGW-w64.

The result is one `.exe` with no installer and no dependencies beyond Windows. It is unsigned, so SmartScreen will ask before the first run.

## How the glass works

1. **What is behind it.** DXGI Desktop Duplication supplies the live screen as a texture: wallpaper, any window, playing video. The shell's own windows are marked `WDA_EXCLUDEFROMCAPTURE`, so the glass sees past itself.
2. **Bending.** Each panel is a rounded slab with a curved rim. `shaders/glass.hlsl` gets the surface normal from the rim's profile, refracts a ray through it with Snell's law and samples the screen where the ray lands. Red, green and blue bend by slightly different amounts.
3. **Then the rest.** Optional blur, saturation, a tint that strengthens only where text would become hard to read, rim lighting that follows the pointer, and a soft shadow.
4. **Showing it.** Transparent, click-through DirectComposition windows display the result. Small invisible windows take the mouse only where there is glass.

It is an ordinary app: public Windows APIs, no administrator rights, no hooks, nothing loaded into other programs. The taskbar is hidden, not closed, and a second copy of the program waits in the background to restore it if the shell crashes or is ended from Task Manager.

## Known limits

- Live glass needs Windows 10 version 2004 or later. Older versions refract the wallpaper only.
- Main display only. Other displays keep working as normal.
- Because the shell is excluded from capture, it does not appear in screenshots, recordings or screen sharing.
- Copy-protected video (most streaming services) reaches the capture as black, so the glass over it is black too.
- Notification-area icons are not reproduced; use the drop menu > Windows quick settings, or show the taskbar.
- The shell hides while a full-screen app or video is in front.
- Files opens things but does not move, rename or delete them.

## Files

| | |
|---|---|
| `shaders/glass.hlsl`, `scene.hlsl` | The glass, and the picture behind it |
| `src/gfx.cpp` | Direct3D, screen capture, composition |
| `src/shell.cpp` | Menu bar, dock, search, Control Center, settings, widgets |
| `src/files.cpp` | Tabbed file browser |
| `src/system.cpp` | Settings, icons, windows, taskbar, sound, brightness |
| `src/main.cpp` | Windows, input, frame loop |
| `web/index.html` | Browser demo (the shader ported to WebGL 2) |

`--demo --shot out.bmp` with `--open files|search|control|settings|menu|none`, `--look 0-4`, `--dark` / `--light` and `--backdrop 1-3` saves a picture and exits, which is handy for checking shader changes.
