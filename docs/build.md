## Build (Linux)

You will need **GTK 4** and the **libpng development libraries** installed to build Neural Pixel, along with whatever is required to build `stable-diffusion.cpp` for your preferred backend (see the [stable-diffusion.cpp build guide](https://github.com/leejet/stable-diffusion.cpp/blob/master/docs/build.md)).

### 1. Build stable-diffusion.cpp

Build `sd.cpp` at the pinned commit [91cca69](https://github.com/leejet/stable-diffusion.cpp/tree/91cca69ab631a148770bc0dd978021b3c356e310) with `-DCMAKE_BUILD_TYPE=Release -DSD_BUILD_SHARED_LIBS=ON -DSD_BUILD_EXAMPLES=OFF` plus the flag for your chosen backend. For example, using Vulkan:

```bash
# Clone the repository and its submodules
git clone --recursive https://github.com/leejet/stable-diffusion.cpp

# Enter the repository folder
cd stable-diffusion.cpp

# Check out the pinned commit
git checkout 91cca69

# Configure the build directory
# (WEBP and WEBM are disabled because Neural Pixel doesn't support them)
mkdir build && cd build && cmake .. -DCMAKE_BUILD_TYPE=Release -DSD_BUILD_SHARED_LIBS=ON -DSD_BUILD_EXAMPLES=OFF -DSD_VULKAN=ON -DSD_WEBP=OFF -DSD_WEBM=OFF

# Build (Replace the '4' with the number of CPU threads you want to use for the build.)
CMAKE_BUILD_PARALLEL_LEVEL=4 && cmake --build . --config Release
```

### 2. Clone Neural Pixel

```bash
git clone https://github.com/Luiz-Alcantara/Neural-Pixel.git
```

### 3. Copy the library

Copy `libstable-diffusion.so` from the `build` folder (where `sd.cpp` was built) to `Neural-Pixel/lib/sdcpp`.

### 4. Build Neural Pixel

Go into the cloned `Neural-Pixel` directory and run:

```bash
mkdir build && cd build && cmake .. && make
```

The compiled binary will be located at `Neural-Pixel/build/bin/neural_pixel`.



## Build (Windows)

### 1. Install MSYS2

Download and install `MSYS2` from [msys2.org](https://www.msys2.org/).

### 2. Install the build tools and dependencies

Launch **MSYS2 UCRT64** and run:

```bash
pacman -S mingw-w64-ucrt-x86_64-gtk4 mingw-w64-ucrt-x86_64-libpng mingw-w64-ucrt-x86_64-toolchain mingw-w64-ucrt-x86_64-cmake mingw-w64-ucrt-x86_64-ninja mingw-w64-ucrt-x86_64-vulkan-devel mingw-w64-ucrt-x86_64-shaderc base-devel git make mingw-w64-ucrt-x86_64-gst-plugins-base mingw-w64-ucrt-x86_64-gst-plugins-good mingw-w64-ucrt-x86_64-gst-plugins-bad
```

### 3. Build stable-diffusion.cpp (Using MSYS2 and UCRT64)

Build `sd.cpp` at the pinned commit [91cca69](https://github.com/leejet/stable-diffusion.cpp/tree/91cca69ab631a148770bc0dd978021b3c356e310) with `-DCMAKE_BUILD_TYPE=Release -DSD_BUILD_SHARED_LIBS=ON -DSD_BUILD_EXAMPLES=OFF` plus the flag for your chosen backend. For example, using Vulkan:

```bash
# Clone the repository and its submodules
git clone --recursive https://github.com/leejet/stable-diffusion.cpp

# Enter the repository folder
cd stable-diffusion.cpp

# Check out the pinned commit
git checkout 91cca69

# Configure the build directory and build
# (WEBP and WEBM are disabled because Neural Pixel doesn't support them)
mkdir build && cd build && cmake .. -DCMAKE_BUILD_TYPE=Release -DSD_BUILD_SHARED_LIBS=ON -DSD_BUILD_EXAMPLES=OFF -DSD_VULKAN=ON -DSD_WEBP=OFF -DSD_WEBM=OFF -G Ninja && ninja
```

### 4. Clone Neural Pixel

Clone the repository and create the build folder:

```bash
git clone https://github.com/Luiz-Alcantara/Neural-Pixel.git && cd Neural-Pixel && mkdir build && cd build
```

### 5. Copy the library

Copy `stable-diffusion.dll` from the `build` folder (where `sd.cpp` was built) to `Neural-Pixel\lib\sdcpp`.

### 6. Build Neural Pixel

From inside the `build` folder, run:

```bash
cmake .. -G Ninja && ninja
```

The compiled binary will be located at `Neural-Pixel\build\bin\neural_pixel.exe`.
