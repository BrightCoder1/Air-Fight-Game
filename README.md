# Air Fight

Air Fight (shown in-game as **Sky Fighter**) is a small 2D arcade shooter for
Windows. It is written in C++14 and uses the Win32 API and GDI for its window
and graphics. It has no third-party library dependencies.

## Features

- Move around the play area and aim with the mouse.
- Hold the left mouse button to fire at enemies.
- Earn 10 points for each enemy destroyed.
- Every 10 kills advances the level. Enemies move and fire faster, and appear
  more often as the game gets harder.
- Your best score is tracked for the current game session.

## Install and play

### Install from a GitHub release

1. Open this project's GitHub repository in your browser.
2. Select **Releases**. If a release is available, download its Windows ZIP
   file or `Air Fight.exe`.
3. If you downloaded a ZIP, right-click it and select **Extract All**.
4. Open the extracted folder and double-click `Air Fight.exe`.
5. If Windows shows a security prompt, verify that the file came from the
   project's official GitHub repository before choosing to run it.

The game is a portable application: it does not have a separate setup wizard.
Keep the executable in a folder you can access, and run it from there.

### Download the source from GitHub

1. Open the project's GitHub repository.
2. Select **Code** > **Download ZIP**.
3. Extract the ZIP, then open the extracted project folder.
4. Follow [Build from source](#build-from-source) to compile the game.

Alternatively, clone the repository with Git. Replace `OWNER` and `REPOSITORY`
with the actual GitHub account and repository name:

```powershell
git clone https://github.com/OWNER/REPOSITORY.git
Set-Location REPOSITORY
```

If Git is not installed, use the **Download ZIP** method above.

## Build from source

### Requirements

- Windows (the source uses Win32 APIs and will not build as a native Linux or
  macOS application).
- A C++14-capable MinGW-w64/GCC toolchain. The source was originally written
  for MinGW GCC 6.3.0.
- Git is needed only if you clone the repository.

### Compile

Open PowerShell in the folder containing `Air Fight.cpp`, then run:

```powershell
g++ -std=c++14 -O2 -mwindows "Air Fight.cpp" -o "Air Fight.exe" -lgdi32 -lwinmm
```

This creates `Air Fight.exe` in the current folder. Run it with:

```powershell
.\Air Fight.exe
```

The `-mwindows` option builds a Windows GUI application without an extra
console window. `-lgdi32` and `-lwinmm` link the Windows graphics and timer
functions used by the game.

## Controls

| Input | Action |
| --- | --- |
| `W`, `A`, `S`, `D` or arrow keys | Move |
| Mouse | Aim |
| Hold left mouse button | Fire |
| Click or press `Enter` on the title screen | Start |
| `R` or `Enter` after game over | Restart |
| `Esc` | Quit |

## Troubleshooting

- **`g++` is not recognized:** Install a MinGW-w64/GCC toolchain and ensure
  its `bin` directory is on your `PATH`. Reopen PowerShell after updating
  `PATH`.
- **A Windows header or library cannot be found:** Confirm that the MinGW
  toolchain is installed for Windows and that the compiler command includes
  `-lgdi32 -lwinmm`.
- **The game does not start after downloading:** Extract the downloaded ZIP
  first, then run `Air Fight.exe` from the extracted folder. Make sure the
  executable is a Windows build.

## Project files

- `Air Fight.cpp` — game source code.
- `Air Fight.exe` — prebuilt Windows application, when included in the
  downloaded project.
