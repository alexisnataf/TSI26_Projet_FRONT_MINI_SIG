# RéGIS 

RéGIS is a small 2D and 3D GIS made by the 17 students of the TSI master's degree (Université Gustave Eiffel and Géodata Paris, 2026-2027). It displays vector, raster and CityGML layers, loads WMS, WMTS and WFS streams, and runs a few simple geoprocessing tools. It is written in C++ with Qt 5, OpenGL and GDAL. The processing library is in the back-end repository : https://github.com/alexisnataf/TSI26_Projet_BACK_MINI_SIG

## Install and run the application
 
RéGIS installs on Ubuntu 24.04 or 26.04 (an Ubuntu PC, or Ubuntu in WSL on Windows). No compilation is needed: the installer also downloads what the application needs (Qt, GDAL, PROJ).

### 1. Check your version of Ubuntu
 
```bash
lsb_release -d
```
 
### 2. Download the installer
 
On the [Releases](https://github.com/alexisnataf/TSI26_Projet_FRONT_MINI_SIG/releases) page of the repository, download the file that matches your version:
 
| Your Ubuntu | File to download |
|---|---|
| 24.04 | `regis_<version>_ubuntu24.04_amd64.deb` |
| 26.04 | `regis_<version>_ubuntu26.04_amd64.deb` |
 
### 3. Install
 
In a terminal, from the folder where the file is (for example `~/Downloads`):
 
```bash
sudo apt install ./regis_1.0.0_ubuntu24.04_amd64.deb
```
 
The `./` is required: it tells `apt` that the file is a local file.

### 4. Run RéGIS
 
- Open **RéGIS** from the applications menu, or
- type `projet_geomatique` in a terminal.

### On Windows (with WSL)
 
1. In PowerShell: `wsl --install -d Ubuntu-24.04`, then restart the PC.
2. Open "Ubuntu" and copy the installer from your Windows Downloads folder:
   ```bash
   cp /mnt/c/Users/<your_name>/Downloads/regis_1.0.0_ubuntu24.04_amd64.deb ~
   sudo apt install ~/regis_1.0.0_ubuntu24.04_amd64.deb
   ```
3. RéGIS appears in the Windows Start menu ("Ubuntu" folder).
 
### On macOS
 
There is no installer for macOS: the application has to be compiled. See the guide [documentation/lancer_projet_wsl.md](documentation/lancer_projet_wsl.md) (in French).

### Update or uninstall
 
- **Update**: download the new installer and run `sudo apt install ./regis_....deb` again.
- **Uninstall**: `sudo apt remove regis`

## Sample data

The installer does not contain any data. You can try RéGIS with the files of the `data/` folder of this repository (on GitHub: Code > Download ZIP).

Examples of data you can find in this repository: 
- `data/regions/regions-20180101.shp`: the French regions (OpenStreetMap, ODbL licence)
- `data/regions/raster_test_lambert.tif`: a small test raster
- `data/citygml/bati-lyon-2154.gml`: the buildings of the 1st arrondissement of Lyon, in 3D

## Using RéGIS
 
![RéGIS](img/interface_app_2.png)
 
The interface is in French. The icons of the toolbar, from left to right: 

![Toolbar icons](img/boutons_ReGIS.png)
 
### Main functions
 
- To open a file, click the **Importer une couche** icon or use the **Couche** menu. RéGIS reads Shapefile, GeoPackage, GeoJSON, CityGML and GeoTIFF files. Streams are added with **Couche > Importer une couche > Flux…**.
- The layers are listed on the left. Tick a layer to show or hide it, drag it to change the order, and right-click it to change its colours, open its attribute table, export it or remove it.
- Click **3D**, at the top right, to see the buildings in 3D. Hold **Ctrl** and drag with the mouse to turn the view.
- Use the **Sélection** icon to select features, and **Interroger une entité** to see the attributes of a feature.
- The toolbox, on the right, has a few processing tools: intersection, buffer, centroids, smallest rectangle and aspect (raster). The other tools are not finished.
- To keep your work, click the **Enregistrer le projet** icon. Open it again with **Projet > Ouvrir…**.
 
Vector layers must be in Lambert-93 (EPSG:2154), WGS 84 (EPSG:4326) or Web Mercator (EPSG:3857). The background map and the streams need an internet connection.

___
 
## For developers

### Build the installer
 
Only Docker is needed. From the root of the repository:
 
```bash
docker build --target deb --output dist .                                    # Ubuntu 24.04
docker build --target deb --output dist --build-arg UBUNTU_VERSION=26.04 .   # Ubuntu 26.04
```
 
The installers are created in `dist/` (this folder is not versioned). To distribute them:
1. Increase the version in `CMakeLists.txt`: `project(ProjetGeomatique VERSION x.y.z ...)`.
2. Build both installers with the commands above.
3. On GitHub: **Releases → Draft a new release**, create a tag `vx.y.z` and attach the `.deb` files from `dist/`.
 
`docker build .` (without `--target`) still builds the image that runs the application (CI, `docker compose`).
 
### Compile RéGIS 

To compile RéGIS on Ubuntu 24.04:
 
```bash
sudo apt install build-essential cmake git libgdal-dev qtpositioning5-dev qtlocation5-dev \
    libqt5location5-plugins libqt5svg5 libqt5opengl5-dev libgl1-mesa-dev
git clone https://github.com/alexisnataf/TSI26_Projet_FRONT_MINI_SIG.git
cd TSI26_Projet_FRONT_MINI_SIG
cmake -S . -B build
cmake --build build
./build/projet_geomatique
```
 
On macOS, install the dependencies with `brew install cmake gdal qt@5`, then run `export CMAKE_PREFIX_PATH=$(brew --prefix qt@5)` before the same `cmake` commands.
 
- The processing library is in its own repository, [TSI26_Projet_BACK_MINI_SIG](https://github.com/alexisnataf/TSI26_Projet_BACK_MINI_SIG). CMake downloads it automatically.
 
### 3D database (buildings of Lyon 1st arrondissement, CityGML)
 
This database is optional: RéGIS reads the CityGML file directly.
 
**Prerequisite:** Docker installed (check with `docker compose --version`).
- On Ubuntu: if a command shows `permission denied`, run it again with `sudo` in front.
 
1. The file **bati-lyon-2154.gml** is provided in the **data/citygml** folder
2. Here is how to start the database with docker-compose and import the data (only once), from the root of the project:
```bash
docker compose up -d db
docker compose --profile import run --rm import
```
3. To check that the import worked:
```bash
docker compose exec db psql -U postgres -c "SELECT count(*) FROM citydb.feature;"
```
- It must show: **46030**
 
4. Other Docker commands:
- **Start** the database:
```bash
docker compose up -d db
```
- **Stop** the database:
```bash
docker compose down
```
 
5. **Note:** `docker compose down -v` also deletes the volume where the database is stored. The data then has to be imported again.
 
### Developer documentation (generated with Doxygen)
 
The developer documentation is generated from the source code with Doxygen.
 
**Prerequisites**: Doxygen and Graphviz
- Ubuntu: `sudo apt install doxygen graphviz`
- macOS: `brew install doxygen graphviz`
- Windows: run Doxygen in WSL (the Doxyfile uses `sed` to read the `//` comments)
 
1. In the terminal, at the root of the repository, type `doxygen Doxyfile`
2. Then open the documentation in a browser:
   - macOS: in the terminal, type `open doxygen/html/index.html`
   - Ubuntu: in the terminal, type `xdg-open doxygen/html/index.html`
   - Windows (WSL): in the WSL terminal, type `explorer.exe .`, then double-click on `doxygen/html/index.html`
