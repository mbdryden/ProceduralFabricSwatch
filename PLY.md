# PLY and swatch preview

The left pane shows a single ply formed from seven helical fibers. The right
pane shows a 9-column by 17-row swatch with continuous 3-ply yarn within each
row. The chain-style loops use depth offsets at their crossings.

Drag with the left mouse button to rotate the model in that pane, and scroll
over a pane to zoom. Press Esc to close the preview.

## Build on Windows

Install CMake, a Visual Studio C++ toolchain, and GLFW. If CMake can find
GLFW's package configuration, no additional configuration is needed. With the
prebuilt Windows ZIP, set 'GLFW_ROOT' to the extracted folder and
'GLFW_LIB_DIR' to the library folder for your compiler.

~~~powershell
cmake -S . -B build -A x64
cmake --build build --config Debug
.\build\Debug\ply_preview.exe
~~~

For a ZIP installation, pass both paths to the first command using
'-DGLFW_ROOT=<extracted folder>' and '-DGLFW_LIB_DIR=<library folder>'.

## Build on Ubuntu

Install the C++ compiler, CMake, and the GLFW and OpenGL development packages.

~~~bash
sudo apt install build-essential cmake libglfw3-dev libgl-dev
cmake -S . -B build-linux -DCMAKE_BUILD_TYPE=Release
cmake --build build-linux
./build-linux/ply_preview
~~~

On WSLg with an NVIDIA GPU, the Mesa D3D12 renderer can be selected for the
preview process.

~~~bash
GALLIUM_DRIVER=d3d12 MESA_D3D12_DEFAULT_ADAPTER_NAME=NVIDIA ./build-linux/ply_preview
~~~

The executable prints the active OpenGL renderer on startup.

## Checks

Pass '--check' to verify continuity at the ply and stitch boundaries. Pass
'--smoke' or '--smoke-close' to render one frame in a hidden window at the
default zoom or a close-up zoom.

'YarnSpec' controls the repeat length, ply orbit, and turn counts. 'PlySpec'
controls fiber size and sampling. 'StitchPath' controls the loop and row spacing.
