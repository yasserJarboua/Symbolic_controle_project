# Symbolic control projects

This repository contains two independent C++17 projects. `Challenge` computes which heater settings keep every room in a circular building between 17 and 22 °C. `Task` synthesizes a controller that guides a robot through exactly one of R1 and R2 and then to R3 while avoiding R4.

## Windows setup

Install MSYS2, open its **UCRT64** terminal, and install the C++ compiler with the command below. [MSYS2 installer](https://www.msys2.org/) · [GCC package](https://packages.msys2.org/packages/mingw-w64-ucrt-x86_64-gcc)

```bash
pacman -S --needed mingw-w64-ucrt-x86_64-gcc
```

Open **PowerShell** in the repository root, the folder containing `Challenge` and `Task`. Add the compiler to this session and check that it runs. Adjust the path if you installed MSYS2 elsewhere.

```powershell
$env:Path = "C:\msys64\ucrt64\bin;$env:Path"
g++ --version
```

Both folders include Windows executables. To try them after setup, skip the build command in each example.

## Challenge — room temperature regulation

From the repository root, build the program and run it for buildings with 3, 10, and 100 rooms.

```powershell
.\Challenge\build.bat
.\Challenge\challenge.exe run 3 10 100
```

The report shows abstraction and synthesis times, fixed-point iterations, peak memory, and the percentage of controllable states for each building. Supply any room count of at least 3, or use `run` alone for the default set.

To print the local transition table and save the permitted heater settings, pass an output filename. Each row of the exported controller lists the available settings for one combination of left, current, and right room temperature cells.

```powershell
.\Challenge\challenge.exe table .\Challenge\exported-controller.txt
```

The model equations and the safety calculation are described in the [Challenge README](Challenge/README.md).

## Task — robot navigation

From the repository root, build and run the simulation inside `Task` so its trajectory files land alongside the program.

```powershell
Push-Location .\Task
g++ -std=c++17 -O2 -static main.cpp automaton_controller.cpp controller.cpp -o automata.exe
.\automata.exe
Pop-Location
```

The simulation prints the number of winning states and writes two files. Each CSV records the trajectory ID, position (`x1`, `x2`), and heading (`theta`).

| Output | Contents |
| --- | --- |
| `Task/trajectories_fig6.csv` | Two robot trajectories without disturbances |
| `Task/trajectories_fig7.csv` | Fifty trajectories with disturbances from the same starting pose |

The [Task README](Task/README.md) describes the safety and reachability algorithms.

### Optional plots

**Mission automaton.** Open the [included diagram](Task/automaton.png), or draw it from `Task/main.cpp` with Python 3 and Matplotlib. Run these commands from the repository root to display it.

```powershell
py -m pip install matplotlib
py .\Task\plot_automaton.py
```

**Robot trajectories.** The Windows viewer uses Qt 6. Set `QTDIR` in `Task/run_viewer.bat` to your Qt installation (the script expects a Miniforge `Library` folder containing `bin` and `plugins`). Then run one of the commands below from the repository root.

| PowerShell command | Result |
| --- | --- |
| `.\Task\run_viewer.bat --keep-csv` | Open the interactive trajectory viewer and keep the generated CSVs |
| `.\Task\run_viewer.bat --save --keep-csv` | Run the simulation and save `figure6.png` and `figure7.png` in `Task` alongside the CSVs |

To rebuild the viewer, install the Visual Studio C++ Build Tools and Qt 6 development files. Set `VCVARS` and `QTDIR` in `Task/build_viewer.bat` to their local paths, then run `.\Task\build_viewer.bat`.
