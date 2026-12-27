# GDAL project wizard (macOS)


In Code::Blocks: **File → New → Project → GDAL project**.


Scaffolds a **console** application that reads a fictional **`regions.geojson`** map and prints which named regions contain each test point.


Use **Build**; use **Run** or **Build and Run** to see output in the **Program console**.


## Homebrew GDAL


On macOS the wizard uses **Homebrew** (formula **`gdal`**). Code::Blocks does **not** install Homebrew for you.


- If **GDAL** is already installed, the wizard continues without an install step.
- If **GDAL** is missing, the wizard offers **Install GDAL using Homebrew**. That download can take a long time and needs network access; nothing is installed until you confirm.
- The wizard stores the Homebrew GDAL prefix in the global compiler variable **`gdal.base`**. The generated project uses **`$(#gdal.include)`** and **`$(#gdal.lib)`**, so the same `.cbp` can be copied from Windows without hand-editing paths. See **`README.portability.md`**.


You need **Homebrew** on your Mac and a compiler profile that can link C++ against Homebrew libraries (for example **LLVM Clang Compiler**).


## Generated project


The wizard copies **`main.cpp`** and **`regions.geojson`** into the project directory. **Run** uses the project directory as the working directory so the program can open **`regions.geojson`** without extra steps.


This is a **GeoJSON** demo only. It does not bundle Swiss cadastral data or other real-world datasets.


## First-time checklist


1. Install [Homebrew](https://brew.sh/) if you do not have it.
2. Run the GDAL project wizard; install **`gdal`** via Homebrew when prompted (or install beforehand with **`brew install gdal`**).
3. **Build** and **Run** the **Debug** target and check the **Program console** for point-in-polygon output.